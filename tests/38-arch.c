/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library tests
 *
 * The EXT-ARCH rules: the architecture documents of compat-tests 09d3a8b, the opt-in
 * reading, the strict mode refusing a violation, the listing of the violations, the
 * writer, the record helpers and the diff of the records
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
#include <cyberiadaml_diff.h>
#include <cyberiadaml_iso.h>
#include "testutils.h"

#define ROUNDTRIP "38-arch-roundtrip.graphml"
#define DRAFT     "38-arch-draft.graphml"
#define BUILT     "38-arch-built.graphml"
#define ARCH      (CYBERIADA_FLAG_ARCHITECTURE)
#define STRICT    (CYBERIADA_FLAG_ARCHITECTURE | CYBERIADA_FLAG_STRICT)

static const char* positives[] = {
	"F-ARCH-MIN", "F-ARCH-LEVELS", "F-ARCH-LINKS", "F-ARCH-VOLTMETER", "F-ARCH-HSMBOX",
	"F-ARCH-SYSTEMS", "F-ARCH-INSTRUMENT",
	/* the SHOULD rows are no violations */
	"X-ARCH-3.3-2-standard-version", "X-ARCH-11-2-component"
};

static const char* negatives[] = {
	"X-ARCH-3.1-3-formal-name", "X-ARCH-3.2-1-two-graphs",
	"X-ARCH-3.3-1-no-meta", "X-ARCH-3.3-1-no-platform",
	"X-ARCH-4.1-1-duplicate", "X-ARCH-4.1-1-not-formal",
	"X-ARCH-4.1-2-no-body", "X-ARCH-4.1-2-type-not-first", "X-ARCH-4.1-2-type-space",
	"X-ARCH-4.1-3-name", "X-ARCH-4.1-3-repeated", "X-ARCH-4.1-3-reserved",
	"X-ARCH-5-1-choice", "X-ARCH-5.1-1-junction-in-element", "X-ARCH-5.1-1-port-in-root",
	"X-ARCH-5.1-1-port-no-name", "X-ARCH-5.1-2-duplicate-port", "X-ARCH-5.2-1-rect",
	"X-ARCH-6-1-to-element", "X-ARCH-6-1-to-level", "X-ARCH-6-2-trigger", "X-ARCH-6-2-two-records",
	"X-ARCH-8-1-empty", "X-ARCH-9-1-nested-level", "X-ARCH-9-2-time",
	"X-ARCH-9-4-mark-and-level", "X-ARCH-9-4-time", "X-ARCH-10-1-empty"
};

/* the keys the structures cannot hold: refused in both modes */
static const char* unholdable[] = {
	"X-ARCH-3.1-3-region-key", "X-ARCH-3.1-3-state-machine-key"
};

/* the edge of a level a draft moves to the root */
#define MOVED_EDGE "X-ARCH-3.2-2-edge-in-level"

/* every finding names the requirement of the document */
static int findings_of(const CyberiadaArchFinding* f, const char* requirement)
{
	if (!f) {
		return 0;
	}
	for (; f; f = f->next) {
		if (!f->requirement || strcmp(f->requirement, requirement) != 0) {
			return 0;
		}
	}
	return 1;
}

/* the requirement a single-fault document is named after: X-ARCH-<clause>-<n>-... */
static void expected_requirement(const char* name, char* requirement, size_t size)
{
	const char* clause = name + strlen("X-ARCH-");
	const char* dash = strchr(clause, '-');
	const char* end = dash ? strchr(dash + 1, '-') : NULL;
	int n = end ? (int)(end - clause) : (int)strlen(clause);
	snprintf(requirement, size, "CGML-ARCH-%.*s", n, clause);
}

static size_t findings_count(const CyberiadaArchFinding* f)
{
	size_t n = 0;
	for (; f; f = f->next) {
		n++;
	}
	return n;
}

static void diagram_path(const char* name, char* path, size_t size)
{
	snprintf(path, size, "diagrams/arch/%s.graphml", name);
}

