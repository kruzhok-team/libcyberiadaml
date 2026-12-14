/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The geometry utilities
 *
 * Copyright (C) 2024-2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "geometry.h"
#include "cyb_graph.h"
#include "cyb_error.h"

/* the base format sizes the rect by the node content (7.2.2);
   the nominal size is used until the consumer lays the diagram out */
#define CYBERIADA_LOOSE_NODE_WIDTH   300.0
#define CYBERIADA_LOOSE_NODE_HEIGHT  200.0
#define CYBERIADA_LOOSE_PADDING       10.0
#define CYBERIADA_LOOSE_MIN_SIZE      20.0

/* the text block estimates of the full reconstruction: the layout knows no
   fonts, so the sizes come from the character counts with the metrics of a
   16 px monospace font (the editor default) */
#define CYBERIADA_LAYOUT_CHAR_WIDTH   10.0
#define CYBERIADA_LAYOUT_LINE_HEIGHT  20.0
#define CYBERIADA_LAYOUT_TEXT_MARGIN   8.0
#define CYBERIADA_LAYOUT_ACTION_HEAD   6     /* "entry/" */
#define CYBERIADA_LAYOUT_GUARD_EXTRA   3     /* " [" and "]" */
/* a comment body wraps at this width like in the editor's box; the floor is
   the editor's default comment box */
#define CYBERIADA_LAYOUT_COMMENT_WRAP   40
#define CYBERIADA_LAYOUT_COMMENT_WIDTH  200.0
#define CYBERIADA_LAYOUT_COMMENT_HEIGHT 100.0

/* the longest line (in UTF-8 characters) and the lines of a text */
static void cyberiada_text_metrics(const char* text, size_t* max_chars, size_t* lines)
{
	size_t chars = 0;
	const char* p;
	if (!text || !*text) return;
	for (p = text; *p; p++) {
		if (*p == '\n') {
			if (chars > *max_chars) *max_chars = chars;
			chars = 0;
			(*lines)++;
		} else if ((*p & 0xC0) != 0x80) {
			chars++;
		}
	}
	if (chars > *max_chars) *max_chars = chars;
	if (p > text && p[-1] != '\n') (*lines)++;
}

static size_t cyberiada_text_chars(const char* text)
{
	size_t chars = 0, lines = 0;
	cyberiada_text_metrics(text, &chars, &lines);
	return chars;
}

/* the action types of the text blocks: all of them, the header of a
   composite (the editor draws its exit block at the bottom) */
#define CYBERIADA_LAYOUT_ACTIONS_ALL    (cybActionTransition | cybActionEntry | cybActionExit | cybActionDo)
#define CYBERIADA_LAYOUT_ACTIONS_HEADER (CYBERIADA_LAYOUT_ACTIONS_ALL & ~cybActionExit)

/* the lines of the actions of the types as the writer formats them: the
   head line ("entry/", "trigger [guard]/") and the behavior lines */
static void cyberiada_actions_metrics(const CyberiadaAction* action, unsigned int types,
									  size_t* max_chars, size_t* lines)
{
	for (; action; action = action->next) {
		size_t head;
		if (!(action->type & types)) continue;
		if (action->type == cybActionTransition) {
			if (!cyberiada_text_chars(action->trigger) && !cyberiada_text_chars(action->guard) &&
				!cyberiada_text_chars(action->behavior)) continue;
			head = cyberiada_text_chars(action->trigger) + 1;
			if (cyberiada_text_chars(action->guard)) {
				head += cyberiada_text_chars(action->guard) + CYBERIADA_LAYOUT_GUARD_EXTRA;
			}
		} else {
			head = CYBERIADA_LAYOUT_ACTION_HEAD;
		}
		if (head > *max_chars) *max_chars = head;
		(*lines)++;
		cyberiada_text_metrics(action->behavior, max_chars, lines);
	}
}

/* the metrics of a text word-wrapped at the cap: a line holds whole words up
   to the cap, a longer word takes a line of its own (and overflows) */
static void cyberiada_wrapped_text_metrics(const char* text, size_t cap, size_t* max_chars, size_t* lines)
{
	size_t line = 0, word = 0;
	const char* p;
	if (!text || !*text) return;
	for (p = text; ; p++) {
		if (*p == ' ' || *p == '\n' || *p == 0) {
			if (word) {
				if (line && line + 1 + word > cap) {
					if (line > *max_chars) *max_chars = line;
					(*lines)++;
					line = 0;
				}
				line += (line ? 1 : 0) + word;
				word = 0;
			}
			if (*p == '\n' || *p == 0) {
				if (line > *max_chars) *max_chars = line;
				(*lines)++;
				line = 0;
				if (*p == 0) break;
			}
		} else if ((*p & 0xC0) != 0x80) {
			word++;
		}
	}
}

static void cyberiada_text_block_size(size_t max_chars, size_t lines, double* w, double* h)
{
	*w = max_chars * CYBERIADA_LAYOUT_CHAR_WIDTH + 2 * CYBERIADA_LAYOUT_TEXT_MARGIN;
	*h = lines * CYBERIADA_LAYOUT_LINE_HEIGHT + 2 * CYBERIADA_LAYOUT_TEXT_MARGIN;
}

/* the minimum size of a node from its texts: the title and the actions of
   a state (the title block of a composite), the name and the wrapped body
   of a comment; a leaf takes at least the default state size, a comment at
   least the default comment box */
static int cyberiada_node_text_size(const CyberiadaNode* node, const HTLayoutOptions* opts,
									double* w, double* h, double* footer)
{
	size_t max_chars = 0, lines = 0;

	*footer = 0.0;

	if (node->type & (cybNodeComment | cybNodeFormalComment)) {
		if (node->comment_data) {
			cyberiada_wrapped_text_metrics(node->comment_data->body, CYBERIADA_LAYOUT_COMMENT_WRAP,
										   &max_chars, &lines);
		}
		if (node->title && *node->title) {
			size_t name_chars = 0, name_lines = 0;
			cyberiada_text_metrics(node->title, &name_chars, &name_lines);
			if (name_chars > max_chars) max_chars = name_chars;
			lines += name_lines;
		}
		cyberiada_text_block_size(max_chars, lines, w, h);
		if (*w < CYBERIADA_LAYOUT_COMMENT_WIDTH) *w = CYBERIADA_LAYOUT_COMMENT_WIDTH;
		if (*h < CYBERIADA_LAYOUT_COMMENT_HEIGHT) *h = CYBERIADA_LAYOUT_COMMENT_HEIGHT;
		return 1;
	} else if (node->type & (cybNodeSM | cybNodeSimpleState | cybNodeCompositeState |
							 cybNodeSubmachineState)) {
		cyberiada_text_metrics(node->title, &max_chars, &lines);
		if (lines == 0) lines = 1;
		if (node->type == cybNodeCompositeState) {
			/* a composite as the editor draws it: the title, the entry and
			   the internal actions in the header, the exit block in the
			   footer at the bottom */
			size_t exit_chars = 0, exit_lines = 0;
			cyberiada_actions_metrics(node->actions, CYBERIADA_LAYOUT_ACTIONS_HEADER, &max_chars, &lines);
			cyberiada_actions_metrics(node->actions, cybActionExit, &exit_chars, &exit_lines);
			if (exit_lines > 0) {
				double exit_w;
				cyberiada_text_block_size(exit_chars, exit_lines, &exit_w, footer);
				if (exit_chars > max_chars) max_chars = exit_chars;
			}
		} else {
			cyberiada_actions_metrics(node->actions, CYBERIADA_LAYOUT_ACTIONS_ALL, &max_chars, &lines);
		}
	} else {
		return 0;
	}
	cyberiada_text_block_size(max_chars, lines, w, h);
	if (node->type & (cybNodeSimpleState | cybNodeSubmachineState)) {
		if (*w < opts->node_width) *w = opts->node_width;
		if (*h < opts->node_height) *h = opts->node_height;
	} else if (node->type == cybNodeCompositeState && *w < opts->node_width) {
		*w = opts->node_width;
	}
	return 1;
}

