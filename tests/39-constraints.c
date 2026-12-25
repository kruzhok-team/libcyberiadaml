/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library tests
 *
 * The PNST 984 constraints: the check of a valid document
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
#include <string.h>
#include <cyberiadaml.h>
#include "testutils.h"

#define PATH_MAX_LEN 256

typedef struct {
	const char* name;       /* C-<clause>-<slug> of cyberiadaml-compat-tests */
	const char* clause;
	const char* element_id;
} Expected;

static const Expected broken[] = {
	{"C-7.3.5-final-outgoing",           "7.3.5",   "f-n0"},
	{"C-7.6.5-initial-event",            "7.6.5",   "init-n0#1"},
	{"C-7.6.5-initial-guard",            "7.6.5",   "init-n0#1"},
	{"C-7.6.5-choice-event",             "7.6.5",   "c-n1"},
	{"C-7.10.6-two-histories",           "7.10.6",  "h2"},
	{"C-7.10.5-history-two-transitions", "7.10.5",  "h1"},
	{"C-7.6.6.4-two-completions",        "7.6.6.4", "n0-n1#3"}
};

static const char* clean[] = {
	"diagrams/minimal.graphml", "diagrams/completeness.graphml", "diagrams/two-regions.graphml",
	"diagrams/event-propagation.graphml", "diagrams/two-machines.graphml"
};

static CyberiadaDocument* read_diagram(const char* path, int flags)
{
	CyberiadaDocument* doc = cyberiada_new_sm_document();
	if (doc && cyberiada_read_sm_document(doc, path, cybxmlCyberiada10, flags) != CYBERIADA_NO_ERROR) {
		cyberiada_destroy_sm_document(doc);
		return NULL;
	}
	return doc;
}

static int single_finding(const CyberiadaDocument* doc, const char* clause, const char* element_id)
{
	CyberiadaSMFinding* f = NULL;
	int found;
	if (cyberiada_check_sm_document(doc, &f) != CYBERIADA_CONSTRAINT_ERROR) {
		return 0;
	}
	found = f && !f->next && f->message && strcmp(f->clause, clause) == 0 &&
		strcmp(f->element_id, element_id) == 0;
	cyberiada_destroy_sm_findings(f);
	return found;
}

static int no_findings(const CyberiadaDocument* doc)
{
	CyberiadaSMFinding* f = NULL;
	return cyberiada_check_sm_document(doc, &f) == CYBERIADA_NO_ERROR && !f;
}

int main(void)
{
	CyberiadaDocument* doc;
	CyberiadaSMFinding* f;
	CyberiadaEdge* e;
	char path[PATH_MAX_LEN];
	size_t i;

	/* the documents are valid for the strict mode, the check lists the single fault */
	for (i = 0; i < sizeof(broken) / sizeof(Expected); i++) {
		snprintf(path, sizeof(path), "diagrams/constraints/%s.graphml", broken[i].name);
		doc = read_diagram(path, CYBERIADA_FLAG_STRICT);
		TEST_ASSERT(doc);
		TEST_ASSERT(single_finding(doc, broken[i].clause, broken[i].element_id));
		TEST_ASSERT(cyberiada_destroy_sm_document(doc) == CYBERIADA_NO_ERROR);
	}

	/* the reader itself refuses the second transition from an initial pseudostate */
	TEST_ASSERT(!read_diagram("diagrams/constraints/C-7.10.5-initial-two-transitions.graphml", CYBERIADA_FLAG_NO));
	/* a document built by a program: the final transition moved to the initial */
	doc = read_diagram("diagrams/constraints/C-7.3.5-final-outgoing.graphml", CYBERIADA_FLAG_NO);
	TEST_ASSERT(doc);
	for (e = doc->state_machines->edges; e && strcmp(e->id, "f-n0") != 0; e = e->next);
	TEST_ASSERT(e);
	cyberiada_destroy_action(e->action);
	e->action = NULL;
	e->source = doc->state_machines->edges->source;
	TEST_ASSERT(e->source->type == cybNodeInitial);
	TEST_ASSERT(single_finding(doc, "7.10.5", e->source->id));
	TEST_ASSERT(cyberiada_destroy_sm_document(doc) == CYBERIADA_NO_ERROR);

	/* the equal names a lenient reader takes */
	doc = read_diagram("diagrams/same-names.graphml", CYBERIADA_FLAG_NO);
	TEST_ASSERT(doc);
	TEST_ASSERT(single_finding(doc, "7.9.5", "n1"));
	TEST_ASSERT(cyberiada_destroy_sm_document(doc) == CYBERIADA_NO_ERROR);

	for (i = 0; i < sizeof(clean) / sizeof(const char*); i++) {
		doc = read_diagram(clean[i], CYBERIADA_FLAG_NO);
		TEST_ASSERT(doc);
		TEST_ASSERT(no_findings(doc));
		TEST_ASSERT(cyberiada_destroy_sm_document(doc) == CYBERIADA_NO_ERROR);
	}

	/* an architecture has no transitions to check */
	doc = read_diagram("diagrams/arch/F-ARCH-MIN.graphml", CYBERIADA_FLAG_ARCHITECTURE);
	TEST_ASSERT(doc);
	TEST_ASSERT(no_findings(doc));
	TEST_ASSERT(cyberiada_check_sm_document(doc, NULL) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_check_sm_document(NULL, &f) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_destroy_sm_document(doc) == CYBERIADA_NO_ERROR);

	return 0;
}
