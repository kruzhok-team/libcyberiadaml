/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The semantic constraints of the PRIMS standard (PNST 984) on a state machine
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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cyberiadaml.h"
#include "cyb_string.h"
#include "cyb_error.h"

#define CONSTRAINT_MESSAGE_MAX  1024

/* the clauses of PNST 984 */
#define CLAUSE_FINAL            "7.3.5"     /* a final state has no outgoing transitions */
#define CLAUSE_TRANSITION       "7.6.5"     /* the transitions of the pseudostates */
#define CLAUSE_COMPLETION       "7.6.6.4"   /* the completion transitions exclude each other */
#define CLAUSE_NAMESPACE        "7.9.5"     /* the names of a name space are different */
#define CLAUSE_OUTGOING         "7.10.5"    /* one transition from an initial or a history */
#define CLAUSE_PSEUDOSTATE      "7.10.6"    /* one initial in a region, one history in a state */

#define STATE_TYPES       (cybNodeSimpleState | cybNodeCompositeState | cybNodeSubmachineState)
#define HISTORY_TYPES     (cybNodeShallowHistory | cybNodeDeepHistory)
#define PSEUDOSTATE_TYPES (cybNodeInitial | cybNodeChoice | cybNodeTerminate | cybNodeEntryPoint | \
						   cybNodeExitPoint | HISTORY_TYPES | cybNodeFork | cybNodeJoin)

typedef struct {
	CyberiadaSMFinding*  first;
	CyberiadaSMFinding** last;
} ConstraintCheck;

