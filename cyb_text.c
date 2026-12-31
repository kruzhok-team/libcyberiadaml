/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * CyberiadaML-Text: the text notation of a diagram, the writer and the references
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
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
#include <stdlib.h>
#include <string.h>

#include "cyberiadaml.h"
#include "cyb_graph.h"
#include "cyb_string.h"
#include "cyb_error.h"

/* the clauses are those of docs/TEXT-notation.md of cyberiadaml-compat-tests */

#define TEXT_FORMAT              "CyberiadaML-Text-0.1"
#define TEXT_INDENT              "  "
#define TEXT_PATH_SEPARATOR      "::"
#define TEXT_ARROW               "->"
#define TEXT_KIND_MARK           '#'      /* #final2, Idle#2, the number of a transition */
#define TEXT_KIND_PREFIX         "#"
#define TEXT_DEFER               "defer"
#define TEXT_NAME_FRAGMENT       "name"
#define TEXT_COMPONENT           "component"
#define TEXT_NUMBER_MAX          32
#define TEXT_BUFFER_START        1024
#define TEXT_COMPONENT_PREFIX    CYBERIADA_COMPONENT_NODE_TITLE " "

#define SIZE_OF_ARRAY(a)         (sizeof(a) / sizeof(*(a)))
#define IS_CONTINUATION(c)       (((unsigned char)(c) & 0xc0) == 0x80)

/* -----------------------------------------------------------------------------
 * The words
 * ----------------------------------------------------------------------------- */

typedef struct {
	CyberiadaNodeType type;
	const char*       word;       /* the word of the element line */
	const char*       step;       /* the word of a reference to an unnamed element */
} TextKind;

static const TextKind text_kinds[] = {
	{cybNodeSM,              "sm",            "sm"},
	{cybNodeSimpleState,     "state",         "state"},
	{cybNodeCompositeState,  "state",         "state"},
	{cybNodeRegion,          "region",        "region"},
	{cybNodeSubmachineState, "submachine",    "submachine"},
	{cybNodeComment,         "comment",       "comment"},
	{cybNodeFormalComment,   "formal",        "formal"},
	{cybNodeInitial,         "initial",       "initial"},
	{cybNodeFinal,           "final",         "final"},
	{cybNodeChoice,          "choice",        "choice"},
	{cybNodeTerminate,       "terminate",     "terminate"},
	{cybNodeEntryPoint,      "entry point",   "entry-point"},
	{cybNodeExitPoint,       "exit point",    "exit-point"},
	{cybNodeShallowHistory,  "history",       "history"},
	{cybNodeDeepHistory,     "deep history",  "deep-history"},
	{cybNodeFork,            "fork",          "fork"},
	{cybNodeJoin,            "join",          "join"}
};

/* the words a line starts with: an event with such a first word is quoted */
static const char* const text_keywords[] = {
	"format", "meta", "sm", "state", "region", "initial", "final", "terminate", "choice",
	"history", "deep", "entry", "exit", "do", "submachine", "fork", "join", "formal",
	TEXT_COMPONENT, "comment", "propagate", "block", TEXT_DEFER
};

/* the words that may follow the kind of an element: a name equal to one is quoted too */
static const char* const text_additions[] = {
	"as", "of", "on", "markup"
};

/* the letters and the digits outside ASCII written without the quotes: a name with any
   other character is quoted, which is always correct */
static const struct {
	unsigned long first;
	unsigned long last;
} text_letters[] = {
	{0x00c0, 0x00d6}, {0x00d8, 0x00f6}, {0x00f8, 0x024f},    /* Latin */
	{0x0388, 0x038a}, {0x038e, 0x03a1}, {0x03a3, 0x03ce},    /* Greek */
	{0x0400, 0x0481}, {0x048a, 0x052f},                      /* Cyrillic */
	{0x0531, 0x0556}, {0x0561, 0x0587},                      /* Armenian */
	{0x05d0, 0x05ea},                                        /* Hebrew */
	{0x10d0, 0x10fa},                                        /* Georgian */
	{0x3041, 0x3096}, {0x30a1, 0x30fa},                      /* Japanese */
	{0x4e00, 0x9fff},                                        /* CJK */
	{0xac00, 0xd7a3}                                         /* Korean */
};

/* the metainformation of the drawing (section 4) */
static const char* const text_geometry_meta[] = {
	CYBERIADA_META_GEOMETRY,
	CYBERIADA_META_REGION_GEOMETRY
};

static const TextKind* text_kind(CyberiadaNodeType type)
{
	size_t i;
	for (i = 0; i < SIZE_OF_ARRAY(text_kinds); i++) {
		if (text_kinds[i].type == type) {
			return text_kinds + i;
		}
	}
	return NULL;
}

static int text_in_list(const char* const* list, size_t size, const char* word, size_t len)
{
	size_t i;
	for (i = 0; i < size; i++) {
		if (strlen(list[i]) == len && strncmp(list[i], word, len) == 0) {
			return 1;
		}
	}
	return 0;
}

static int text_is_set(const char* s)
{
	return s && *s;
}