static int read_document(const char* name, int flags)
{
	char path[256];
	CyberiadaDocument* doc = cyberiada_new_sm_document();
	int res;
	if (!doc) {
		return CYBERIADA_ASSERT;
	}
	diagram_path(name, path, sizeof(path));
	res = cyberiada_read_sm_document(doc, path, cybxmlCyberiada10, flags);
	cyberiada_destroy_sm_document(doc);
	return res;
}

static CyberiadaDocument* open_document(const char* path, int flags)
{
	CyberiadaDocument* doc = cyberiada_new_sm_document();
	if (doc && cyberiada_read_sm_document(doc, path, cybxmlCyberiada10, flags) != CYBERIADA_NO_ERROR) {
		cyberiada_destroy_sm_document(doc);
		return NULL;
	}
	return doc;
}

static CyberiadaDocument* open_example(const char* name, int flags)
{
	char path[256];
	diagram_path(name, path, sizeof(path));
	return open_document(path, flags);
}

static CyberiadaNode* find_node(CyberiadaDocument* doc, const char* id)
{
	return cyberiada_graph_find_node_by_id(doc->state_machines->nodes, id);
}

static CyberiadaEdge* find_edge(CyberiadaDocument* doc, const char* id)
{
	CyberiadaEdge* e;
	for (e = doc->state_machines->edges; e; e = e->next) {
		if (strcmp(e->id, id) == 0) {
			return e;
		}
	}
	return NULL;
}

static unsigned int diff_flags(CyberiadaDocument* doc1, CyberiadaDocument* doc2,
							   const char* node_id, const char* edge_id)
{
	CyberiadaDocumentDiff diff;
	unsigned int flags = 0;
	size_t i;
	TEST_ASSERT(cyberiada_diff_documents(doc1, doc2, NULL, &diff) == CYBERIADA_NO_ERROR);
	TEST_ASSERT(diff.sms_size == 1);
	if (!node_id && !edge_id) {
		flags = diff.flags;
	}
	for (i = 0; node_id && i < diff.sms[0].nodes_size; i++) {
		const CyberiadaNodeDiff* n = diff.sms[0].nodes + i;
		if (n->n1 && n->n2 && strcmp(n->n2->id, node_id) == 0) {
			flags = n->flags;
		}
	}
	for (i = 0; edge_id && i < diff.sms[0].edges_size; i++) {
		const CyberiadaEdgeDiff* e = diff.sms[0].edges + i;
		if (e->e1 && e->e2 && strcmp(e->e2->id, edge_id) == 0) {
			flags = e->flags;
		}
	}
	cyberiada_cleanup_document_diff(&diff);
	return flags;
}