/* the preset minimum size of a node for the layout */
static void cyberiada_node_layout_size(const CyberiadaNode* node, HTreeNode* t_node)
{
	double w, h, footer;
	HTLayoutOptions opts;

	htree_default_layout_options(&opts);
	if (cyberiada_node_text_size(node, &opts, &w, &h, &footer)) {
		/* a composite: the header as its min height, the footer apart */
		htree_node_set_min_size(t_node, w, h);
		htree_node_set_footer(t_node, footer);
	}
}

/* the layout role of a node */
static HTNodeRole cyberiada_node_layout_role(const CyberiadaNode* node)
{
	switch (node->type) {
	case cybNodeInitial:        return htRoleInitial;
	case cybNodeFinal:          return htRoleFinal;
	case cybNodeTerminate:      return htRoleTerminate;
	case cybNodeEntryPoint:     return htRoleEntryPoint;
	case cybNodeExitPoint:      return htRoleExitPoint;
	case cybNodeShallowHistory: return htRoleShallowHistory;
	case cybNodeDeepHistory:    return htRoleDeepHistory;
	case cybNodeChoice:         return htRoleChoice;
	case cybNodeFork:           return htRoleFork;
	case cybNodeJoin:           return htRoleJoin;
	case cybNodeSubmachineState: return htRoleSubmachine;
	default:                    return htRoleNone;
	}
}

/* decimal places for CYBERIADA_FLAG_ROUND_GEOMETRY: sizes to 0.001, positions
   to 0.0001. The centred<->left-top conversion offsets a coordinate by half a
   size, so a size rounded to N decimals yields a position with N+1; rounding
   both to N drops that half and drifts the coordinate on every save/reopen. */
#define CYBERIADA_GEOMETRY_ROUND_SIGNS     3
#define CYBERIADA_GEOMETRY_ROUND_POS_SIGNS (CYBERIADA_GEOMETRY_ROUND_SIGNS + 1)