static int constraint_report(ConstraintCheck* c, const char* clause, const char* element_id,
							 const char* format, ...)
{
	char message[CONSTRAINT_MESSAGE_MAX];
	CyberiadaSMFinding* f;
	va_list args;

	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	f = (CyberiadaSMFinding*)calloc(1, sizeof(CyberiadaSMFinding));
	if (!f) {
		return CYBERIADA_MEMORY_ERROR;
	}
	*(c->last) = f;
	c->last = &(f->next);
	if (cyberiada_copy_string(&(f->clause), NULL, clause) != CYBERIADA_NO_ERROR ||
		cyberiada_copy_string(&(f->element_id), NULL, element_id) != CYBERIADA_NO_ERROR ||
		cyberiada_copy_string(&(f->message), NULL, message) != CYBERIADA_NO_ERROR) {
		return CYBERIADA_MEMORY_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

static int is_empty(const char* s)
{
	return !s || !*s;
}

static int is_transition_from(const CyberiadaEdge* e, const CyberiadaNode* n)
{
	return e->type == cybEdgeLocalTransition || e->type == cybEdgeExternalTransition ? e->source == n : 0;
}

static int is_completion(const CyberiadaEdge* e)
{
	return !e->action || is_empty(e->action->trigger);
}

static const char* edge_guard(const CyberiadaEdge* e)
{
	return e->action && e->action->guard ? e->action->guard : "";
}

/* the guards are not evaluated: only an absent or a repeated guard is certainly not exclusive */
static int check_completions(ConstraintCheck* c, const CyberiadaNode* n, const CyberiadaEdge* edges)
{
	const CyberiadaEdge *e, *prev;
	int res;

	for (e = edges; e; e = e->next) {
		if (!is_transition_from(e, n) || !is_completion(e)) {
			continue;
		}
		for (prev = edges; prev != e; prev = prev->next) {
			if (!is_transition_from(prev, n) || !is_completion(prev)) {
				continue;
			}
			if (is_empty(edge_guard(e)) || is_empty(edge_guard(prev)) ||
				strcmp(edge_guard(e), edge_guard(prev)) == 0) {
				if ((res = constraint_report(c, CLAUSE_COMPLETION, e->id,
											 "the completion transitions %s and %s of the state %s have no exclusive guards",
											 prev->id, e->id, n->id)) != CYBERIADA_NO_ERROR) {
					return res;
				}
				break;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int check_outgoing(ConstraintCheck* c, const CyberiadaNode* n, const CyberiadaEdge* edges)
{
	const CyberiadaEdge* e;
	size_t count = 0;
	int res = CYBERIADA_NO_ERROR;

	for (e = edges; e && res == CYBERIADA_NO_ERROR; e = e->next) {
		if (!is_transition_from(e, n)) {
			continue;
		}
		count++;
		if (n->type == cybNodeFinal) {
			res = constraint_report(c, CLAUSE_FINAL, e->id, "the transition %s leaves the final state %s",
									e->id, n->id);
		} else if ((n->type & PSEUDOSTATE_TYPES) && !is_completion(e)) {
			res = constraint_report(c, CLAUSE_TRANSITION, e->id, "the transition %s from the pseudostate %s has the event %s",
									e->id, n->id, e->action->trigger);
		}
		if (res == CYBERIADA_NO_ERROR && n->type == cybNodeInitial && !is_empty(edge_guard(e))) {
			res = constraint_report(c, CLAUSE_TRANSITION, e->id, "the transition %s from the initial pseudostate %s has a guard",
									e->id, n->id);
		}
		if (res == CYBERIADA_NO_ERROR && count == 2 && (n->type & (cybNodeInitial | HISTORY_TYPES))) {
			res = constraint_report(c, CLAUSE_OUTGOING, n->id, "the pseudostate %s has more than one outgoing transition", n->id);
		}
	}
	return res;
}

/* the pseudostate is single: among the siblings, a history in all the regions of the state */
static int check_single(ConstraintCheck* c, const CyberiadaNode* n)
{
	const CyberiadaNode *s, *r;
	const CyberiadaNode* parent = n->parent;

	if (!parent) {
		return CYBERIADA_NO_ERROR;
	}
	if (n->type == cybNodeInitial) {
		for (s = parent->children; s && s != n; s = s->next) {
			if (s->type == n->type) {
				return constraint_report(c, CLAUSE_PSEUDOSTATE, n->id, "the second initial pseudostate %s in %s",
										 n->id, parent->id);
			}
		}
	} else if ((n->type & HISTORY_TYPES) && parent->type == cybNodeRegion && parent->parent) {
		for (r = parent->parent->children; r; r = r->next) {
			for (s = r->children; s; s = s->next) {
				if (s == n) {
					return CYBERIADA_NO_ERROR;
				}
				if (s->type == n->type) {
					return constraint_report(c, CLAUSE_PSEUDOSTATE, n->id, "the second history %s of one type in the state %s",
											 n->id, parent->parent->id);
				}
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int check_name(ConstraintCheck* c, const CyberiadaNode* siblings, const CyberiadaNode* n)
{
	const CyberiadaNode* s;

	if (!(n->type & STATE_TYPES) || is_empty(n->title)) {
		return CYBERIADA_NO_ERROR;
	}
	for (s = siblings; s != n; s = s->next) {
		if ((s->type & STATE_TYPES) && s->title && strcmp(s->title, n->title) == 0) {
			return constraint_report(c, CLAUSE_NAMESPACE, n->id, "the sibling states %s and %s have the same name '%s'",
									 s->id, n->id, n->title);
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int check_nodes(ConstraintCheck* c, const CyberiadaNode* nodes, const CyberiadaEdge* edges)
{
	const CyberiadaNode* n;
	int res;

	for (n = nodes; n; n = n->next) {
		if ((res = check_name(c, nodes, n)) != CYBERIADA_NO_ERROR ||
			(res = check_single(c, n)) != CYBERIADA_NO_ERROR ||
			(res = check_outgoing(c, n, edges)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if ((n->type & STATE_TYPES) && (res = check_completions(c, n, edges)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if ((res = check_nodes(c, n->children, edges)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

int cyberiada_check_sm_document(const CyberiadaDocument* doc, CyberiadaSMFinding** findings)
{
	ConstraintCheck c;
	const CyberiadaSM* sm;
	int res = CYBERIADA_NO_ERROR;

	if (!doc || !findings) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*findings = NULL;
	if (cyberiada_document_is_architecture(doc)) {
		return CYBERIADA_NO_ERROR;
	}
	c.first = NULL;
	c.last = &(c.first);
	for (sm = doc->state_machines; sm && res == CYBERIADA_NO_ERROR; sm = sm->next) {
		if (sm->nodes) {
			res = check_nodes(&c, sm->nodes->children, sm->edges);
		}
	}
	if (res != CYBERIADA_NO_ERROR) {
		cyberiada_destroy_sm_findings(c.first);
		return res;
	}
	*findings = c.first;
	return c.first ? CYBERIADA_CONSTRAINT_ERROR : CYBERIADA_NO_ERROR;
}

int cyberiada_destroy_sm_findings(CyberiadaSMFinding* findings)
{
	CyberiadaSMFinding* next;
	while (findings) {
		next = findings->next;
		free(findings->clause);
		free(findings->element_id);
		free(findings->message);
		free(findings);
		findings = next;
	}
	return CYBERIADA_NO_ERROR;
}