static void test_examples(void)
{
	size_t i;
	char requirement[64];
	CyberiadaDocument *doc, *back;
	CyberiadaArchFinding* findings;
	const CyberiadaArchFinding* f;

	/* the valid architectures read only on request, in both modes, and list nothing */
	for (i = 0; i < sizeof(positives) / sizeof(const char*); i++) {
		TEST_ASSERT(read_document(positives[i], CYBERIADA_FLAG_NO) == CYBERIADA_FORMAT_ERROR);
		TEST_ASSERT(read_document(positives[i], CYBERIADA_FLAG_STRICT) == CYBERIADA_FORMAT_ERROR);
		TEST_ASSERT(read_document(positives[i], STRICT) == CYBERIADA_NO_ERROR);
		doc = open_example(positives[i], ARCH);
		TEST_ASSERT(doc);
		TEST_ASSERT(cyberiada_document_is_architecture(doc));
		TEST_ASSERT(doc->state_machines->nodes->type == cybNodeArchitecture);
		TEST_ASSERT(!doc->meta_info->standard_version);
		TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_NO_ERROR);
		TEST_ASSERT(findings == NULL);
		/* written and read back strictly, the same document */
		TEST_ASSERT(cyberiada_write_sm_document(doc, ROUNDTRIP, cybxmlCyberiada10,
												CYBERIADA_FLAG_STRICT) == CYBERIADA_NO_ERROR);
		back = open_document(ROUNDTRIP, STRICT);
		TEST_ASSERT(back);
		TEST_ASSERT(diff_flags(doc, back, NULL, NULL) == 0);
		cyberiada_destroy_sm_document(back);
		cyberiada_destroy_sm_document(doc);
	}

	/* a single-fault document is refused by the strict mode; the lenient mode reads and
	   writes it as a draft and the listing names its requirement alone */
	for (i = 0; i < sizeof(negatives) / sizeof(const char*); i++) {
		TEST_ASSERT(read_document(negatives[i], STRICT) == CYBERIADA_ARCH_ERROR);
		doc = open_example(negatives[i], ARCH);
		TEST_ASSERT(doc);
		TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_ARCH_ERROR);
		expected_requirement(negatives[i], requirement, sizeof(requirement));
		if (!findings_of(findings, requirement)) {
			fprintf(stderr, "%s: %lu findings, %s expected:\n", negatives[i],
					(unsigned long)findings_count(findings), requirement);
			for (f = findings; f; f = f->next) {
				fprintf(stderr, "  %s %s %s\n", f->requirement, f->element_id ? f->element_id : "-",
						f->message);
			}
			TEST_ASSERT(0);
		}
		TEST_ASSERT(findings->rule && strncmp(findings->rule, "ARCH-", strlen("ARCH-")) == 0);
		TEST_ASSERT(findings->message && *findings->message);
		cyberiada_destroy_arch_findings(findings);
		TEST_ASSERT(cyberiada_write_sm_document(doc, DRAFT, cybxmlCyberiada10,
												CYBERIADA_FLAG_STRICT) == CYBERIADA_ARCH_ERROR);
		TEST_ASSERT(cyberiada_write_sm_document(doc, DRAFT, cybxmlCyberiada10,
												CYBERIADA_FLAG_NO) == CYBERIADA_NO_ERROR);
		cyberiada_destroy_sm_document(doc);
		/* the draft keeps its fault */
		back = open_document(DRAFT, ARCH);
		TEST_ASSERT(back);
		TEST_ASSERT(cyberiada_check_arch_document(back, &findings) == CYBERIADA_ARCH_ERROR);
		TEST_ASSERT(strcmp(findings->requirement, requirement) == 0);
		cyberiada_destroy_arch_findings(findings);
		cyberiada_destroy_sm_document(back);
	}

	for (i = 0; i < sizeof(unholdable) / sizeof(const char*); i++) {
		TEST_ASSERT(read_document(unholdable[i], STRICT) == CYBERIADA_ARCH_ERROR);
		TEST_ASSERT(read_document(unholdable[i], ARCH) == CYBERIADA_FORMAT_ERROR);
	}

	TEST_ASSERT(read_document(MOVED_EDGE, STRICT) == CYBERIADA_ARCH_ERROR);
	doc = open_example(MOVED_EDGE, ARCH);
	TEST_ASSERT(doc);
	TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_NO_ERROR);
	cyberiada_destroy_sm_document(doc);
}