/* round a rect keeping positions one decimal finer than sizes (see above) */
static void cyberiada_round_geometry_rect(CyberiadaRect* r)
{
	HTreePoint pos;
	if (!r) return;
	pos.x = r->x;
	pos.y = r->y;
	htree_round_point(&pos, CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
	htree_round_rect(r, CYBERIADA_GEOMETRY_ROUND_SIGNS); /* fixes width/height */
	r->x = pos.x;
	r->y = pos.y;
}

/* the metainformation node is not a displayed element (6.9), so it takes no
   part in the layout unless the document gives it geometry of its own */
/* the meta node and the component nodes (hidden in the editors) take no
   part in the layout while they have no geometry */
static int cyberiada_geometry_skip_node(const CyberiadaNode* node)
{
	return ((cyberiada_graph_node_is_meta(node) || cyberiada_graph_node_is_component(node)) &&
			!node->geometry_rect && !node->geometry_point);
}

static int cyberiada_geometry_skip_edge(const CyberiadaEdge* edge)
{
	return (edge && (cyberiada_geometry_skip_node(edge->source) ||
					 cyberiada_geometry_skip_node(edge->target)));
}

int cyberiada_document_no_geometry(CyberiadaDocument* doc)
{
	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	doc->geometry_format = cybgeomNone;
	doc->node_coord_format = coordNone;
	doc->edge_coord_format = coordNone;
	doc->edge_pl_coord_format = coordNone;
	doc->edge_geom_format = edgeNone;

	return CYBERIADA_NO_ERROR;	
}

static int cyberiada_clean_nodes_geometry(CyberiadaNode* node)
{
	while (node) {
		if (node->geometry_point) {
			htree_destroy_point(node->geometry_point);
			node->geometry_point = NULL;
		}
		if (node->geometry_rect) {
			htree_destroy_rect(node->geometry_rect);
			node->geometry_rect = NULL;
		}
		if (node->children) {
			int res = cyberiada_clean_nodes_geometry(node->children);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
		node = node->next;
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_clean_edge_geometry(CyberiadaEdge* edge)
{
	if (edge->geometry_polyline) {
		htree_destroy_polyline(edge->geometry_polyline);
		edge->geometry_polyline = NULL;
	}
	if (edge->geometry_source_point) {
		htree_destroy_point(edge->geometry_source_point);
		edge->geometry_source_point = NULL;
		}
	if (edge->geometry_target_point) {
		htree_destroy_point(edge->geometry_target_point);
		edge->geometry_target_point = NULL;
	}
	if (edge->geometry_label_point) {
		htree_destroy_point(edge->geometry_label_point);
		edge->geometry_label_point = NULL;
	}
	if (edge->geometry_label_rect) {
		htree_destroy_rect(edge->geometry_label_rect);
		edge->geometry_label_rect = NULL;
	}
	return CYBERIADA_NO_ERROR;
}

/* the route of an edge: its polyline and its label geometry; the ends stay */
static void cyberiada_clean_edge_route(CyberiadaEdge* edge)
{
	if (edge->geometry_polyline) {
		htree_destroy_polyline(edge->geometry_polyline);
		edge->geometry_polyline = NULL;
	}
	if (edge->geometry_label_point) {
		htree_destroy_point(edge->geometry_label_point);
		edge->geometry_label_point = NULL;
	}
	if (edge->geometry_label_rect) {
		htree_destroy_rect(edge->geometry_label_rect);
		edge->geometry_label_rect = NULL;
	}
}

static int cyberiada_clean_edges_geometry(CyberiadaEdge* edge)
{
	while (edge) {
		cyberiada_clean_edge_geometry(edge);
		edge = edge->next;
	}
	return CYBERIADA_NO_ERROR;
}

int cyberiada_clean_document_geometry(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;

	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		cyberiada_clean_nodes_geometry(sm->nodes);
		cyberiada_clean_edges_geometry(sm->edges);
	}

	if (doc->bounding_rect) {
		htree_destroy_rect(doc->bounding_rect);
		doc->bounding_rect = NULL;
	}
	
	cyberiada_document_no_geometry(doc);
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_round_node_geometry(CyberiadaNode* node)
{
	while (node) {
		if (node->children) {
			if (node->geometry_point) {
				htree_round_point(node->geometry_point, CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
			}
			if (node->geometry_rect) {
				cyberiada_round_geometry_rect(node->geometry_rect);
			}
			cyberiada_round_node_geometry(node->children);
		}
		node = node->next;
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_round_edges_geometry(CyberiadaEdge* edges)
{
	while (edges) {
		if (edges->geometry_source_point) {
			htree_round_point(edges->geometry_source_point, CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
		}
		if (edges->geometry_target_point) {
			htree_round_point(edges->geometry_target_point, CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
		}
		if (edges->geometry_label_point) {
			htree_round_point(edges->geometry_label_point, CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
		}
		if (edges->geometry_polyline) {
			CyberiadaPolyline* pl = edges->geometry_polyline;
			while (pl) {
				htree_round_point(&(pl->point), CYBERIADA_GEOMETRY_ROUND_POS_SIGNS);
				pl = pl->next;
			}
		}
		edges = edges->next;
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_round_document_geometry(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;
	if (!doc || !doc->state_machines) {
		ERROR("Cannot round SM document geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	cyberiada_round_geometry_rect(doc->bounding_rect);
	for (sm = doc->state_machines; sm; sm = sm->next) {
		cyberiada_round_node_geometry(sm->nodes);
		cyberiada_round_edges_geometry(sm->edges);
	}
	return CYBERIADA_NO_ERROR;
}

/* the text-size estimates of the layout: none, of the elements without
   geometry (the reconstruction, the update), of every transition label too
   (the arrange keeps the drawn ends of the transitions) */
#define CYBERIADA_ESTIMATE_NONE      0
#define CYBERIADA_ESTIMATE_NEW       1
#define CYBERIADA_ESTIMATE_LABELS    2

/* the estimate flag presets the layout sizes from the texts (the full
   reconstruction); the preserving fill-in passes no presets */
static HTreeNode* cyberiada_node_to_htree(CyberiadaNode* node, int estimate)
{
	HTNodeType type;
	HTreeNode *t_node, *t_child, *n;
	CyberiadaNode *child;
	
	if (!node || !(node->id) || cyberiada_geometry_skip_node(node)) {
		return NULL;
	}
	if (node->type == cybNodeSM || node->type == cybNodeArchitecture) {
		type = htTree;
	} else if (node->type == cybNodeCompositeState) {
		type = htCompositeNode;
	} else if (node->type == cybNodeRegion) {
		type = htRegion;
	} else if (node->type & (cybNodeSimpleState | cybNodeSubmachineState | cybNodeChoice |
							 cybNodeElement | cybNodeLevel)) {
		/* an element holds its ports as a submachine state its points */
		type = htSimpleNode;
	} else if (node->type & (cybNodeComment | cybNodeFormalComment)) {
		/* a comment keeps its geometry but is excluded from the SM border bounds,
		   so it may sit outside the border */
		type = htComment;
	} else if (node->type & (cybNodeInitial | cybNodeFinal | cybNodeTerminate |
							 cybNodeEntryPoint | cybNodeExitPoint |
							 cybNodeShallowHistory | cybNodeDeepHistory |
							 cybNodeFork | cybNodeJoin | cybNodePort | cybNodeJunction)) {
		type = htPoint;
	} else {
		ERROR("Cannot convert node to htree, bad type: %d\n", node->type);
		return NULL;
	}
	t_node = htree_new_node(type, node->id);
	if (!t_node) {
		ERROR("Cannot create new node\n");
		return NULL;
	}
	t_node->role = cyberiada_node_layout_role(node);
	if (estimate) {
		cyberiada_node_layout_size(node, t_node);
	}
	if (node->geometry_point) {
		t_node->point = htree_copy_point(node->geometry_point);
		if (!t_node->point) {
			ERROR("Cannot copy a point\n");
			htree_destroy_node(t_node);
			return NULL;
		}
	}
	if (node->geometry_rect) {
		t_node->rect = htree_copy_rect(node->geometry_rect);
		if (!t_node->rect) {
			ERROR("Cannot copy a rect\n");
			htree_destroy_node(t_node);
			return NULL;
		}
	}
	if (node->children) {
		for (child = node->children; child; child = child->next) {
			t_child = cyberiada_node_to_htree(child, estimate);
			if (!t_child) continue;
			t_child->parent = t_node;
			if (t_node->children) {
				n = t_node->children;
				while (n->next) n = n->next;
				n->next = t_child;
			} else {
				t_node->children = t_child;
			}
		}
	}
	return t_node;
}

static HTreeEdge* cyberiada_edge_to_htree(CyberiadaEdge* edge, int estimate)
{
	HTreeEdge* t_edge;	
	if (!edge) {
		return NULL;
	}
	/* a link to a transition takes the transition's source node as its target
	   point frame (PNST 1044 9.1.1) */
	t_edge = htree_new_edge(edge->id, edge->source_id, edge->target_edge ? edge->target_edge->source_id : edge->target_id);
	if (!t_edge) {
		return NULL;
	}
	if (edge->type == cybEdgeComment) {
		htree_edge_set_link(t_edge,
							edge->comment_subject && edge->comment_subject->type != cybCommentSubjectNode ?
							htEdgeChunkLink : htEdgeLink,
							edge->target_edge ? edge->target_edge->id : NULL);
	}
	if (estimate && edge->type != cybEdgeComment && edge->action && !edge->geometry_label_rect &&
		!edge->geometry_polyline && !edge->geometry_label_point &&
		(estimate == CYBERIADA_ESTIMATE_LABELS ||
		 (!edge->geometry_source_point && !edge->geometry_target_point))) {
		/* the label size preset from the action text; a drawn transition
		   without a label rect keeps none */
		size_t max_chars = 0, lines = 0;
		double w, h;
		cyberiada_actions_metrics(edge->action, CYBERIADA_LAYOUT_ACTIONS_ALL, &max_chars, &lines);
		if (lines > 0) {
			cyberiada_text_block_size(max_chars, lines, &w, &h);
			t_edge->label_rect = htree_new_rect();
			t_edge->label_rect->width = w;
			t_edge->label_rect->height = h;
		}
	}
	if (edge->geometry_polyline) {
		t_edge->polyline = htree_copy_polyline(edge->geometry_polyline);
	}
	if (edge->geometry_source_point) {
		t_edge->source_point = htree_copy_point(edge->geometry_source_point);
	}
	if (edge->geometry_target_point) {
		t_edge->target_point = htree_copy_point(edge->geometry_target_point);
	}
	if (edge->geometry_label_point) {
		t_edge->label_point = htree_copy_point(edge->geometry_label_point);
	}
	if (edge->geometry_label_rect) {
		t_edge->label_rect = htree_copy_rect(edge->geometry_label_rect);
	}
	return t_edge;
}

static HTree* cyberiada_sm_to_htree(CyberiadaSM* sm, int estimate)
{
	CyberiadaNode* node;
	CyberiadaEdge* edge;
	HTree* tree;
	HTreeEdge* t_edge;

	if (!sm) {
		return NULL;
	}
	
	tree = htree_new_tree();
	
	for (node = sm->nodes; node; node = node->next) {
		HTreeNode* t_node = cyberiada_node_to_htree(node, estimate);
		if (!t_node) continue;
		if (tree->nodes) {
			HTreeNode* n = tree->nodes;
			while (n->next) n = n->next;
			n->next = t_node;
		} else {
			tree->nodes = t_node;
		}
	}

	for (edge = sm->edges; edge; edge = edge->next) {
		if (cyberiada_geometry_skip_edge(edge)) continue;
		t_edge = cyberiada_edge_to_htree(edge, estimate);
		if (tree->edges) {
			HTreeEdge* e = tree->edges;
			while (e->next) e = e->next;
			e->next = t_edge;
		} else {
			tree->edges = t_edge;
		}
	}

	t_edge = tree->edges;
	while (t_edge) {
		HTreeNode* source = htree_find_node_by_id(tree->nodes, t_edge->source_id);
		HTreeNode* target = htree_find_node_by_id(tree->nodes, t_edge->target_id);
		if (!source || !target) {
			ERROR("Cannot find htree node by id ('%s', '%s')\n", t_edge->source_id, t_edge->target_id);
			htree_destroy_tree(tree);
			return NULL;
		}
		t_edge->source = source;
		t_edge->target = target;
		t_edge->target_edge = htree_find_edge_by_id(tree->edges, t_edge->target_edge_id);
		t_edge = t_edge->next;
	}
	
	return tree;
}

static HTDocument* cyberiada_to_htree_geometry(CyberiadaDocument* cyb_doc, int estimate)
{
	HTDocument* htg_doc;
	HTree *tree, *prev = NULL; 
	CyberiadaSM* sm;
	
	if (!cyb_doc) {
		return NULL;
	}

	htg_doc = htree_new_document(cyb_doc->node_coord_format,
								 cyb_doc->edge_coord_format,
								 cyb_doc->edge_pl_coord_format,
								 cyb_doc->edge_geom_format);
	if (cyb_doc->bounding_rect) {
		htg_doc->bounding_rect = htree_copy_rect(cyb_doc->bounding_rect);
	}
	
	for (sm = cyb_doc->state_machines; sm; sm = sm->next) {
		tree = cyberiada_sm_to_htree(sm, estimate);
		if (prev) {
			prev->next = tree;
		} else {
			htg_doc->trees = tree;
		}
		prev = tree;
	}

	return htg_doc;
}

static int cyberiada_update_nodes_geometry(CyberiadaNode* nodes, HTreeNode* tree_nodes)
{
	CyberiadaNode* node;
	HTreeNode* t_node;

	if (!nodes || !tree_nodes) {
		return CYBERIADA_BAD_PARAMETER;
	}

	for (node = nodes, t_node = tree_nodes;
		 node && t_node;
		 node = node->next, t_node = t_node->next) {
		//DEBUG("update nodes %s -> %s\n", t_node->id, node->id);

		while (node && cyberiada_geometry_skip_node(node)) node = node->next;
		if (!node) break;
		
		if (node->id && t_node->id && strcmp(node->id, t_node->id) != 0) {
			ERROR("Node IDs don't match %s %s\n", node->id, t_node->id);
			return CYBERIADA_BAD_PARAMETER;
		}

		if (node->geometry_point && t_node->point) {
			htree_set_point(node->geometry_point, t_node->point);
		} else {
			if (node->geometry_point) {
				htree_destroy_point(node->geometry_point);
				node->geometry_point = NULL;
			}
			if (t_node->point) {
				node->geometry_point = htree_copy_point(t_node->point);
			}
		}

		if (node->geometry_rect && t_node->rect) {
			htree_set_rect(node->geometry_rect, t_node->rect);
		} else {
			if (node->geometry_rect) {
				htree_destroy_rect(node->geometry_rect);
				node->geometry_rect = NULL;
			}
			if (t_node->rect) {
				node->geometry_rect = htree_copy_rect(t_node->rect);
			}
		}
/*		if (node->geometry_rect) {
			DEBUG("updated node %s rect (%lf; %lf; %lf; %lf)\n",
				  node->id, node->geometry_rect->x, node->geometry_rect->y, node->geometry_rect->width, node->geometry_rect->height);
		} else {
			DEBUG("empty node %s rect\n", node->id);
		}*/
		
		if (node->children && t_node->children) {
			cyberiada_update_nodes_geometry(node->children, t_node->children);
		}	 
	}
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_update_edge_geometry(CyberiadaEdge* edge, HTreeEdge* tree_edge)
{
	if (!edge || !tree_edge) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if (edge->id && tree_edge->id && strcmp(edge->id, tree_edge->id) != 0) {
		ERROR("Edge IDs don't match %s %s\n", edge->id, tree_edge->id);
		return CYBERIADA_BAD_PARAMETER;
	}

	if (edge->geometry_polyline && tree_edge->polyline) {
		htree_set_polyline(edge->geometry_polyline, tree_edge->polyline);
	} else {
		if (edge->geometry_polyline) {
			htree_destroy_polyline(edge->geometry_polyline);
			edge->geometry_polyline = NULL;
		}
		if (tree_edge->polyline) {
			edge->geometry_polyline = htree_copy_polyline(tree_edge->polyline);
		}
	}

	if (edge->geometry_source_point && tree_edge->source_point) {
		htree_set_point(edge->geometry_source_point, tree_edge->source_point);
	} else {
		if (edge->geometry_source_point) {
			htree_destroy_point(edge->geometry_source_point);
			edge->geometry_source_point = NULL;
		}
		if (tree_edge->source_point) {
			edge->geometry_source_point = htree_copy_point(tree_edge->source_point);
		}
	}

	if (edge->geometry_target_point && tree_edge->target_point) {
		htree_set_point(edge->geometry_target_point, tree_edge->target_point);
	} else {
		if (edge->geometry_target_point) {
			htree_destroy_point(edge->geometry_target_point);
			edge->geometry_target_point = NULL;
		}
		if (tree_edge->target_point) {	
			edge->geometry_target_point = htree_copy_point(tree_edge->target_point);
		}
	}

	if (edge->geometry_label_point && tree_edge->label_point) {
		htree_set_point(edge->geometry_label_point, tree_edge->label_point);
	} else {
		if (edge->geometry_label_point) {
			htree_destroy_point(edge->geometry_label_point);
			edge->geometry_label_point = NULL;
		}
		if (tree_edge->label_point) {
			edge->geometry_label_point = htree_copy_point(tree_edge->label_point);
		}
	}

	if (edge->geometry_label_rect && tree_edge->label_rect) {
		htree_set_rect(edge->geometry_label_rect, tree_edge->label_rect);
	} else {
		if (edge->geometry_label_rect) {
			htree_destroy_rect(edge->geometry_label_rect);
			edge->geometry_label_rect = NULL;
		}
		if (tree_edge->label_rect) {
			edge->geometry_label_rect = htree_copy_rect(tree_edge->label_rect);
		}
	}
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_update_sm_geometry(CyberiadaSM* sm, HTree* tree)
{
	CyberiadaEdge* edge;
	HTreeEdge* t_edge;

	if (!sm || !tree) {
		return CYBERIADA_BAD_PARAMETER;		
	}

	if (sm->nodes) {
		cyberiada_update_nodes_geometry(sm->nodes, tree->nodes);	
	}
		
	for (edge = sm->edges, t_edge = tree->edges;
		 edge && t_edge;
		 edge = edge->next, t_edge = t_edge->next) {
		while (edge && cyberiada_geometry_skip_edge(edge)) edge = edge->next;
		if (!edge) break;
		cyberiada_update_edge_geometry(edge, t_edge);
	}	
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_update_geometry(CyberiadaDocument* cyb_doc, HTDocument* htg_doc)
{
	HTree *tree; 
	CyberiadaSM* sm;

	if (!cyb_doc || !htg_doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	cyb_doc->node_coord_format = htg_doc->node_coord_format;
	cyb_doc->edge_coord_format = htg_doc->edge_coord_format;
	cyb_doc->edge_pl_coord_format = htg_doc->edge_pl_coord_format;
	cyb_doc->edge_geom_format = htg_doc->edge_format;

	if (cyb_doc->bounding_rect && htg_doc->bounding_rect) {
		htree_set_rect(cyb_doc->bounding_rect, htg_doc->bounding_rect);
	} else {
		if (cyb_doc->bounding_rect) {
			htree_destroy_rect(cyb_doc->bounding_rect);
			cyb_doc->bounding_rect = NULL;
		}
		if (htg_doc->bounding_rect) {
			cyb_doc->bounding_rect = htree_copy_rect(htg_doc->bounding_rect);
		}
	}
	for (sm = cyb_doc->state_machines, tree = htg_doc->trees;
		 sm && tree;
		 sm = sm->next, tree = tree->next) {

		cyberiada_update_sm_geometry(sm, tree);
	}
	
	return CYBERIADA_NO_ERROR;
}

int cyberiada_convert_document_geometry(CyberiadaDocument* doc,
										CyberiadaGeometryCoordFormat new_node_coord_format,
										CyberiadaGeometryCoordFormat new_edge_coord_format,
										CyberiadaGeometryCoordFormat new_edge_pl_coord_format,
										CyberiadaGeometryEdgeFormat new_edge_format)
{
	int res;
	HTDocument* htreegeom = cyberiada_to_htree_geometry(doc, CYBERIADA_ESTIMATE_NONE);
	
	if (!htreegeom) {
		ERROR("Cannot convert document geometry to htree geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if ((res = htree_convert_document_geometry(htreegeom,
											   new_node_coord_format,
											   new_edge_coord_format,
											   new_edge_pl_coord_format,
											   new_edge_format)) != HTREE_OK) {
		ERROR("Error while converting document geometry %d\n", res);
		htree_destroy_document(htreegeom);
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_update_geometry(doc, htreegeom);
	htree_destroy_document(htreegeom);
	
	return CYBERIADA_NO_ERROR;
}

int cyberiada_import_document_geometry(CyberiadaDocument* doc,
									   int flags, CyberiadaXMLFormat file_format)
{
	int res, geom_flags;
	CyberiadaGeometryCoordFormat old_node_coord_format, old_edge_coord_format, old_edge_pl_coord_format;
	CyberiadaGeometryCoordFormat new_node_coord_format, new_edge_coord_format, new_edge_pl_coord_format;
	CyberiadaGeometryEdgeFormat old_edge_format, new_edge_format;
	HTDocument* htreegeom;
	
	if (!doc) {
		ERROR("Cannot import document geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if (CYBERIADA_FORMAT_IS_YED(file_format)) {
		old_node_coord_format = coordAbsolute;
		old_edge_coord_format = coordLocalCenter;
		old_edge_pl_coord_format = coordAbsolute;		
		old_edge_format = edgeCenter;
	} else if (file_format == cybxmlCyberiada10) {
		old_node_coord_format = coordLeftTop;
		old_edge_coord_format = coordLeftTop;
		old_edge_pl_coord_format = coordLeftTop;		
		old_edge_format = edgeBorder;
	} else {
		ERROR("Bad XML format %d\n", file_format);
		return CYBERIADA_BAD_PARAMETER;
	}
	
	geom_flags = flags & CYBERIADA_FLAG_NODES_GEOMETRY;
	if (geom_flags) {
		if (geom_flags == CYBERIADA_FLAG_NODES_ABSOLUTE_GEOMETRY) {
			new_node_coord_format = coordAbsolute;
		} else if (geom_flags == CYBERIADA_FLAG_NODES_LEFTTOP_LOCAL_GEOMETRY) {
			new_node_coord_format = coordLeftTop;
		} else if (geom_flags == CYBERIADA_FLAG_NODES_CENTER_LOCAL_GEOMETRY) {
			new_node_coord_format = coordLocalCenter;
		} else {
			ERROR("More than one nodes geometry coordinates flag was used for import\n");
			return CYBERIADA_BAD_PARAMETER;		
		}
	} else {
		ERROR("No nodes geometry coordinates flag for import\n");
		return CYBERIADA_BAD_PARAMETER;		
	}

	geom_flags = flags & CYBERIADA_FLAG_EDGES_GEOMETRY;
	if (geom_flags) {
		if (geom_flags == CYBERIADA_FLAG_EDGES_ABSOLUTE_GEOMETRY) {
			new_edge_coord_format = coordAbsolute;
		} else if (geom_flags == CYBERIADA_FLAG_EDGES_LEFTTOP_LOCAL_GEOMETRY) {
			new_edge_coord_format = coordLeftTop;
		} else if (geom_flags == CYBERIADA_FLAG_EDGES_CENTER_LOCAL_GEOMETRY) {
			new_edge_coord_format = coordLocalCenter;
		} else {
			ERROR("More than one edges geometry coordinates flag was used for import\n");
			return CYBERIADA_BAD_PARAMETER;		
		}
	} else {
		ERROR("No edges geometry coordinates flag for import\n");
		return CYBERIADA_BAD_PARAMETER;		
	}

	geom_flags = flags & CYBERIADA_FLAG_EDGES_PL_GEOMETRY;
	if (geom_flags) {
		if (geom_flags == CYBERIADA_FLAG_EDGES_PL_ABSOLUTE_GEOMETRY) {
			new_edge_pl_coord_format = coordAbsolute;
		} else if (geom_flags == CYBERIADA_FLAG_EDGES_PL_LEFTTOP_LOCAL_GEOMETRY) {
			new_edge_pl_coord_format = coordLeftTop;
		} else if (geom_flags == CYBERIADA_FLAG_EDGES_PL_CENTER_LOCAL_GEOMETRY) {
			new_edge_pl_coord_format = coordLocalCenter;
		} else {
			ERROR("More than one edges polyline geometry coordinates flag was used for import\n");
			return CYBERIADA_BAD_PARAMETER;		
		}
	} else {
		ERROR("No edges polyline geometry coordinates flag for import\n");
		return CYBERIADA_BAD_PARAMETER;		
	}

	geom_flags = flags & CYBERIADA_FLAG_EDGE_TYPE_GEOMETRY; 
	if (geom_flags == CYBERIADA_FLAG_BORDER_EDGE_GEOMETRY) {
		new_edge_format = edgeBorder;
	} else if (geom_flags == CYBERIADA_FLAG_CENTER_EDGE_GEOMETRY) {
		new_edge_format = edgeCenter;
	} else if (geom_flags) {
		ERROR("More than one edge geometry flag was used for import\n");
		return CYBERIADA_BAD_PARAMETER;		
	} else {
		ERROR("No edge geometry flag for import\n");
		return CYBERIADA_BAD_PARAMETER;		
	}

	doc->node_coord_format = old_node_coord_format;
	doc->edge_coord_format = old_edge_coord_format;
	doc->edge_pl_coord_format = old_edge_pl_coord_format;
	doc->edge_geom_format = old_edge_format;
	
	htreegeom = cyberiada_to_htree_geometry(doc, CYBERIADA_ESTIMATE_NONE);
	
	if (!htreegeom) {
		ERROR("Cannot convert document geometry to htree geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	
	if (flags & (CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY | CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY)) {
		if ((res = htree_reconstruct_document_geometry(htreegeom,
													   flags & CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY,
													   NULL)) != HTREE_OK) {
			ERROR("Error while reconstructing htree geometry %d\n", res);
			htree_destroy_document(htreegeom);
			return CYBERIADA_BAD_PARAMETER;
		}
	}

	if ((res = htree_convert_document_geometry(htreegeom,
											   new_node_coord_format,
											   new_edge_coord_format,
											   new_edge_pl_coord_format,
											   new_edge_format)) != HTREE_OK) {
		ERROR("Error while converting document geometry %d\n", res);
		htree_destroy_document(htreegeom);
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_update_geometry(doc, htreegeom);
	htree_destroy_document(htreegeom);
	
	if (flags & CYBERIADA_FLAG_ROUND_GEOMETRY) {
		cyberiada_round_document_geometry(doc);
	}
	
	return CYBERIADA_NO_ERROR;
}

int cyberiada_export_document_geometry(CyberiadaDocument* doc,
									   int flags, CyberiadaXMLFormat file_format)
{
	int res;
	CyberiadaGeometryCoordFormat to_node_coord_format, to_edge_coord_format, to_edge_pl_coord_format;
	CyberiadaGeometryEdgeFormat to_edge_format;
	HTDocument* htreegeom;
	
	if (!doc) {
		ERROR("Cannot export document geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	
	if (CYBERIADA_FORMAT_IS_YED(file_format)) {
		to_node_coord_format = coordAbsolute;
		to_edge_coord_format = coordLocalCenter;
		to_edge_pl_coord_format = coordAbsolute;
		to_edge_format = edgeCenter;
	} else if (file_format == cybxmlCyberiada10) {
		to_node_coord_format = to_edge_coord_format = to_edge_pl_coord_format = coordLeftTop;
		to_edge_format = edgeBorder;
	} else {
		ERROR("Bad XML format %d\n", file_format);
		return CYBERIADA_BAD_PARAMETER;
	}

	htreegeom = cyberiada_to_htree_geometry(doc, CYBERIADA_ESTIMATE_NONE);
	if (!htreegeom) {
		ERROR("Cannot convert document geometry to htree geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if ((res = htree_convert_document_geometry(htreegeom,
											   to_node_coord_format,
											   to_edge_coord_format,
											   to_edge_pl_coord_format,
											   to_edge_format)) != HTREE_OK) {
		ERROR("Error while converting document geometry %d\n", res);
		htree_destroy_document(htreegeom);
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_update_geometry(doc, htreegeom);
	htree_destroy_document(htreegeom);
	
	if (flags & CYBERIADA_FLAG_ROUND_GEOMETRY) {
		cyberiada_round_document_geometry(doc);
	}
	
	return CYBERIADA_NO_ERROR;
}


void cyberiada_default_layout_options(CyberiadaLayoutOptions* options)
{
	if (options) {
		options->routing = htRoutingPolyline;
	}
}

/* the layered layout options of the library options */
static void cyberiada_htree_layout_options(HTLayoutOptions* layout, const CyberiadaLayoutOptions* options)
{
	htree_default_layout_options(layout);
	if (options) {
		layout->routing = options->routing;
	}
}

int cyberiada_reconstruct_document_geometry(CyberiadaDocument* doc, int reconstruct_sm)
{
	return cyberiada_reconstruct_document_geometry_with(doc, reconstruct_sm, NULL);
}

int cyberiada_reconstruct_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
												 const CyberiadaLayoutOptions* options)
{
	int res;
	HTDocument* htreegeom;
	CyberiadaGeometryCoordFormat node_format, edge_format, edge_pl_format;
	CyberiadaGeometryEdgeFormat edge_geom_format;
	HTLayoutOptions layout;

	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if (cyberiada_document_is_architecture(doc)) {
		/* no layout of an architecture: the editor places it */
		return CYBERIADA_NOT_IMPLEMENTED;
	}

	/* the geometry clean resets the format fields - keep the caller's
	   formats so the reconstructed geometry comes back converted;
	   fall back to the default formats if the document was cleaned before */
	node_format = doc->node_coord_format;
	edge_format = doc->edge_coord_format;
	edge_pl_format = doc->edge_pl_coord_format;
	edge_geom_format = doc->edge_geom_format;
	if (node_format == coordNone) {
		node_format = coordLocalCenter;
	}
	if (edge_format == coordNone) {
		edge_format = coordLocalCenter;
	}
	if (edge_pl_format == coordNone) {
		edge_pl_format = coordLocalCenter;
	}
	if (edge_geom_format == edgeNone) {
		edge_geom_format = edgeBorder;
	}

	/* the layout rebuilds the geometry from the structure alone: the roles
	   and the text-size estimates go with the cleaned tree */
	cyberiada_clean_document_geometry(doc);

	doc->node_coord_format = node_format;
	doc->edge_coord_format = edge_format;
	doc->edge_pl_coord_format = edge_pl_format;
	doc->edge_geom_format = edge_geom_format;

	htreegeom = cyberiada_to_htree_geometry(doc, CYBERIADA_ESTIMATE_NEW);
	if (!htreegeom) {
		ERROR("Cannot convert document geometry to htree geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_htree_layout_options(&layout, options);
	if ((res = htree_reconstruct_document_geometry(htreegeom, reconstruct_sm, &layout)) != HTREE_OK) {
		ERROR("Error while reconstructing htree geometry %d\n", res);
		htree_destroy_document(htreegeom);
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_update_geometry(doc, htreegeom);
	htree_destroy_document(htreegeom);

	return CYBERIADA_NO_ERROR;
}

/* the layouts seeded by the existing geometry: the update keeps it, the
   arrange reads it and lays the document out anew */
static int cyberiada_seeded_document_geometry(CyberiadaDocument* doc, int reconstruct_sm, int arrange,
											  const CyberiadaLayoutOptions* options)
{
	int res;
	HTDocument* htreegeom;
	HTLayoutOptions layout;

	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if (cyberiada_document_is_architecture(doc)) {
		/* no layout of an architecture: the editor places it */
		return CYBERIADA_NOT_IMPLEMENTED;
	}
	if (doc->node_coord_format == coordNone) {
		doc->node_coord_format = coordLocalCenter;
	}
	if (doc->edge_coord_format == coordNone) {
		doc->edge_coord_format = coordLocalCenter;
	}
	if (doc->edge_pl_coord_format == coordNone) {
		doc->edge_pl_coord_format = coordLocalCenter;
	}
	if (doc->edge_geom_format == edgeNone) {
		doc->edge_geom_format = edgeBorder;
	}
	if (arrange) {
		/* the arrange routes every transition anew: the label sizes are
		   estimated as for the full layout; the orthogonal routes keep the
		   drawn ends, the sides they are drawn on */
		CyberiadaSM* sm;
		CyberiadaEdge* edge;
		for (sm = doc->state_machines; sm; sm = sm->next) {
			if (options && options->routing == htRoutingOrthogonal) {
				for (edge = sm->edges; edge; edge = edge->next) cyberiada_clean_edge_route(edge);
			} else {
				cyberiada_clean_edges_geometry(sm->edges);
			}
		}
	}

	htreegeom = cyberiada_to_htree_geometry(doc, arrange ? CYBERIADA_ESTIMATE_LABELS : CYBERIADA_ESTIMATE_NEW);
	if (!htreegeom) {
		ERROR("Cannot convert document geometry to htree geometry\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_htree_layout_options(&layout, options);
	res = arrange ? htree_arrange_document_geometry(htreegeom, reconstruct_sm, &layout) :
		htree_update_document_geometry(htreegeom, reconstruct_sm, &layout);
	if (res != HTREE_OK) {
		ERROR("Error while %s htree geometry %d\n", arrange ? "arranging" : "updating", res);
		htree_destroy_document(htreegeom);
		return CYBERIADA_BAD_PARAMETER;
	}

	cyberiada_update_geometry(doc, htreegeom);
	htree_destroy_document(htreegeom);

	return CYBERIADA_NO_ERROR;
}

/* The geometry update: the layered layout seeded by the existing geometry,
   which is kept - the geometry-less elements are inserted by the flow, the
   drawn ones keep their places; the sizes are estimated for the new
   elements only (the drawn ones keep theirs) */
int cyberiada_update_document_geometry(CyberiadaDocument* doc, int reconstruct_sm)
{
	return cyberiada_seeded_document_geometry(doc, reconstruct_sm, 0, NULL);
}

int cyberiada_update_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
											const CyberiadaLayoutOptions* options)
{
	return cyberiada_seeded_document_geometry(doc, reconstruct_sm, 0, options);
}

/* The geometry arrange: the layered layout anew, seeded by the existing
   geometry - its bands, the order in a layer, the flow directions and the
   seed rects as the minimum sizes; the places, the routes and the comments
   of the full layout, the text sizes estimated for every element */
int cyberiada_arrange_document_geometry(CyberiadaDocument* doc, int reconstruct_sm)
{
	return cyberiada_seeded_document_geometry(doc, reconstruct_sm, 1, NULL);
}

int cyberiada_arrange_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
											 const CyberiadaLayoutOptions* options)
{
	return cyberiada_seeded_document_geometry(doc, reconstruct_sm, 1, options);
}

static int cyberiada_node_has_geometry(CyberiadaNode* node)
{
	while (node) {
		if (node->geometry_point || node->geometry_rect) {
			return 1;
		}
		if (node->children) {
			int found = cyberiada_node_has_geometry(node->children);
			if (found) {
				return 1;
			}
		}
		node = node->next;
	}
	return 0;
}

int cyberiada_document_has_geometry(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;
	CyberiadaEdge* edge;

	if (!doc) {
		return 0;
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (cyberiada_node_has_geometry(sm->nodes)) {
			return 1;
		}
		edge = sm->edges;
		while (edge) {
			if (edge->geometry_polyline ||
				edge->geometry_source_point ||
				edge->geometry_target_point ||
				edge->geometry_label_point ||
				edge->geometry_label_rect) {
				
				return 1;
			}
			edge = edge->next;
		}	
	}
	
	return 0;
}

int cyberiada_document_declared_geometry(CyberiadaDocument* doc, CyberiadaGeometryFormat* format)
{
	CyberiadaMetaStringList* s;

	if (!doc || !format) {
		return CYBERIADA_BAD_PARAMETER;
	}

	if (!doc->meta_info) {
		return CYBERIADA_NOT_FOUND;
	}

	for (s = doc->meta_info->strings; s; s = s->next) {
		if (!s->name || !s->value || strcmp(s->name, CYBERIADA_META_GEOMETRY) != 0) {
			continue;
		}
		if (strcmp(s->value, CYBERIADA_META_GEOM_NONE) == 0) {
			*format = cybgeomNone;
		} else if (strcmp(s->value, CYBERIADA_META_GEOM_SHORT) == 0) {
			*format = cybgeomShort;
		} else if (strcmp(s->value, CYBERIADA_META_GEOM_FULL) == 0) {
			*format = cybgeomFull;
		} else {
			break;
		}
		return CYBERIADA_NO_ERROR;
	}

	return CYBERIADA_NOT_FOUND;
}

static int cyberiada_loose_rect(const CyberiadaRect* rect)
{
	return rect && (rect->width == 0.0 || rect->height == 0.0);
}

static void cyberiada_repair_loose_rect(CyberiadaRect* rect)
{
	if (!rect) {
		return;
	}
	if (rect->width == 0.0) {
		rect->width = CYBERIADA_LOOSE_NODE_WIDTH;
	}
	if (rect->height == 0.0) {
		rect->height = CYBERIADA_LOOSE_NODE_HEIGHT;
	}
}

/* The extent of the children in the coordinates of the node; the children
   coordinates are relative to the left top corner of the node (7.2.1) */
static int cyberiada_children_extent(const CyberiadaNode* node, double* w, double* h)
{
	const CyberiadaNode* c;
	int found = 0;

	for (c = node->children; c; c = c->next) {
		double cw, ch;
		if (c->geometry_rect) {
			cw = c->geometry_rect->x + c->geometry_rect->width;
			ch = c->geometry_rect->y + c->geometry_rect->height;
		} else if (c->geometry_point) {
			cw = c->geometry_point->x;
			ch = c->geometry_point->y;
		} else if (c->children) {
			/* a container with no geometry of its own shares the node coordinates */
			cw = ch = 0.0;
			if (!cyberiada_children_extent(c, &cw, &ch)) {
				continue;
			}
		} else {
			continue;
		}
		if (!found || cw > *w) *w = cw;
		if (!found || ch > *h) *h = ch;
		found = 1;
	}

	return found;
}

/* The room the neighbours leave for the node: a sibling anchor or an own
   transition label caps the size on the axis it lies on */
static void cyberiada_loose_bounds(const CyberiadaNode* node, const CyberiadaNode* siblings,
								   const CyberiadaEdge* edges, double* w, double* h)
{
	const CyberiadaNode* s;
	const CyberiadaEdge* e;
	double x = node->geometry_rect->x;
	double y = node->geometry_rect->y;

	for (s = siblings; s; s = s->next) {
		double dx, dy;
		if (s == node || !s->geometry_rect) {
			continue;
		}
		dx = s->geometry_rect->x - x;
		dy = s->geometry_rect->y - y;
		if (dx > 0.0 && dx >= fabs(dy) && dx - CYBERIADA_LOOSE_PADDING < *w) {
			*w = dx - CYBERIADA_LOOSE_PADDING;
		}
		if (dy > 0.0 && dy > fabs(dx) && dy - CYBERIADA_LOOSE_PADDING < *h) {
			*h = dy - CYBERIADA_LOOSE_PADDING;
		}
	}

	/* the label is placed in the coordinates of the source node (7.2.1) */
	for (e = edges; e; e = e->next) {
		double lx, ly;
		if (e->source != node) {
			continue;
		}
		if (e->geometry_label_point) {
			lx = e->geometry_label_point->x;
			ly = e->geometry_label_point->y;
		} else if (e->geometry_label_rect) {
			lx = e->geometry_label_rect->x;
			ly = e->geometry_label_rect->y;
		} else {
			continue;
		}
		if (lx <= 0.0 || ly <= 0.0) {
			continue;
		}
		if (lx >= ly) {
			if (lx - CYBERIADA_LOOSE_PADDING < *w) {
				*w = lx - CYBERIADA_LOOSE_PADDING;
			}
		} else if (ly - CYBERIADA_LOOSE_PADDING < *h) {
			*h = ly - CYBERIADA_LOOSE_PADDING;
		}
	}
}

static void cyberiada_size_loose_node(CyberiadaNode* node, double avail_w, double avail_h)
{
	CyberiadaRect* r = node->geometry_rect;
	double ew = 0.0, eh = 0.0;
	int content = cyberiada_children_extent(node, &ew, &eh);

	if (r->width == 0.0) {
		double w = content ? ew + CYBERIADA_LOOSE_PADDING : CYBERIADA_LOOSE_NODE_WIDTH;
		if (w > avail_w) w = avail_w;
		if (w < CYBERIADA_LOOSE_MIN_SIZE) w = CYBERIADA_LOOSE_MIN_SIZE;
		r->width = w;
	}
	if (r->height == 0.0) {
		double h = content ? eh + CYBERIADA_LOOSE_PADDING : CYBERIADA_LOOSE_NODE_HEIGHT;
		if (h > avail_h) h = avail_h;
		if (h < CYBERIADA_LOOSE_MIN_SIZE) h = CYBERIADA_LOOSE_MIN_SIZE;
		r->height = h;
	}
}

/* Size the loose rects top down (the room left by the neighbours) and
   bottom up (the room the content needs), see 7.2.2 */
static void cyberiada_size_loose_nodes(CyberiadaNode* nodes, const CyberiadaEdge* edges,
									   double avail_w, double avail_h)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		double w = avail_w, h = avail_h;

		if (n->geometry_rect) {
			w -= n->geometry_rect->x;
			h -= n->geometry_rect->y;
			cyberiada_loose_bounds(n, nodes, edges, &w, &h);
		}
		if (n->children) {
			cyberiada_size_loose_nodes(n->children, edges, w, h);
		}
		if (n->geometry_rect) {
			cyberiada_size_loose_node(n, w, h);
		}
	}
}

int cyberiada_size_loose_document_geometry(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;

	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		cyberiada_size_loose_nodes(sm->nodes, sm->edges, HUGE_VAL, HUGE_VAL);
	}

	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * The non-strict dialects geometry
 * ----------------------------------------------------------------------------- */

#define CYBERIADA_ARENA_RECT_NODES (cybNodeSimpleState | cybNodeCompositeState | cybNodeSubmachineState | \
									cybNodeChoice | cybNodeComment | cybNodeFormalComment)

/* the extent of the children around the centre of the node (Arena frame) */
static void cyberiada_arena_extent(const CyberiadaNode* nodes, double point_size, double* w, double* h)
{
	const CyberiadaNode* c;

	for (c = nodes; c; c = c->next) {
		double cw, ch;
		if (c->geometry_rect) {
			cw = fabs(c->geometry_rect->x) + c->geometry_rect->width / 2.0;
			ch = fabs(c->geometry_rect->y) + c->geometry_rect->height / 2.0;
		} else if (c->geometry_point) {
			cw = fabs(c->geometry_point->x) + point_size / 2.0;
			ch = fabs(c->geometry_point->y) + point_size / 2.0;
		} else {
			if (c->children) cyberiada_arena_extent(c->children, point_size, w, h);
			continue;
		}
		if (cw > *w) *w = cw;
		if (ch > *h) *h = ch;
	}
}

/* move the children from the Arena frame (centre of the parent, y up) to the
   standard one (left top corner of the parent, y down, 7.2.1) */
static void cyberiada_arena_place(CyberiadaNode* nodes, double pw, double ph)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		if (n->geometry_rect) {
			n->geometry_rect->x = n->geometry_rect->x - n->geometry_rect->width / 2.0 + pw / 2.0;
			n->geometry_rect->y = -n->geometry_rect->y - n->geometry_rect->height / 2.0 + ph / 2.0;
		} else if (n->geometry_point) {
			n->geometry_point->x = n->geometry_point->x + pw / 2.0;
			n->geometry_point->y = -n->geometry_point->y + ph / 2.0;
		} else if (n->children) {
			/* a region with no geometry of its own shares the parent frame */
			cyberiada_arena_place(n->children, pw, ph);
		}
	}
}

/* size the node bottom up: the texts and the children around its centre */
static void cyberiada_arena_node(CyberiadaNode* node, const HTLayoutOptions* opts)
{
	CyberiadaNode* c;
	CyberiadaRect* r;
	double w = 0.0, h = 0.0, ew = 0.0, eh = 0.0;

	for (c = node->children; c; c = c->next) {
		cyberiada_arena_node(c, opts);
	}
	if (!(node->type & CYBERIADA_ARENA_RECT_NODES) || !node->geometry_point || node->geometry_rect) {
		return;
	}
	if (node->type == cybNodeChoice) {
		w = h = opts->point_size;
	} else {
		double footer;
		cyberiada_node_text_size(node, opts, &w, &h, &footer);
		h += footer;
	}
	if (node->children) {
		cyberiada_arena_extent(node->children, opts->point_size, &ew, &eh);
		/* the children keep their offsets, the title goes above them */
		if (2.0 * (ew + opts->padding) > w) w = 2.0 * (ew + opts->padding);
		h = 2.0 * (eh + opts->padding + h);
	}
	r = htree_new_rect();
	if (!r) {
		return;
	}
	r->x = node->geometry_point->x;
	r->y = node->geometry_point->y;
	r->width = w;
	r->height = h;
	htree_destroy_point(node->geometry_point);
	node->geometry_point = NULL;
	node->geometry_rect = r;
	cyberiada_arena_place(node->children, w, h);
}

int cyberiada_arena_document_geometry(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;
	CyberiadaEdge* e;
	HTLayoutOptions opts;

	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	htree_default_layout_options(&opts);
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!sm->nodes) {
			continue;
		}
		cyberiada_arena_node(sm->nodes, &opts);
		if (!sm->nodes->geometry_rect) {
			/* the top level nodes keep the Arena origin */
			cyberiada_arena_place(sm->nodes->children, 0.0, 0.0);
		}
		for (e = sm->edges; e; e = e->next) {
			/* the Arena label position has no defined frame */
			if (e->geometry_label_point) {
				ERROR("warning: dropping the label point of the Arena edge %s\n", e->id);
				htree_destroy_point(e->geometry_label_point);
				e->geometry_label_point = NULL;
			}
			if (e->geometry_label_rect) {
				ERROR("warning: dropping the label rect of the Arena edge %s\n", e->id);
				htree_destroy_rect(e->geometry_label_rect);
				e->geometry_label_rect = NULL;
			}
		}
	}

	return CYBERIADA_NO_ERROR;
}

/* Lapki: a point on a rect node becomes a loose rect (7.2.2), the -1 x -1
   rect cyberiadaml-js writes for a point becomes the point again; a sized
   rect on a point node (7.2.1 SHOULD) becomes its centre */
static void cyberiada_lapki_nodes(CyberiadaNode* nodes, int* changed)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		if ((n->type & NODE_GEOMETRY_RECT) && n->type != cybNodeRegion &&
			n->geometry_point && !n->geometry_rect) {
			CyberiadaRect* r = htree_new_rect();
			if (r) {
				ERROR("warning: the point geometry of the rect node %s read as a loose rect\n", n->id);
				r->x = n->geometry_point->x;
				r->y = n->geometry_point->y;
				r->width = r->height = 0.0;
				htree_destroy_point(n->geometry_point);
				n->geometry_point = NULL;
				n->geometry_rect = r;
				*changed = 1;
			}
		} else if ((n->type & NODE_GEOMETRY_POINT) && n->geometry_rect && !n->geometry_point) {
			/* the -1 x -1 rect is the cyberiadaml-js point, a sized rect gives its centre */
			CyberiadaPoint* p = htree_new_point();
			if (p) {
				CyberiadaRect* r = n->geometry_rect;
				int js_point = (r->width == -1.0 && r->height == -1.0);
				ERROR("warning: the rect of the point node %s read as a point\n", n->id);
				p->x = js_point ? r->x : r->x + r->width / 2.0;
				p->y = js_point ? r->y : r->y + r->height / 2.0;
				htree_destroy_rect(r);
				n->geometry_rect = NULL;
				n->geometry_point = p;
				if (js_point) {
					*changed = 1;
				}
			}
		}
		if (n->children) {
			cyberiada_lapki_nodes(n->children, changed);
		}
	}
}

int cyberiada_lapki_document_geometry(CyberiadaDocument* doc, int* changed)
{
	CyberiadaSM* sm;

	if (!doc || !changed) {
		return CYBERIADA_BAD_PARAMETER;
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		cyberiada_lapki_nodes(sm->nodes, changed);
	}

	return CYBERIADA_NO_ERROR;
}

int cyberiada_check_edges_geometry(CyberiadaEdge* edges)
{
	CyberiadaEdge* e;

	for (e = edges; e; e = e->next) {
		if (e->type == cybEdgeComment &&
			(e->geometry_label_point || e->geometry_label_rect)) {
			ERROR("Comment edge %s has label geometry\n", e->id);
			return CYBERIADA_FORMAT_ERROR;
		}
	}

	return CYBERIADA_NO_ERROR;
}

int cyberiada_repair_edges_geometry(CyberiadaEdge* edges)
{
	CyberiadaEdge* e;

	for (e = edges; e; e = e->next) {
		if (e->type != cybEdgeComment) {
			continue;
		}
		if (e->geometry_label_point) {
			ERROR("warning: dropping the label point of the comment edge %s\n", e->id);
			htree_destroy_point(e->geometry_label_point);
			e->geometry_label_point = NULL;
		}
		if (e->geometry_label_rect) {
			ERROR("warning: dropping the label rect of the comment edge %s\n", e->id);
			htree_destroy_rect(e->geometry_label_rect);
			e->geometry_label_rect = NULL;
		}
	}

	return CYBERIADA_NO_ERROR;
}

int cyberiada_repair_nodes_geometry(CyberiadaNode* nodes)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		if (n->type == cybNodeInitial || n->type == cybNodeFinal || n->type == cybNodeTerminate) {
			if (n->geometry_rect) {
				ERROR("warning: dropping the rect geometry of the point node %s\n", n->id);
				htree_destroy_rect(n->geometry_rect);
				n->geometry_rect = NULL;
			}
		} else if (n->type == cybNodeSM || n->type == cybNodeSimpleState || n->type == cybNodeCompositeState ||
				   n->type == cybNodeSubmachineState || n->type == cybNodeChoice ||
				   n->type == cybNodeComment || n->type == cybNodeFormalComment) {
			if (n->geometry_point) {
				ERROR("warning: dropping the point geometry of the rect node %s\n", n->id);
				htree_destroy_point(n->geometry_point);
				n->geometry_point = NULL;
			}
			if (cyberiada_loose_rect(n->geometry_rect)) {
				ERROR("warning: sizing the loose rect of the node %s\n", n->id);
				cyberiada_repair_loose_rect(n->geometry_rect);
			}
		}
		if (n->children) {
			cyberiada_repair_nodes_geometry(n->children);
		}
	}

	return CYBERIADA_NO_ERROR;
}

int cyberiada_check_nodes_geometry(CyberiadaNode* nodes, CyberiadaGeometryFormat format)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		if (n->type == cybNodeInitial || n->type == cybNodeFinal || n->type == cybNodeTerminate) {
			if (n->geometry_rect) {
				ERROR("Point node %s has rect geometry\n", n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if (n->type == cybNodeSM || n->type == cybNodeSimpleState || n->type == cybNodeCompositeState ||
				   n->type == cybNodeSubmachineState || n->type == cybNodeChoice ||
				   n->type == cybNodeComment || n->type == cybNodeFormalComment ||
				   n->type == cybNodeArchitecture || n->type == cybNodeElement || n->type == cybNodeLevel) {
			if (n->geometry_point) {
				ERROR("Rect (node %s) has point geometry\n", n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (format == cybgeomFull && cyberiada_loose_rect(n->geometry_rect)) {
				/* only the extended format sizes the rect exactly (9.1) */
				ERROR("Rect (node %s) has zero width or height\n", n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
		}
		if (n->children) {
			int res = cyberiada_check_nodes_geometry(n->children, format);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	
	return CYBERIADA_NO_ERROR;	
}
