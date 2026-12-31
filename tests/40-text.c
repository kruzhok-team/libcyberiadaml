/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library tests
 *
 * The text notation CyberiadaML-Text: the references and the errors of the writer
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cyberiadaml.h>
#include "testutils.h"

typedef struct {
	const char* reference;
	int         result;
	const char* id;           /* of the node or the edge found */
	int         edge;
} Reference;

static const Reference references[] = {
	/* the full path, the reference of the top level, the machine */
	{"\"Text notation\"::Idle",                      CYBERIADA_NO_ERROR,        "idle", 0},
	{"\"Text notation\"::\"Moving fast\"::Idle",     CYBERIADA_NO_ERROR,        "wIdle", 0},
	{"Worker::Idle",                                 CYBERIADA_NO_ERROR,        "m2s", 0},
	{"Worker",                                       CYBERIADA_NO_ERROR,        "M2", 0},
	{"\"Moving fast\"::motion::Idle",                CYBERIADA_NO_ERROR,        "wIdle", 0},
	{"::\"Moving fast\"::Вверх",                     CYBERIADA_NO_ERROR,        "wUp", 0},
	{"Вверх",                                        CYBERIADA_NO_ERROR,        "wUp", 0},
	{"\"Вверх\"",                                    CYBERIADA_NO_ERROR,        "wUp", 0},
	{"\"Say \\\"hi\\\"\\\\now\"",                    CYBERIADA_NO_ERROR,        "q", 0},
	{"state",                                        CYBERIADA_NO_ERROR,        "kw", 0},
	{"\"CGML_COMPONENT timer1\"",                    CYBERIADA_NO_ERROR,        "comp", 0},
	/* the elements without a name, the regions */
	{"#choice",                                      CYBERIADA_NO_ERROR,        "c", 0},
	{"motion::#final2",                              CYBERIADA_NO_ERROR,        "f2", 0},
	{"#region",                                      CYBERIADA_NO_ERROR,        "work:2", 0},
	{"\"Moving fast\"::#region::#initial",           CYBERIADA_NO_ERROR,        "wi2", 0},
	{"#deep-history",                                CYBERIADA_NO_ERROR,        "h", 0},
	/* both machines have an Idle, both regions an #initial */
	{"Idle",                                         CYBERIADA_AMBIGUOUS_ERROR, NULL, 0},
	{"\"Moving fast\"::#initial",                    CYBERIADA_AMBIGUOUS_ERROR, NULL, 0},
	/* the transitions */
	{"#choice [else] -> \"Say \\\"hi\\\"\\\\now\"",  CYBERIADA_NO_ERROR,        "c-q#1", 1},
	{"#choice [power \\[W\\] > 5] -> Stop",          CYBERIADA_NO_ERROR,        "c-t#1", 1},
	{"#choice -> Stop",                              CYBERIADA_NO_ERROR,        "c-t#1", 1},
	{"#deep-history->Idle",                          CYBERIADA_NO_ERROR,        "h-wIdle#1", 1},
	{"motion::Idle BACK -> Idle",                    CYBERIADA_NOT_FOUND,       NULL, 0},
	{"motion::Idle BACK -> ::Idle",                  CYBERIADA_NO_ERROR,        "wIdle-idle#1", 1},
	{"\"Text notation\"::Idle \"state CHANGED\" -> motion::Idle",
	                                                 CYBERIADA_NO_ERROR,        "idle-wIdle#1", 1},
	{"\"Text notation\"::Idle GO.fast(speed) -> \"Moving fast\" #2",
	                                                 CYBERIADA_NO_ERROR,        "idle-work#2", 1},
	{"\"Text notation\"::Idle GO.fast(speed) block -> \"Moving fast\" #1",
	                                                 CYBERIADA_NO_ERROR,        "idle-work#1", 1},
	{"\"Text notation\"::Idle GO.fast(speed) -> \"Moving fast\"",
	                                                 CYBERIADA_AMBIGUOUS_ERROR, NULL, 0},
	{"\"Text notation\"::Idle -> \"Moving fast\"",   CYBERIADA_AMBIGUOUS_ERROR, NULL, 0},
	{"\"Text notation\"::Idle GO.fast(speed) -> \"Moving fast\" #3",
	                                                 CYBERIADA_NOT_FOUND,       NULL, 0},
	{"\"Text notation\"::Idle STOP -> \"Moving fast\"", CYBERIADA_NOT_FOUND,    NULL, 0},
	/* nothing and a bad syntax */
	{"Running",                                      CYBERIADA_NOT_FOUND,       NULL, 0},
	{"#final9",                                      CYBERIADA_NOT_FOUND,       NULL, 0},
	{"",                                             CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"::",                                           CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Idle::",                                       CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"\"Idle",                                       CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"\"Idle\\",                                     CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"#",                                            CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Вверх GO",                                     CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Вверх [x -> Stop",                             CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Вверх GO ->",                                  CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Вверх GO -> Stop #0",                          CYBERIADA_BAD_PARAMETER,   NULL, 0},
	{"Вверх GO -> Stop / act()",                     CYBERIADA_BAD_PARAMETER,   NULL, 0}
};

static int check_reference(CyberiadaDocument* doc, const Reference* r)
{
	CyberiadaNode* node = NULL;
	CyberiadaEdge* edge = NULL;
	const char* id;
	int res = cyberiada_find_text_reference(doc, r->reference, &node, &edge);
	id = node ? node->id : (edge ? edge->id : NULL);
	if (res != r->result || (node && edge) || (id && (edge != NULL) != r->edge) ||
		(r->id ? !id || strcmp(id, r->id) != 0 : id != NULL)) {
		fprintf(stderr, "the reference '%s': %d, %s\n", r->reference, res, id ? id : "nothing");
		return 0;
	}
	return 1;
}