static void test_model(void)
{
	CyberiadaDocument* doc = open_example("F-ARCH-LINKS", STRICT);
	CyberiadaNode *level, *uno, *port, *junction;
	CyberiadaEdge* d1;

	TEST_ASSERT(doc);
	TEST_ASSERT(strcmp(doc->format, CYBERIADA_ARCH_FORMAT) == 0);
	TEST_ASSERT(strcmp(cyberiada_record_value(doc->meta_info->strings, "platform"), "ArduinoUno") == 0);
	level = find_node(doc, "lScenario");
	uno = find_node(doc, "uno");
	port = find_node(doc, "uno:USB");
	junction = find_node(doc, "j1");
	d1 = find_edge(doc, "d1");
	TEST_ASSERT(level && level->type == cybNodeLevel && strcmp(level->title, "Scenario") == 0);
	TEST_ASSERT(strcmp(cyberiada_record_value(level->records, CYBERIADA_ARCH_RECORD_TIME), "10 ms") == 0);
	TEST_ASSERT(uno && uno->type == cybNodeElement && uno->parent == level);
	TEST_ASSERT(strcmp(uno->records->name, CYBERIADA_ARCH_RECORD_TYPE) == 0);
	TEST_ASSERT(strcmp(cyberiada_record_value(uno->records, CYBERIADA_ARCH_RECORD_RUN), "main.graphml") == 0);
	TEST_ASSERT(port && port->type == cybNodePort && port->parent == uno && port->geometry_point);
	TEST_ASSERT(junction && junction->type == cybNodeJunction && junction->geometry_point);
	TEST_ASSERT(d1 && d1->type == cybEdgeConnection && d1->source == port && !d1->action);
	TEST_ASSERT(strcmp(cyberiada_record_value(d1->records, CYBERIADA_ARCH_RECORD_LABEL), "CSV") == 0);
	TEST_ASSERT(find_edge(doc, "cNote-d1")->type == cybEdgeComment &&
				find_edge(doc, "cNote-d1")->target_edge == d1);
	/* no layout of an architecture, no isomorphism */
	TEST_ASSERT(cyberiada_reconstruct_document_geometry(doc, 0) == CYBERIADA_NOT_IMPLEMENTED);
	TEST_ASSERT(cyberiada_update_document_geometry(doc, 0) == CYBERIADA_NOT_IMPLEMENTED);
	TEST_ASSERT(cyberiada_arrange_document_geometry(doc, 0) == CYBERIADA_NOT_IMPLEMENTED);
	{
		CyberiadaIsomorphismResult result;
		TEST_ASSERT(cyberiada_check_sm_isomorphism(doc->state_machines, doc->state_machines, 1, 0,
												   &result) == CYBERIADA_NOT_IMPLEMENTED);
	}
	/* only its own dialect */
	TEST_ASSERT(cyberiada_write_sm_document(doc, DRAFT, cybxmlYED, CYBERIADA_FLAG_NO) == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_write_sm_document(doc, DRAFT, cybxmlLapki, CYBERIADA_FLAG_NO) == CYBERIADA_BAD_PARAMETER);
	cyberiada_destroy_sm_document(doc);

	/* the reconstruction flags are ignored on an architecture */
	TEST_ASSERT(read_document("F-ARCH-LINKS", STRICT | CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY) == CYBERIADA_NO_ERROR);
	TEST_ASSERT(read_document("F-ARCH-LINKS", ARCH | CYBERIADA_FLAG_SKIP_GEOMETRY) == CYBERIADA_NO_ERROR);

	/* the flag leaves a state machine as it is */
	doc = open_document("diagrams/minimal.graphml", STRICT);
	TEST_ASSERT(doc && !cyberiada_document_is_architecture(doc));
	{
		CyberiadaArchFinding* findings = NULL;
		TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_NO_ERROR && !findings);
		TEST_ASSERT(cyberiada_check_arch_document(doc, NULL) == CYBERIADA_BAD_PARAMETER);
		TEST_ASSERT(cyberiada_check_arch_document(NULL, &findings) == CYBERIADA_BAD_PARAMETER);
	}
	cyberiada_destroy_sm_document(doc);
}