static int text_is_ascii_word(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/* the length of the word character at s, 0 for any other one */
static size_t text_word_char(const char* s)
{
	const unsigned char* u = (const unsigned char*)s;
	unsigned long code;
	size_t len, i;

	if (*u < 0x80) {
		return text_is_ascii_word(*s) ? 1 : 0;
	}
	if ((*u & 0xe0) == 0xc0) {
		len = 2;
		code = *u & 0x1f;
	} else if ((*u & 0xf0) == 0xe0) {
		len = 3;
		code = *u & 0x0f;
	} else {
		return 0;
	}
	for (i = 1; i < len; i++) {
		if (!IS_CONTINUATION(s[i])) {
			return 0;
		}
		code = (code << 6) | (u[i] & 0x3f);
	}
	for (i = 0; i < SIZE_OF_ARRAY(text_letters); i++) {
		if (code >= text_letters[i].first && code <= text_letters[i].last) {
			return len;
		}
	}
	return 0;
}

static size_t text_word_len(const char* s)
{
	size_t len = 0, c;
	while ((c = text_word_char(s + len)) > 0) {
		len += c;
	}
	return len;
}

/* -----------------------------------------------------------------------------
 * The growing string; the first error stays in it, so the writer checks it once
 * ----------------------------------------------------------------------------- */

typedef struct {
	char*  data;
	size_t size;
	size_t capacity;
	int    res;
} TextBuffer;

static void text_init(TextBuffer* b)
{
	memset(b, 0, sizeof(TextBuffer));
	b->res = CYBERIADA_NO_ERROR;
}

static void text_put_len(TextBuffer* b, const char* s, size_t len)
{
	if (b->res != CYBERIADA_NO_ERROR) {
		return;
	}
	if (b->size + len + 1 > b->capacity) {
		size_t capacity = b->capacity ? b->capacity : TEXT_BUFFER_START;
		char* data;
		while (b->size + len + 1 > capacity) {
			capacity *= 2;
		}
		data = (char*)realloc(b->data, capacity);
		if (!data) {
			b->res = CYBERIADA_MEMORY_ERROR;
			return;
		}
		b->data = data;
		b->capacity = capacity;
	}
	memcpy(b->data + b->size, s, len);
	b->size += len;
	b->data[b->size] = 0;
}

static void text_put(TextBuffer* b, const char* s)
{
	text_put_len(b, s, strlen(s));
}

static void text_put_number(TextBuffer* b, size_t number)
{
	char s[TEXT_NUMBER_MAX];
	snprintf(s, sizeof(s), "%lu", (unsigned long)number);
	text_put(b, s);
}

static void text_put_indent(TextBuffer* b, size_t depth)
{
	while (depth-- > 0) {
		text_put(b, TEXT_INDENT);
	}
}

/* the string of the buffer, an empty one included; the buffer gives it away */
static int text_take(TextBuffer* b, char** target, size_t* size)
{
	text_put_len(b, "", 0);
	if (b->res != CYBERIADA_NO_ERROR) {
		free(b->data);
		return b->res;
	}
	*target = b->data;
	if (size) {
		*size = b->size;
	}
	return CYBERIADA_NO_ERROR;
}

static void text_put_quoted(TextBuffer* b, const char* s)
{
	text_put(b, "\"");
	for (; *s; s++) {
		if (*s == '\n') {
			text_put(b, "\\n");
			continue;
		}
		if (*s == '"' || *s == '\\') {
			text_put(b, "\\");
		}
		text_put_len(b, s, 1);
	}
	text_put(b, "\"");
}

static void text_put_name(TextBuffer* b, const char* name)
{
	size_t len = strlen(name);
	if (len > 0 && text_word_len(name) == len) {
		text_put(b, name);
	} else {
		text_put_quoted(b, name);
	}
}

/* the name in the line of its element: not mistaken for a keyword */
static void text_put_own_name(TextBuffer* b, const char* name)
{
	size_t len = strlen(name);
	if (text_in_list(text_keywords, SIZE_OF_ARRAY(text_keywords), name, len) ||
		text_in_list(text_additions, SIZE_OF_ARRAY(text_additions), name, len)) {
		text_put_quoted(b, name);
	} else {
		text_put_name(b, name);
	}
}

/* -----------------------------------------------------------------------------
 * The text blocks
 * ----------------------------------------------------------------------------- */

static int text_is_space(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
}

/* the length of the line at s without the trailing spaces; next: the next line or NULL */
static size_t text_line(const char* s, const char** next)
{
	const char* end = strchr(s, '\n');
	size_t len = end ? (size_t)(end - s) : strlen(s);
	*next = end ? end + 1 : NULL;
	while (len > 0 && text_is_space(s[len - 1])) {
		len--;
	}
	return len;
}

/* the lines of the text without the empty ones around it and the common indent */
typedef struct {
	const char* start;
	size_t      count;    /* the lines up to the last not empty one */
	size_t      indent;
} TextBlock;

static void text_block(const char* text, TextBlock* block)
{
	const char *s, *next;
	size_t len, spaces, number = 0;

	block->start = NULL;
	block->count = 0;
	block->indent = 0;
	for (s = text; s; s = next) {
		len = text_line(s, &next);
		if (block->start) {
			number++;
		}
		if (!len) {
			continue;
		}
		for (spaces = 0; spaces < len && s[spaces] == ' '; spaces++);
		if (!block->start) {
			block->start = s;
			block->indent = spaces;
			number = 1;
		} else if (spaces < block->indent) {
			block->indent = spaces;
		}
		block->count = number;
	}
}

static void text_put_block(TextBuffer* b, const TextBlock* block, size_t depth)
{
	const char *s = block->start, *next;
	size_t i, len;
	for (i = 0; i < block->count; i++, s = next) {
		len = text_line(s, &next);
		if (len) {
			text_put_indent(b, depth);
			text_put_len(b, s + block->indent, len - block->indent);
		}
		text_put(b, "\n");
	}
}

/* the text after a slash: in the line or as a block under it */
static void text_put_text(TextBuffer* b, const char* text, size_t depth)
{
	TextBlock block;
	const char* next;
	text_block(text, &block);
	if (block.count == 1) {
		text_put(b, " ");
		text_put_len(b, block.start + block.indent, text_line(block.start, &next) - block.indent);
	}
	text_put(b, "\n");
	if (block.count > 1) {
		text_put_block(b, &block, depth + 1);
	}
}

/* -----------------------------------------------------------------------------
 * The index of a document: the elements of the text with their labels
 * ----------------------------------------------------------------------------- */

typedef struct _TextItem {
	const CyberiadaNode* node;
	const TextKind*      kind;
	struct _TextItem*    parent;
	struct _TextItem*    children;
	struct _TextItem*    next;
	char*                label;       /* the step of a path */
} TextItem;

/* the items of a state machine in the document order, the machine is the first */
typedef struct _TextIndex {
	const CyberiadaSM*   sm;
	TextItem*            items;
	size_t               count;
	struct _TextIndex*   next;
} TextIndex;

static size_t text_count_nodes(const CyberiadaNode* node)
{
	size_t count = 0;
	for (; node; node = node->next) {
		count += 1 + text_count_nodes(node->children);
	}
	return count;
}

/* the only region of a state without a name is not written */
static int text_is_implicit_region(const CyberiadaNode* node)
{
	const CyberiadaNode* n;
	if (node->type != cybNodeRegion || !node->parent ||
		text_is_set(node->title) || text_is_set(node->formal_title)) {
		return 0;
	}
	for (n = node->parent->children; n; n = n->next) {
		if (n != node && n->type == cybNodeRegion) {
			return 0;
		}
	}
	return 1;
}

static int text_add_items(TextIndex* index, const CyberiadaNode* nodes, TextItem* parent)
{
	const CyberiadaNode* n;
	TextItem **last, *item;
	int res;

	for (n = nodes; n; n = n->next) {
		if (cyberiada_graph_node_is_meta(n)) {
			continue;
		}
		if (text_is_implicit_region(n)) {
			if ((res = text_add_items(index, n->children, parent)) != CYBERIADA_NO_ERROR) {
				return res;
			}
			continue;
		}
		item = index->items + index->count++;
		item->node = n;
		item->kind = text_kind(n->type);
		item->parent = parent;
		if (!item->kind) {
			ERROR("The node %s has no text notation\n", n->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (parent) {
			for (last = &(parent->children); *last; last = &((*last)->next));
			*last = item;
		}
		if ((res = text_add_items(index, n->children, item)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the name, with a number when an earlier sibling has it, or #kind, with a number when
   there are several (section 6) */
static int text_make_label(TextItem* item, const TextItem* siblings)
{
	const TextItem* s;
	size_t number = 0, count = 0;
	int named = text_is_set(item->node->title);
	TextBuffer b;

	for (s = siblings; s; s = s->next) {
		if (named ? cyberiada_string_compare(s->node->title, item->node->title) == 0 :
			(s->kind->step == item->kind->step && !text_is_set(s->node->title))) {
			count++;
			if (s == item) {
				number = count;
			}
		}
	}
	text_init(&b);
	if (named) {
		text_put_name(&b, item->node->title);
		if (number > 1) {
			text_put(&b, TEXT_KIND_PREFIX);
			text_put_number(&b, number);
		}
	} else {
		text_put(&b, TEXT_KIND_PREFIX);
		text_put(&b, item->kind->step);
		if (count > 1) {
			text_put_number(&b, number);
		}
	}
	return text_take(&b, &(item->label), NULL);
}

static void text_free_index(TextIndex* index)
{
	TextIndex* next;
	size_t i;
	for (; index; index = next) {
		next = index->next;
		for (i = 0; i < index->count; i++) {
			free(index->items[i].label);
		}
		free(index->items);
		free(index);
	}
}

static int text_new_index(const CyberiadaDocument* doc, TextIndex** first)
{
	const CyberiadaSM* sm;
	TextIndex **last = first, *index;
	size_t i;
	int res;

	*first = NULL;
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!sm->nodes) {
			continue;
		}
		index = (TextIndex*)calloc(1, sizeof(TextIndex));
		if (!index) {
			return CYBERIADA_MEMORY_ERROR;
		}
		*last = index;
		last = &(index->next);
		index->sm = sm;
		index->items = (TextItem*)calloc(text_count_nodes(sm->nodes), sizeof(TextItem));
		if (!index->items) {
			return CYBERIADA_MEMORY_ERROR;
		}
		if ((res = text_add_items(index, sm->nodes, NULL)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		for (i = 1; i < index->count; i++) {
			if (!index->items[i].parent) {
				ERROR("The state machine %s has several root nodes\n", sm->nodes->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if ((res = text_make_label(index->items + i,
									   index->items[i].parent->children)) != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	/* the machines are the siblings of each other for their labels only */
	for (index = *first; index; index = index->next) {
		index->items->next = index->next ? index->next->items : NULL;
	}
	for (index = *first; index; index = index->next) {
		if ((res = text_make_label(index->items, (*first)->items)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static const TextItem* text_find_item(const TextIndex* index, const CyberiadaNode* node)
{
	size_t i;
	for (i = 0; i < index->count; i++) {
		if (index->items[i].node == node) {
			return index->items + i;
		}
	}
	return NULL;
}

/* -----------------------------------------------------------------------------
 * The references (section 6)
 * ----------------------------------------------------------------------------- */

typedef struct {
	const TextItem* item;
	int             several;
} TextMatch;

static void text_walk(const TextItem* scope, const char* const* path, size_t size, TextMatch* match);

static int text_step(const TextItem* children, int regions, const char* const* path, size_t size,
					 TextMatch* match)
{
	const TextItem* c;
	int found = 0;
	for (c = children; c; c = c->next) {
		if ((c->node->type == cybNodeRegion) == regions && strcmp(c->label, *path) == 0) {
			text_walk(c, path + 1, size - 1, match);
			found = 1;
		}
	}
	return found;
}

/* the elements the path leads to from the scope; the regions may be omitted in it */
static void text_walk(const TextItem* scope, const char* const* path, size_t size, TextMatch* match)
{
	const TextItem* c;
	if (!size) {
		if (match->item && match->item != scope) {
			match->several = 1;
		}
		match->item = scope;
		return;
	}
	if (text_step(scope->children, 0, path, size, match) ||
		text_step(scope->children, 1, path, size, match)) {
		return;
	}
	for (c = scope->children; c; c = c->next) {
		if (c->node->type == cybNodeRegion) {
			text_step(c->children, 0, path, size, match);
		}
	}
}

/* the reference read at the level of the scope: the level, the outer ones, the machine */
static void text_resolve(const TextIndex* index, const TextItem* scope, int absolute,
						 const char* const* path, size_t size, TextMatch* match)
{
	size_t i;
	if (absolute) {
		text_walk(index->items, path, size, match);
		return;
	}
	for (; scope; scope = scope->parent) {
		text_walk(scope, path, size, match);
		if (match->item) {
			return;
		}
	}
	for (i = 0; i < index->count; i++) {
		text_walk(index->items + i, path, size, match);
	}
}

static const TextItem* text_level(const TextItem* item)
{
	return item->parent ? item->parent : item;
}

static int text_leads_to(const TextIndex* index, const TextItem* from, int absolute,
						 const char* const* path, size_t size, const TextItem* item)
{
	TextMatch match = {NULL, 0};
	text_resolve(index, text_level(from), absolute, path, size, &match);
	return match.item == item && !match.several;
}

static void text_put_path(TextBuffer* b, int absolute, const char* const* path, size_t size)
{
	size_t i;
	for (i = 0; i < size; i++) {
		if (i || absolute) {
			text_put(b, TEXT_PATH_SEPARATOR);
		}
		text_put(b, path[i]);
	}
}

/* the shortest reference to the item in a line of the item from */
static void text_put_reference(TextBuffer* b, const TextIndex* index, const TextItem* from,
							   const TextItem* item)
{
	const TextItem* p;
	const char** path;
	size_t depth = 0, size, used, regions;
	int absolute, found = 0;

	if (b->res != CYBERIADA_NO_ERROR) {
		return;
	}
	for (p = item; p->parent; p = p->parent) {
		depth++;
	}
	if (!depth) {
		ERROR("The edge of %s leads to its state machine\n", from->node->id);
		b->res = CYBERIADA_FORMAT_ERROR;
		return;
	}
	path = (const char**)calloc(depth, sizeof(*path));
	if (!path) {
		b->res = CYBERIADA_MEMORY_ERROR;
		return;
	}
	for (absolute = 0; absolute <= 1 && !found; absolute++) {
		for (regions = 0; regions <= 1 && !found; regions++) {
			used = 0;
			for (p = item; p->parent; p = p->parent) {
				if (regions || p == item || p->node->type != cybNodeRegion) {
					path[depth - ++used] = p->label;
				}
			}
			for (size = absolute ? used : 1; size <= used && !found; size++) {
				if (text_leads_to(index, from, absolute, path + depth - size, size, item)) {
					text_put_path(b, absolute, path + depth - size, size);
					found = 1;
				}
			}
		}
	}
	free(path);
	if (!found) {
		ERROR("The node %s has no text reference\n", item->node->id);
		b->res = CYBERIADA_FORMAT_ERROR;
	}
}

/* -----------------------------------------------------------------------------
 * The behavior and the transitions
 * ----------------------------------------------------------------------------- */

static int text_is_transition(const CyberiadaEdge* e)
{
	return e->type == cybEdgeLocalTransition || e->type == cybEdgeExternalTransition;
}

static int text_ends_with_word(const char* s, size_t len, const char* word)
{
	size_t word_len = strlen(word);
	return len > word_len && strncmp(s + len - word_len, word, word_len) == 0 &&
		s[len - word_len - 1] == ' ';
}

/* the event is written as it is: the words with the dots and the parameters (section 5) */
static int text_is_plain_event(const char* event)
{
	size_t len = text_word_len(event), c;
	if (!len || text_in_list(text_keywords, SIZE_OF_ARRAY(text_keywords), event, len)) {
		return 0;
	}
	while (event[len] == '.' || event[len] == ' ' || text_word_char(event + len) > 0) {
		c = text_word_char(event + len);
		len += c ? c : 1;
	}
	if (event[len] == '(') {
		len += 1 + strcspn(event + len + 1, "()\n");
		return event[len] == ')' && !event[len + 1];
	}
	return !event[len] && event[len - 1] != ' ' &&
		!text_ends_with_word(event, len, "propagate") && !text_ends_with_word(event, len, "block");
}

/* a bracket of the guard is escaped unless it is already */
static void text_put_guard(TextBuffer* b, const char* guard, size_t depth)
{
	int escaped = 0;
	for (; *guard; guard++) {
		if ((*guard == '[' || *guard == ']') && !escaped) {
			text_put(b, "\\");
		}
		text_put_len(b, guard, 1);
		if (*guard == '\n') {
			text_put_indent(b, depth + 1);
		}
		escaped = *guard == '\\' && !escaped;
	}
}

/* the event, the guard and the flag, a space after each */
static void text_put_head(TextBuffer* b, const CyberiadaAction* a, int flag, size_t depth)
{
	if (!a) {
		return;
	}
	if (text_is_set(a->trigger)) {
		if (text_is_plain_event(a->trigger)) {
			text_put(b, a->trigger);
		} else {
			text_put_quoted(b, a->trigger);
		}
		text_put(b, " ");
	}
	if (text_is_set(a->guard)) {
		text_put(b, "[");
		text_put_guard(b, a->guard, depth);
		text_put(b, "] ");
	}
	if (flag && a->propagation == cybEventPropagationPropagate) {
		text_put(b, CYBERIADA_META_EP_PROPAGATE " ");
	} else if (flag && a->propagation == cybEventPropagationBlock) {
		text_put(b, CYBERIADA_META_EP_BLOCK " ");
	}
}

static int text_is_defer(const CyberiadaAction* a)
{
	return a && a->propagation == cybEventPropagationDefer;
}

/* the end of the line after the slash */
static void text_put_behavior(TextBuffer* b, const CyberiadaAction* a, size_t depth)
{
	if (text_is_defer(a)) {
		text_put(b, " " TEXT_DEFER);
	}
	text_put_text(b, a->behavior ? a->behavior : "", depth);
}

static void text_put_action(TextBuffer* b, const CyberiadaAction* a, size_t depth)
{
	text_put_indent(b, depth);
	switch (a->type) {
	case cybActionEntry: text_put(b, "entry"); break;
	case cybActionExit:  text_put(b, "exit");  break;
	case cybActionDo:    text_put(b, "do");    break;
	default:             text_put_head(b, a, 1, depth);
	}
	text_put(b, "/");
	text_put_behavior(b, a, depth);
}

/* the transition after the indent or the line of its pseudostate */
static void text_put_transition(TextBuffer* b, const TextIndex* index, const TextItem* source,
								const TextItem* target, const CyberiadaAction* a, size_t depth)
{
	TextBlock block;
	text_put_head(b, a, 1, depth);
	text_put(b, TEXT_ARROW " ");
	text_put_reference(b, index, source, target);
	text_block(a && a->behavior ? a->behavior : "", &block);
	if (block.count || text_is_defer(a)) {
		text_put(b, " /");
		text_put_behavior(b, a, depth);
	} else {
		text_put(b, "\n");
	}
}

/* the target of the transition or NULL with the error in the buffer */
static const TextItem* text_edge_item(TextBuffer* b, const TextIndex* index, const CyberiadaEdge* e,
									  const CyberiadaNode* node)
{
	const TextItem* item = node ? text_find_item(index, node) : NULL;
	if (!item && b->res == CYBERIADA_NO_ERROR) {
		ERROR("The edge %s has no node in its state machine\n", e->id);
		b->res = CYBERIADA_FORMAT_ERROR;
	}
	return item;
}

static int text_same_transition(const CyberiadaEdge* a, const CyberiadaEdge* b)
{
	return a->source == b->source && a->target == b->target &&
		cyberiada_string_compare(a->action ? a->action->trigger : NULL,
								 b->action ? b->action->trigger : NULL) == 0 &&
		cyberiada_string_compare(a->action ? a->action->guard : NULL,
								 b->action ? b->action->guard : NULL) == 0;
}

/* the number of the transition among the equal ones, nothing for a single one */
static void text_put_transition_number(TextBuffer* b, const TextIndex* index, const CyberiadaEdge* edge)
{
	const CyberiadaEdge* e;
	size_t number = 0, count = 0;

	for (e = index->sm->edges; e; e = e->next) {
		if (text_is_transition(e) && text_same_transition(e, edge)) {
			count++;
			if (e == edge) {
				number = count;
			}
		}
	}
	if (count > 1) {
		text_put(b, " " TEXT_KIND_PREFIX);
		text_put_number(b, number);
	}
}

/* a transition as the subject of a comment */
static void text_put_transition_reference(TextBuffer* b, const TextIndex* index, const TextItem* from,
										  const CyberiadaEdge* edge, size_t depth)
{
	const TextItem* source = text_edge_item(b, index, edge, edge->source);
	const TextItem* target = text_edge_item(b, index, edge, edge->target);

	if (!source || !target) {
		return;
	}
	text_put_reference(b, index, from, source);
	text_put(b, " ");
	text_put_head(b, edge->action, 0, depth);
	text_put(b, TEXT_ARROW " ");
	text_put_reference(b, index, from, target);
	text_put_transition_number(b, index, edge);
}

static void text_put_subjects(TextBuffer* b, const TextIndex* index, const TextItem* comment, size_t depth)
{
	const CyberiadaEdge* e;
	const char* separator = " on ";

	for (e = index->sm->edges; e && b->res == CYBERIADA_NO_ERROR; e = e->next) {
		if (e->type != cybEdgeComment || e->source != comment->node) {
			continue;
		}
		text_put(b, separator);
		separator = ", ";
		if (e->target_edge) {
			text_put_transition_reference(b, index, comment, e->target_edge, depth);
		} else {
			const TextItem* target = text_edge_item(b, index, e, e->target);
			if (target) {
				text_put_reference(b, index, comment, target);
			}
		}
		if (e->comment_subject && e->comment_subject->type != cybCommentSubjectNode) {
			if (e->comment_subject->type == cybCommentSubjectNameFragment) {
				text_put(b, " " TEXT_NAME_FRAGMENT);
			}
			text_put(b, " ");
			text_put_quoted(b, e->comment_subject->fragment ? e->comment_subject->fragment : "");
		}
	}
}

/* -----------------------------------------------------------------------------
 * The elements
 * ----------------------------------------------------------------------------- */

static void text_put_link(TextBuffer* b, const TextIndex* first, const CyberiadaNode* node)
{
	const char* ref = node->link && node->link->ref ? node->link->ref : "";
	const TextIndex* index;

	text_put(b, " of ");
	for (index = first; index; index = index->next) {
		const CyberiadaNode* machine = index->items->node;
		if (cyberiada_string_compare(machine->id, ref) == 0 && text_is_set(machine->title)) {
			text_put(b, index->items->label);
			return;
		}
	}
	if (*ref == '<') {
		text_put(b, ref);
	} else {
		text_put(b, "<");
		text_put(b, ref);
		text_put(b, ">");
	}
}

/* the single transition of a pseudostate without an event is written in its line */
static const CyberiadaEdge* text_own_transition(const TextIndex* index, const CyberiadaNode* node)
{
	const CyberiadaEdge *e, *single = NULL;
	if (node->type & (cybNodeSimpleState | cybNodeCompositeState | cybNodeSubmachineState | cybNodeChoice)) {
		return NULL;
	}
	for (e = index->sm->edges; e; e = e->next) {
		if (text_is_transition(e) && e->source == node) {
			if (single || (e->action && (e->action->next || text_is_set(e->action->trigger)))) {
				return NULL;
			}
			single = e;
		}
	}
	return single;
}

static void text_put_item(TextBuffer* b, const TextIndex* first, const TextIndex* index,
						  const TextItem* item, size_t depth)
{
	const CyberiadaNode* node = item->node;
	const size_t prefix_len = strlen(TEXT_COMPONENT_PREFIX);
	const CyberiadaEdge *e, *own;
	const CyberiadaAction* a;
	const TextItem *c, *target;
	TextBlock block;

	/* the line of the element */
	text_put_indent(b, depth);
	if (node->type == cybNodeFormalComment && text_is_set(node->title) &&
		strncmp(node->title, TEXT_COMPONENT_PREFIX, prefix_len) == 0 && node->title[prefix_len]) {
		text_put(b, TEXT_COMPONENT " ");
		text_put_own_name(b, node->title + prefix_len);
	} else {
		text_put(b, item->kind->word);
		if (text_is_set(node->title)) {
			text_put(b, " ");
			text_put_own_name(b, node->title);
		}
	}
	if (text_is_set(node->formal_title)) {
		text_put(b, " as ");
		text_put_name(b, node->formal_title);
	}
	if (node->type == cybNodeSubmachineState) {
		text_put_link(b, first, node);
	}
	if (node->comment_data && text_is_set(node->comment_data->markup)) {
		text_put(b, " markup ");
		text_put_name(b, node->comment_data->markup);
	}
	text_put_subjects(b, index, item, depth);
	own = text_own_transition(index, node);
	if (own) {
		text_put(b, " ");
		if ((target = text_edge_item(b, index, own, own->target)) != NULL) {
			text_put_transition(b, index, item, target, own->action, depth);
		}
	} else {
		text_put(b, "\n");
	}

	/* the lines under it: the text, the behavior, the transitions, the elements */
	if (node->comment_data && node->comment_data->body) {
		text_block(node->comment_data->body, &block);
		text_put_block(b, &block, depth + 1);
	}
	for (a = node->actions; a; a = a->next) {
		text_put_action(b, a, depth + 1);
	}
	for (e = own ? NULL : index->sm->edges; e && b->res == CYBERIADA_NO_ERROR; e = e->next) {
		if (!text_is_transition(e) || e->source != node ||
			(target = text_edge_item(b, index, e, e->target)) == NULL) {
			continue;
		}
		a = e->action;
		do {
			text_put_indent(b, depth + 1);
			text_put_transition(b, index, item, target, a, depth + 1);
			a = a ? a->next : NULL;
		} while (a);
	}
	for (c = item->children; c && b->res == CYBERIADA_NO_ERROR; c = c->next) {
		text_put_item(b, first, index, c, depth + 1);
	}
}

static void text_put_meta(TextBuffer* b, const char* name, const char* value)
{
	text_put_indent(b, 1);
	text_put(b, name);
	text_put(b, "/");
	text_put_text(b, value, 1);
}

static void text_put_metainformation(TextBuffer* b, const CyberiadaMetainformation* meta)
{
	const CyberiadaMetaStringList* s;
	TextBuffer lines;

	text_init(&lines);
	if (text_is_set(meta->standard_version)) {
		text_put_meta(&lines, CYBERIADA_META_STANDARD_VERSION, meta->standard_version);
	}
	for (s = meta->strings; s; s = s->next) {
		if (s->name && s->value &&
			!text_in_list(text_geometry_meta, SIZE_OF_ARRAY(text_geometry_meta), s->name, strlen(s->name))) {
			text_put_meta(&lines, s->name, s->value);
		}
	}
	if (meta->transition_order_flag) {
		text_put_meta(&lines, CYBERIADA_META_TRANSITION_ORDER,
					  meta->transition_order_flag == 1 ? CYBERIADA_META_AO_ACTION : CYBERIADA_META_AO_EXIT);
	}
	if (meta->event_propagation_flag) {
		text_put_meta(&lines, CYBERIADA_META_EVENT_PROPAGATION,
					  meta->event_propagation_flag == 1 ? CYBERIADA_META_EP_BLOCK : CYBERIADA_META_EP_PROPAGATE);
	}
	if (lines.res != CYBERIADA_NO_ERROR) {
		b->res = lines.res;
	} else if (lines.size) {
		text_put(b, "meta\n");
		text_put_len(b, lines.data, lines.size);
	}
	free(lines.data);
}

int cyberiada_encode_text(CyberiadaDocument* doc, int flags, char** buffer, size_t* buffer_size)
{
	TextIndex *first = NULL, *index;
	TextBuffer b;

	if (!doc || !buffer || (flags & ~CYBERIADA_FLAG_SKIP_META)) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if (cyberiada_document_is_architecture(doc)) {
		return CYBERIADA_NOT_IMPLEMENTED;
	}
	text_init(&b);
	if (!(flags & CYBERIADA_FLAG_SKIP_META)) {
		text_put(&b, "format: " TEXT_FORMAT "\n");
		if (doc->meta_info) {
			text_put_metainformation(&b, doc->meta_info);
		}
	}
	if (b.res == CYBERIADA_NO_ERROR) {
		b.res = text_new_index(doc, &first);
	}
	for (index = first; index && b.res == CYBERIADA_NO_ERROR; index = index->next) {
		text_put_item(&b, first, index, index->items, 0);
	}
	text_free_index(first);
	return text_take(&b, buffer, buffer_size);
}

/* -----------------------------------------------------------------------------
 * The search by a reference
 * ----------------------------------------------------------------------------- */

typedef struct {
	int    absolute;
	char** steps;
	size_t size;
} TextPath;

static void text_free_path(TextPath* path)
{
	size_t i;
	for (i = 0; i < path->size; i++) {
		free(path->steps[i]);
	}
	free(path->steps);
	memset(path, 0, sizeof(TextPath));
}

static void text_skip_spaces(const char** s)
{
	while (text_is_space(**s) || **s == '\n') {
		(*s)++;
	}
}

static int text_skip(const char** s, const char* word)
{
	size_t len = strlen(word);
	if (strncmp(*s, word, len) != 0) {
		return 0;
	}
	*s += len;
	return 1;
}

/* a string in the quotes, unescaped */
static int text_read_quoted(const char** s, char** value)
{
	TextBuffer b;
	text_init(&b);
	for ((*s)++; **s && **s != '"'; (*s)++) {
		if (**s == '\\' && (*s)[1]) {
			(*s)++;
			text_put_len(&b, **s == 'n' ? "\n" : *s, 1);
		} else {
			text_put_len(&b, *s, 1);
		}
	}
	if (!text_skip(s, "\"")) {
		free(b.data);
		return CYBERIADA_BAD_PARAMETER;
	}
	return text_take(&b, value, NULL);
}

static size_t text_digits(const char* s)
{
	return strspn(s, "0123456789");
}

/* a step of a path as the label of an item: the name is written anew, so "Idle" is Idle */
static int text_read_step(const char** s, char** label)
{
	TextBuffer b;
	size_t len = 0;
	char* name = NULL;
	int res;

	text_init(&b);
	if (**s == TEXT_KIND_MARK) {
		(*s)++;
		len = strspn(*s, "abcdefghijklmnopqrstuvwxyz-");
		if (len > 0 && (*s)[len - 1] == '-') {
			len--;        /* the arrow right after the kind */
		}
		if (!len) {
			return CYBERIADA_BAD_PARAMETER;
		}
		text_put(&b, TEXT_KIND_PREFIX);
		text_put_len(&b, *s, len);
		*s += len;
		len = text_digits(*s);
		text_put_len(&b, *s, len);
		*s += len;
		return text_take(&b, label, NULL);
	}
	if (**s == '"') {
		if ((res = text_read_quoted(s, &name)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		text_put_name(&b, name);
		free(name);
	} else {
		/* any character outside ASCII is taken for a letter here */
		while (text_is_ascii_word((*s)[len]) || ((unsigned char)(*s)[len] & 0x80)) {
			len++;
		}
		if (!len) {
			return CYBERIADA_BAD_PARAMETER;
		}
		name = (char*)malloc(len + 1);
		if (!name) {
			return CYBERIADA_MEMORY_ERROR;
		}
		memcpy(name, *s, len);
		name[len] = 0;
		*s += len;
		text_put_name(&b, name);
		free(name);
	}
	if (**s == TEXT_KIND_MARK && (len = text_digits(*s + 1)) > 0) {
		text_put_len(&b, *s, len + 1);
		*s += len + 1;
	}
	return text_take(&b, label, NULL);
}

static int text_read_path(const char** s, TextPath* path)
{
	int res;
	memset(path, 0, sizeof(TextPath));
	text_skip_spaces(s);
	path->absolute = text_skip(s, TEXT_PATH_SEPARATOR);
	do {
		char** steps = (char**)realloc(path->steps, (path->size + 1) * sizeof(char*));
		if (!steps) {
			return CYBERIADA_MEMORY_ERROR;
		}
		path->steps = steps;
		if ((res = text_read_step(s, path->steps + path->size)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		path->size++;
	} while (text_skip(s, TEXT_PATH_SEPARATOR));
	return CYBERIADA_NO_ERROR;
}

/* the document reads a full path first, then a reference of its elements - at the level of
   the scope or at the top of every machine - and a machine at last */
static int text_find_path(const TextIndex* first, const TextIndex* own, const TextItem* scope,
						  const TextPath* path, const TextIndex** index, const TextItem** item)
{
	const char* const* steps = (const char* const*)path->steps;
	const TextIndex* i;
	TextMatch match = {NULL, 0};

	if (path->size > 1 && !path->absolute) {
		for (i = first; i && !match.item; i = i->next) {
			if ((!own || i == own) && strcmp(i->items->label, steps[0]) == 0) {
				text_walk(i->items, steps + 1, path->size - 1, &match);
				*index = i;
			}
		}
	}
	if (!match.item) {
		for (i = first; i; i = i->next) {
			TextMatch m = {NULL, 0};
			if (own && i != own) {
				continue;
			}
			text_resolve(i, scope ? scope : i->items, path->absolute, steps, path->size, &m);
			if (m.item) {
				match.several = match.several || match.item || m.several;
				match.item = m.item;
				*index = i;
			}
		}
	}
	for (i = first; i && !match.item && !own && path->size == 1 && !path->absolute; i = i->next) {
		if (strcmp(i->items->label, steps[0]) == 0) {
			match.item = i->items;
			*index = i;
		}
	}
	*item = match.item;
	return !match.item ? CYBERIADA_NOT_FOUND :
		match.several ? CYBERIADA_AMBIGUOUS_ERROR : CYBERIADA_NO_ERROR;
}

/* the event, the guard, the arrow and the number of a transition reference */
typedef struct {
	char*    event;
	char*    guard;
	TextPath target;
	size_t   number;
} TextTransition;

static void text_free_transition(TextTransition* t)
{
	free(t->event);
	free(t->guard);
	text_free_path(&(t->target));
}

static void text_trim_flag(char* event)
{
	size_t len;
	cyberiada_string_trim(event);
	len = strlen(event);
	if (text_ends_with_word(event, len, CYBERIADA_META_EP_PROPAGATE)) {
		event[len - strlen(CYBERIADA_META_EP_PROPAGATE)] = 0;
	} else if (text_ends_with_word(event, len, CYBERIADA_META_EP_BLOCK)) {
		event[len - strlen(CYBERIADA_META_EP_BLOCK)] = 0;
	}
	cyberiada_string_trim(event);
}

static int text_read_transition(const char* s, TextTransition* t)
{
	TextBuffer b;
	int res, in_parameters = 0, escaped = 0;

	memset(t, 0, sizeof(TextTransition));
	if (*s == '"') {
		if ((res = text_read_quoted(&s, &(t->event))) != CYBERIADA_NO_ERROR) {
			return res;
		}
	} else {
		text_init(&b);
		while (*s && (in_parameters || (*s != '[' && strncmp(s, TEXT_ARROW, strlen(TEXT_ARROW)) != 0))) {
			in_parameters = *s == '(' || (in_parameters && *s != ')');
			text_put_len(&b, s++, 1);
		}
		if ((res = text_take(&b, &(t->event), NULL)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		text_trim_flag(t->event);
	}
	text_skip_spaces(&s);
	text_init(&b);
	if (*s == '[') {
		for (s++; *s && (*s != ']' || escaped); s++) {
			escaped = *s == '\\' && !escaped;
			text_put_len(&b, s, 1);
		}
		if (*s != ']') {
			free(b.data);
			return CYBERIADA_BAD_PARAMETER;
		}
		s++;
	}
	if ((res = text_take(&b, &(t->guard), NULL)) != CYBERIADA_NO_ERROR) {
		return res;
	}
	text_skip_spaces(&s);
	if (text_skip(&s, CYBERIADA_META_EP_PROPAGATE) || text_skip(&s, CYBERIADA_META_EP_BLOCK)) {
		text_skip_spaces(&s);
	}
	if (!text_skip(&s, TEXT_ARROW)) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if ((res = text_read_path(&s, &(t->target))) != CYBERIADA_NO_ERROR) {
		return res;
	}
	text_skip_spaces(&s);
	if (*s == TEXT_KIND_MARK && text_digits(s + 1) > 0) {
		t->number = strtoul(s + 1, NULL, 10);
		s += 1 + text_digits(s + 1);
		if (!t->number) {
			return CYBERIADA_BAD_PARAMETER;
		}
	}
	text_skip_spaces(&s);
	return *s ? CYBERIADA_BAD_PARAMETER : CYBERIADA_NO_ERROR;
}

/* the guards are compared with their brackets escaped, as they are written */
static int text_same_guard(const char* guard, const char* written, int* same)
{
	TextBuffer b;
	text_init(&b);
	text_put_guard(&b, guard ? guard : "", 0);
	text_put_len(&b, "", 0);
	if (b.res == CYBERIADA_NO_ERROR) {
		*same = strcmp(b.data, written) == 0;
	}
	free(b.data);
	return b.res;
}

static int text_find_transition(const TextIndex* first, const TextIndex* index, const TextItem* source,
								const TextTransition* t, CyberiadaEdge** edge)
{
	const TextIndex* target_index = NULL;
	const TextItem* target = NULL;
	CyberiadaEdge *e, *found = NULL, *any = NULL;
	size_t count = 0, any_count = 0;
	int res = text_find_path(first, index, text_level(source), &(t->target), &target_index, &target);

	if (res != CYBERIADA_NO_ERROR) {
		return res;
	}
	for (e = index->sm->edges; e; e = e->next) {
		int same = 0;
		if (!text_is_transition(e) || e->source != source->node || e->target != target->node) {
			continue;
		}
		any = e;
		any_count++;
		if (cyberiada_string_compare(e->action ? e->action->trigger : NULL, t->event) != 0) {
			continue;
		}
		if ((res = text_same_guard(e->action ? e->action->guard : NULL, t->guard, &same)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (same && (++count == t->number || !t->number)) {
			found = e;
		}
	}
	if (!count && !*(t->event) && !*(t->guard) && !t->number) {
		found = any;
		count = any_count;
	}
	if (!found) {
		return CYBERIADA_NOT_FOUND;
	}
	if (count > 1 && !t->number) {
		return CYBERIADA_AMBIGUOUS_ERROR;
	}
	*edge = found;
	return CYBERIADA_NO_ERROR;
}

int cyberiada_find_text_reference(CyberiadaDocument* doc, const char* reference,
								  CyberiadaNode** node, CyberiadaEdge** edge)
{
	TextIndex* first = NULL;
	const TextIndex* index = NULL;
	const TextItem* item = NULL;
	TextTransition transition;
	TextPath path;
	int res;

	if (!doc || !reference || !node || !edge) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*node = NULL;
	*edge = NULL;
	if (cyberiada_document_is_architecture(doc)) {
		return CYBERIADA_NOT_IMPLEMENTED;
	}
	memset(&transition, 0, sizeof(transition));
	res = text_read_path(&reference, &path);
	if (res == CYBERIADA_NO_ERROR) {
		text_skip_spaces(&reference);
		if (*reference) {
			res = text_read_transition(reference, &transition);
		}
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = text_new_index(doc, &first);
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = text_find_path(first, NULL, NULL, &path, &index, &item);
	}
	if (res == CYBERIADA_NO_ERROR) {
		if (transition.target.size) {
			res = text_find_transition(first, index, item, &transition, edge);
		} else {
			*node = (CyberiadaNode*)item->node;
		}
	}
	text_free_index(first);
	text_free_path(&path);
	text_free_transition(&transition);
	return res;
}

/* the full path to the item: without the only machine and the regions while it is enough */
static void text_put_full_path(TextBuffer* b, const TextIndex* first, const TextItem* item)
{
	const TextIndex* index;
	const TextItem *p, *found;
	TextPath path;
	size_t depth = 1, used;
	int full, enough = 0;

	memset(&path, 0, sizeof(path));
	for (p = item; p->parent; p = p->parent) {
		depth++;
	}
	path.steps = (char**)calloc(depth, sizeof(*path.steps));
	if (!path.steps) {
		b->res = CYBERIADA_MEMORY_ERROR;
		return;
	}
	/* 0: the shortest; 1: with the machine; 2: with the regions too */
	for (full = first->next ? 1 : 0; full <= 2 && !enough; full++) {
		used = 0;
		for (p = item; p; p = p->parent) {
			if (p == item || (p->parent ? full == 2 || p->node->type != cybNodeRegion : full > 0)) {
				path.steps[depth - ++used] = p->label;
			}
		}
		memmove(path.steps, path.steps + depth - used, used * sizeof(*path.steps));
		path.size = used;
		enough = text_find_path(first, NULL, NULL, &path, &index, &found) == CYBERIADA_NO_ERROR &&
			found == item;
		if (enough) {
			text_put_path(b, 0, (const char* const*)path.steps, path.size);
		}
	}
	/* the labels belong to the items */
	free(path.steps);
	if (!enough) {
		ERROR("The node %s has no text reference\n", item->node->id);
		b->res = CYBERIADA_FORMAT_ERROR;
	}
}

int cyberiada_get_text_reference(CyberiadaDocument* doc, const char* id, char** reference)
{
	TextIndex *first = NULL, *index;
	const CyberiadaEdge* e;
	TextBuffer b;
	size_t i;
	int found = 0;

	if (!doc || !id || !reference) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*reference = NULL;
	if (cyberiada_document_is_architecture(doc)) {
		return CYBERIADA_NOT_IMPLEMENTED;
	}
	text_init(&b);
	b.res = text_new_index(doc, &first);
	for (index = first; index && !found && b.res == CYBERIADA_NO_ERROR; index = index->next) {
		for (i = 0; i < index->count && !found; i++) {
			if (cyberiada_string_compare(index->items[i].node->id, id) == 0) {
				text_put_full_path(&b, first, index->items + i);
				found = 1;
			}
		}
		for (e = index->sm->edges; e && !found; e = e->next) {
			if (text_is_transition(e) && cyberiada_string_compare(e->id, id) == 0) {
				const TextItem* source = text_edge_item(&b, index, e, e->source);
				const TextItem* target = text_edge_item(&b, index, e, e->target);
				if (source && target) {
					text_put_full_path(&b, first, source);
					text_put(&b, " ");
					text_put_head(&b, e->action, 0, 0);
					text_put(&b, TEXT_ARROW " ");
					text_put_reference(&b, index, source, target);
					text_put_transition_number(&b, index, e);
				}
				found = 1;
			}
		}
	}
	if (b.res == CYBERIADA_NO_ERROR && !found) {
		b.res = CYBERIADA_NOT_FOUND;
	}
	text_free_index(first);
	return text_take(&b, reference, NULL);
}