/* the reference given for the id leads back to it */
static int check_id(CyberiadaDocument* doc, const char* id, const char* expected)
{
	CyberiadaNode* node = NULL;
	CyberiadaEdge* edge = NULL;
	char* reference = NULL;
	int ok = cyberiada_get_text_reference(doc, id, &reference) == CYBERIADA_NO_ERROR &&
		(!expected || strcmp(reference, expected) == 0) &&
		cyberiada_find_text_reference(doc, reference, &node, &edge) == CYBERIADA_NO_ERROR &&
		strcmp(node ? node->id : edge->id, id) == 0;
	if (!ok) {
		fprintf(stderr, "the reference of %s: '%s'\n", id, reference ? reference : "nothing");
	}
	free(reference);
	return ok;
}

/* the text of the document or NULL */
static char* encode(CyberiadaDocument* doc, int flags, int* res)
{
	char* text = NULL;
	size_t size = 0;
	*res = cyberiada_encode_text(doc, flags, &text, &size);
	if (*res == CYBERIADA_NO_ERROR && strlen(text) != size) {
		free(text);
		return NULL;
	}
	return text;
}

/* a document built by a program: no metainformation, no ids needed in the text */
static CyberiadaDocument* build_document(void)
{
	CyberiadaDocument* doc = cyberiada_new_sm_document();
	CyberiadaSM* sm = cyberiada_new_sm();
	CyberiadaNode* root = cyberiada_new_node("G");
	CyberiadaNode* state = cyberiada_new_node("n0");
	root->type = cybNodeSM;
	state->type = cybNodeSimpleState;
	state->parent = root;
	root->children = state;
	sm->nodes = root;
	sm->edges = cyberiada_new_edge("e0", "n0", "n0", 0);
	sm->edges->source = state;
	sm->edges->target = state;
	sm->edges->action = cyberiada_new_action(cybActionTransition, "A", "", "x()");
	sm->edges->action->next = cyberiada_new_action(cybActionTransition, "B", "", "");
	doc->state_machines = sm;
	return doc;
}

int main(void)
{
	CyberiadaDocument* doc = cyberiada_new_sm_document();
	CyberiadaNode* node;
	CyberiadaEdge* edge;
	char* text;
	size_t i;
	int res;

	TEST_ASSERT(doc != NULL);
	TEST_ASSERT(cyberiada_read_sm_document(doc, "diagrams/text-notation.graphml", cybxmlCyberiada10,
										   CYBERIADA_FLAG_STRICT) == CYBERIADA_NO_ERROR);
	for (i = 0; i < sizeof(references) / sizeof(*references); i++) {
		TEST_ASSERT(check_reference(doc, references + i));
		TEST_ASSERT(!references[i].id || check_id(doc, references[i].id, NULL));
	}
	for (edge = doc->state_machines->edges; edge; edge = edge->next) {
		TEST_ASSERT(edge->type == cybEdgeComment || check_id(doc, edge->id, NULL));
	}
	TEST_ASSERT(cyberiada_get_text_reference(doc, "absent", &text) == CYBERIADA_NOT_FOUND && !text);

	/* without the metainformation the text starts with the state machine */
	text = encode(doc, CYBERIADA_FLAG_SKIP_META, &res);
	TEST_ASSERT(text && strncmp(text, "sm \"Text notation\"\n", strlen("sm \"Text notation\"\n")) == 0);
	free(text);

	/* the parameters */
	TEST_ASSERT(cyberiada_encode_text(NULL, CYBERIADA_FLAG_NO, &text, NULL) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_encode_text(doc, CYBERIADA_FLAG_NO, NULL, NULL) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_encode_text(doc, CYBERIADA_FLAG_STRICT, &text, NULL) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_find_text_reference(doc, NULL, &node, &edge) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_find_text_reference(doc, "Idle", NULL, &edge) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_get_text_reference(doc, NULL, &text) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_get_text_reference(doc, "absent", NULL) == CYBERIADA_BAD_PARAMETER);
	cyberiada_destroy_sm_document(doc);

	/* an empty document, then a built one: a transition line per action */
	doc = cyberiada_new_sm_document();
	text = encode(doc, CYBERIADA_FLAG_SKIP_META, &res);
	TEST_ASSERT(text && !*text);
	free(text);
	cyberiada_destroy_sm_document(doc);
	doc = build_document();
	text = encode(doc, CYBERIADA_FLAG_NO, &res);
	TEST_ASSERT(text && strcmp(text, "format: CyberiadaML-Text-0.1\n"
							   "sm\n  state\n    A -> #state / x()\n    B -> #state\n") == 0);
	free(text);
	TEST_ASSERT(check_id(doc, "n0", "#state"));

	/* an edge without a node of its machine */
	doc->state_machines->edges->target = NULL;
	text = encode(doc, CYBERIADA_FLAG_NO, &res);
	TEST_ASSERT(!text && res == CYBERIADA_FORMAT_ERROR);
	cyberiada_destroy_sm_document(doc);

	/* an architecture has no text notation yet */
	doc = cyberiada_new_arch_document(NULL);
	text = encode(doc, CYBERIADA_FLAG_NO, &res);
	TEST_ASSERT(!text && res == CYBERIADA_NOT_IMPLEMENTED);
	TEST_ASSERT(cyberiada_find_text_reference(doc, "Idle", &node, &edge) == CYBERIADA_NOT_IMPLEMENTED);
	TEST_ASSERT(cyberiada_get_text_reference(doc, "n0", &text) == CYBERIADA_NOT_IMPLEMENTED);
	cyberiada_destroy_sm_document(doc);

	cyberiada_cleanup_library();
	return 0;
}