static void test_records(void)
{
	CyberiadaMetaStringList* records = NULL;
	CyberiadaDocument *doc1, *doc2;

	TEST_ASSERT(cyberiada_set_record(&records, "type", "resistor") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(cyberiada_set_record(&records, "R", "10 kOhm") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(cyberiada_set_record(&records, "R", "22 kOhm") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(strcmp(records->name, "type") == 0 && strcmp(records->next->value, "22 kOhm") == 0);
	TEST_ASSERT(!records->next->next);
	TEST_ASSERT(cyberiada_record_value(records, "missing") == NULL);
	TEST_ASSERT(cyberiada_remove_record(&records, "missing") == CYBERIADA_NOT_FOUND);
	TEST_ASSERT(cyberiada_remove_record(&records, "type") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(strcmp(records->name, "R") == 0 && !records->next);
	TEST_ASSERT(cyberiada_set_record(&records, "", "x") == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_set_record(NULL, "x", "x") == CYBERIADA_BAD_PARAMETER);
	TEST_ASSERT(cyberiada_remove_record(&records, "R") == CYBERIADA_NO_ERROR && records == NULL);

	/* a changed record is the RECORDS difference of its element or connection */
	doc1 = open_example("F-ARCH-LINKS", STRICT);
	doc2 = open_example("F-ARCH-LINKS", STRICT);
	TEST_ASSERT(doc1 && doc2);
	TEST_ASSERT(cyberiada_set_record(&(find_node(doc2, "robot")->records), "colour", "blue") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(cyberiada_set_record(&(find_edge(doc2, "d1")->records), "label", "JSON") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(diff_flags(doc1, doc2, "robot", NULL) == CYBERIADA_DIFF_FLAG_RECORDS);
	TEST_ASSERT(diff_flags(doc1, doc2, NULL, "d1") == CYBERIADA_DIFF_FLAG_RECORDS);
	TEST_ASSERT(diff_flags(doc1, doc2, "uno", NULL) == 0);
	cyberiada_destroy_sm_document(doc1);
	cyberiada_destroy_sm_document(doc2);
}

static CyberiadaNode* add_node(CyberiadaNode* parent, const char* id, CyberiadaNodeType type, const char* title)
{
	CyberiadaNode *node = cyberiada_new_node(id), *n;
	TEST_ASSERT(node);
	node->type = type;
	node->parent = parent;
	if (title) {
		TEST_ASSERT(cyberiada_copy_string(&(node->title), &(node->title_len), title) == CYBERIADA_NO_ERROR);
	}
	if (parent->children) {
		for (n = parent->children; n->next; n = n->next);
		n->next = node;
	} else {
		parent->children = node;
	}
	return node;
}

static void test_built(void)
{
	CyberiadaDocument *doc = cyberiada_new_arch_document(NULL), *back;
	CyberiadaNode *root, *uno, *ok;
	CyberiadaEdge* wire;
	CyberiadaArchFinding* findings;

	TEST_ASSERT(doc && cyberiada_document_is_architecture(doc));
	root = doc->state_machines->nodes;
	TEST_ASSERT(strcmp(root->id, "G") == 0 && root->type == cybNodeArchitecture);
	/* no metainformation parameters yet: ARCH-3 */
	TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_ARCH_ERROR);
	TEST_ASSERT(strcmp(findings->requirement, "CGML-ARCH-3.3-1") == 0);
	cyberiada_destroy_arch_findings(findings);
	TEST_ASSERT(cyberiada_set_record(&(doc->meta_info->strings), CYBERIADA_META_NAME, "Built") == CYBERIADA_NO_ERROR);
	TEST_ASSERT(cyberiada_set_record(&(doc->meta_info->strings), CYBERIADA_META_PLATFORM, "ArduinoUno") == CYBERIADA_NO_ERROR);

	uno = add_node(root, "uno", cybNodeElement, "uno");
	TEST_ASSERT(cyberiada_set_record(&(uno->records), CYBERIADA_ARCH_RECORD_TYPE, "arduino-uno-r3") == CYBERIADA_NO_ERROR);
	add_node(uno, "uno:D2", cybNodePort, "D2");
	ok = add_node(root, "ok", cybNodeElement, "ok");
	TEST_ASSERT(cyberiada_set_record(&(ok->records), CYBERIADA_ARCH_RECORD_TYPE, "button") == CYBERIADA_NO_ERROR);
	add_node(ok, "ok:1", cybNodePort, "1");
	wire = cyberiada_new_edge("w1", "ok:1", "uno:D2", 0);
	TEST_ASSERT(wire);
	wire->type = cybEdgeConnection;
	doc->state_machines->edges = wire;

	TEST_ASSERT(cyberiada_check_arch_document(doc, &findings) == CYBERIADA_NO_ERROR && !findings);
	TEST_ASSERT(cyberiada_write_sm_document(doc, BUILT, cybxmlCyberiada10, CYBERIADA_FLAG_STRICT) == CYBERIADA_NO_ERROR);
	back = open_document(BUILT, STRICT);
	TEST_ASSERT(back);
	TEST_ASSERT(strcmp(cyberiada_record_value(back->meta_info->strings, CYBERIADA_META_NAME), "Built") == 0);
	TEST_ASSERT(find_node(back, "nMeta") && find_node(back, "ok:1")->type == cybNodePort);
	TEST_ASSERT(find_edge(back, "w1")->type == cybEdgeConnection);
	cyberiada_destroy_sm_document(back);
	cyberiada_destroy_sm_document(doc);
}

int main(void)
{
	test_examples();
	test_model();
	test_records();
	test_built();
	cyberiada_cleanup_library();
	return 0;
}
