/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The EXT-ARCH rules: architecture documents (Cyberiada-GraphML-Architecture-1.0)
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

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "cyb_arch.h"
#include "cyb_meta.h"
#include "cyb_graph.h"
#include "cyb_types.h"
#include "cyb_error.h"

#define ARCH_RECORD_SEPARATOR  '/'
#define ARCH_RECORD_PARTS      '.'
#define ARCH_CHUNK_SEPARATOR   "\n\n"
#define ARCH_NAME_SEPARATOR    "/ "
#define ARCH_TIME_PREFIXES     "pnumkMG"
#define ARCH_TIME_UNIT         's'
#define ARCH_MESSAGE_MAX       512

/* the records a body of an element must not have: those of a level and a connection */
static const char* arch_not_element_records[] = {
	CYBERIADA_ARCH_RECORD_LEVEL, CYBERIADA_ARCH_RECORD_TIME, CYBERIADA_ARCH_RECORD_LABEL
};

/* the requirements of compat-tests testing spec 2.10 and the rules of ARCH-extension 12 */
#define ARCH_REQ_KEYS          "CGML-ARCH-3.1-3"
#define ARCH_REQ_ROOT          "CGML-ARCH-3.2-1"
#define ARCH_REQ_META          "CGML-ARCH-3.3-1"
#define ARCH_REQ_ELEMENT_NAME  "CGML-ARCH-4.1-1"
#define ARCH_REQ_ELEMENT_TYPE  "CGML-ARCH-4.1-2"
#define ARCH_REQ_RECORD_NAMES  "CGML-ARCH-4.1-3"
#define ARCH_REQ_VERTEX        "CGML-ARCH-5-1"
#define ARCH_REQ_PORTS         "CGML-ARCH-5.1-1"
#define ARCH_REQ_PORT_NAMES    "CGML-ARCH-5.1-2"
#define ARCH_REQ_JUNCTION      "CGML-ARCH-5.2-1"
#define ARCH_REQ_ENDS          "CGML-ARCH-6-1"
#define ARCH_REQ_CONNECTION    "CGML-ARCH-6-2"
#define ARCH_REQ_RUN           "CGML-ARCH-8-1"
#define ARCH_REQ_LEVELS        "CGML-ARCH-9-1"
#define ARCH_REQ_TIME          "CGML-ARCH-9-2"
#define ARCH_REQ_MARK          "CGML-ARCH-9-4"
#define ARCH_REQ_REFERENCE     "CGML-ARCH-10-1"
#define ARCH_REQ_SUBJECTS      "CGML-ARCH-11-1"
#define ARCH_RULE_FORMAT       "ARCH-1"
#define ARCH_RULE_ROOT         "ARCH-2"
#define ARCH_RULE_META         "ARCH-3"
#define ARCH_RULE_ELEMENT      "ARCH-4"
#define ARCH_RULE_VERTEX       "ARCH-5"
#define ARCH_RULE_ENDS         "ARCH-6"
#define ARCH_RULE_RECORDS      "ARCH-7"
#define ARCH_RULE_LEVELS       "ARCH-8"

/* -----------------------------------------------------------------------------
 * The records
 * ----------------------------------------------------------------------------- */

static int arch_blank_line(const char* start, const char* end)
{
	for (; start < end; start++) {
		if (!isspace((unsigned char)*start)) {
			return 0;
		}
	}
	return 1;
}

static int arch_append_record(CyberiadaMetaStringList*** last,
							  const char* name, size_t name_len,
							  const char* value, size_t value_len)
{
	CyberiadaMetaStringList* r = (CyberiadaMetaStringList*)calloc(1, sizeof(CyberiadaMetaStringList));
	if (!r) {
		return CYBERIADA_MEMORY_ERROR;
	}
	r->name = (char*)malloc(name_len + 1);
	r->value = (char*)malloc(value_len + 1);
	if (!r->name || !r->value) {
		free(r->name);
		free(r->value);
		free(r);
		return CYBERIADA_MEMORY_ERROR;
	}
	memcpy(r->name, name, name_len);
	r->name[name_len] = 0;
	r->name_len = name_len;
	memcpy(r->value, value, value_len);
	r->value[value_len] = 0;
	r->value_len = value_len;
	**last = r;
	*last = &(r->next);
	return CYBERIADA_NO_ERROR;
}

/* one chunk: the lines [start, end) */
static int arch_parse_chunk(CyberiadaMetaStringList*** last, const char* start, const char* end)
{
	const char *header_end, *sep, *name_start, *name_end, *value;
	header_end = memchr(start, '\n', (size_t)(end - start));
	if (!header_end) {
		header_end = end;
	}
	sep = memchr(start, ARCH_RECORD_SEPARATOR, (size_t)(header_end - start));
	if (sep) {
		name_start = start;
		name_end = sep;
		while (name_start < name_end && (*name_start == ' ' || *name_start == '\t')) name_start++;
		while (name_end > name_start && (name_end[-1] == ' ' || name_end[-1] == '\t')) name_end--;
		if (name_end > name_start) {
			value = sep + 1;
			while (value < end && (*value == ' ' || *value == '\t')) value++;
			return arch_append_record(last, name_start, (size_t)(name_end - name_start),
									  value, (size_t)(end - value));
		}
	}
	return arch_append_record(last, "", 0, start, (size_t)(end - start));
}

int cyberiada_arch_parse_records(const char* text, CyberiadaMetaStringList** records)
{
	CyberiadaMetaStringList** last = records;
	const char *line, *line_end, *run_start = NULL, *run_end = NULL;
	int res;

	if (!records) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*records = NULL;
	if (!text) {
		return CYBERIADA_NO_ERROR;
	}
	for (line = text; ; line = line_end + 1) {
		line_end = strchr(line, '\n');
		if (!line_end) {
			line_end = line + strlen(line);
		}
		if (!arch_blank_line(line, line_end)) {
			if (!run_start) {
				run_start = line;
			}
			run_end = line_end;
		} else if (run_start) {
			if ((res = arch_parse_chunk(&last, run_start, run_end)) != CYBERIADA_NO_ERROR) {
				cyberiada_destroy_meta_string_list(*records);
				*records = NULL;
				return res;
			}
			run_start = NULL;
		}
		if (!*line_end) {
			break;
		}
	}
	if (run_start && (res = arch_parse_chunk(&last, run_start, run_end)) != CYBERIADA_NO_ERROR) {
		cyberiada_destroy_meta_string_list(*records);
		*records = NULL;
		return res;
	}
	return CYBERIADA_NO_ERROR;
}

int cyberiada_arch_encode_records(const CyberiadaMetaStringList* records, char** text)
{
	const CyberiadaMetaStringList* r;
	size_t len = 1;
	char* p;

	if (!text) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*text = NULL;
	if (!records) {
		return CYBERIADA_NO_ERROR;
	}
	for (r = records; r; r = r->next) {
		len += strlen(r->name ? r->name : "") + strlen(r->value ? r->value : "") +
			strlen(ARCH_NAME_SEPARATOR) + strlen(ARCH_CHUNK_SEPARATOR);
	}
	*text = (char*)malloc(len);
	if (!*text) {
		return CYBERIADA_MEMORY_ERROR;
	}
	p = *text;
	*p = 0;
	for (r = records; r; r = r->next) {
		if (r != records) {
			strcpy(p, ARCH_CHUNK_SEPARATOR);
			p += strlen(p);
		}
		if (r->name && *(r->name)) {
			/* a chunk without a name goes as it was read */
			sprintf(p, "%s%s", r->name, ARCH_NAME_SEPARATOR);
			p += strlen(p);
		}
		strcpy(p, r->value ? r->value : "");
		p += strlen(p);
	}
	return CYBERIADA_NO_ERROR;
}

const char* cyberiada_record_value(const CyberiadaMetaStringList* records, const char* name)
{
	if (!name) {
		return NULL;
	}
	for (; records; records = records->next) {
		if (records->name && strcmp(records->name, name) == 0) {
			return records->value;
		}
	}
	return NULL;
}

int cyberiada_set_record(CyberiadaMetaStringList** records, const char* name, const char* value)
{
	CyberiadaMetaStringList** r;
	char* copy = NULL;
	size_t copy_len = 0;

	if (!records || !name || !*name || !value) {
		return CYBERIADA_BAD_PARAMETER;
	}
	for (r = records; *r; r = &((*r)->next)) {
		if ((*r)->name && strcmp((*r)->name, name) == 0) {
			if (cyberiada_copy_string(&copy, &copy_len, value) != CYBERIADA_NO_ERROR) {
				return CYBERIADA_MEMORY_ERROR;
			}
			free((*r)->value);
			(*r)->value = copy;
			(*r)->value_len = copy_len;
			return CYBERIADA_NO_ERROR;
		}
	}
	*r = cyberiada_new_meta_string(name, value);
	return *r ? CYBERIADA_NO_ERROR : CYBERIADA_MEMORY_ERROR;
}

int cyberiada_remove_record(CyberiadaMetaStringList** records, const char* name)
{
	CyberiadaMetaStringList **r, *found;

	if (!records || !name) {
		return CYBERIADA_BAD_PARAMETER;
	}
	for (r = records; *r; r = &((*r)->next)) {
		if ((*r)->name && strcmp((*r)->name, name) == 0) {
			found = *r;
			*r = found->next;
			found->next = NULL;
			return cyberiada_destroy_meta_string_list(found);
		}
	}
	return CYBERIADA_NOT_FOUND;
}

/* -----------------------------------------------------------------------------
 * The document
 * ----------------------------------------------------------------------------- */

CyberiadaMetainformation* cyberiada_arch_new_meta(void)
{
	return (CyberiadaMetainformation*)calloc(1, sizeof(CyberiadaMetainformation));
}

int cyberiada_arch_decode_meta(CyberiadaDocument* doc, const char* text, int strict)
{
	CyberiadaMetainformation* meta;
	CyberiadaMetaStringList *records, *r, **last;
	int res;

	if (!doc || doc->meta_info) {
		return CYBERIADA_BAD_PARAMETER;
	}
	if ((res = cyberiada_arch_parse_records(text, &records)) != CYBERIADA_NO_ERROR) {
		return res;
	}
	meta = cyberiada_arch_new_meta();
	if (!meta) {
		cyberiada_destroy_meta_string_list(records);
		return CYBERIADA_MEMORY_ERROR;
	}
	last = &(meta->strings);
	while (records) {
		r = records;
		records = r->next;
		r->next = NULL;
		if (!*(r->name)) {
			ERROR("Error decoding the architecture metainformation: cannot find separator\n");
			res = CYBERIADA_METADATA_FORMAT_ERROR;
		} else if (cyberiada_record_value(meta->strings, r->name)) {
			/* the parameter is declared once (6.9); the non-strict mode keeps the first one */
			if (strict) {
				ERROR("Error decoding the architecture metainformation: parameter %s is repeated\n", r->name);
				res = CYBERIADA_METADATA_FORMAT_ERROR;
			}
		} else {
			*last = r;
			last = &(r->next);
			continue;
		}
		cyberiada_destroy_meta_string_list(r);
		if (res != CYBERIADA_NO_ERROR) {
			cyberiada_destroy_meta_string_list(records);
			cyberiada_destroy_meta(meta);
			return res;
		}
	}
	doc->meta_info = meta;
	return CYBERIADA_NO_ERROR;
}

int cyberiada_document_is_architecture(const CyberiadaDocument* doc)
{
	return doc && doc->format && strcmp(doc->format, CYBERIADA_ARCH_FORMAT) == 0;
}

int cyberiada_init_arch_document(CyberiadaDocument* doc, const char* root_id)
{
	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}
	cyberiada_init_sm_document(doc);
	if (cyberiada_copy_string(&(doc->format), &(doc->format_len), CYBERIADA_ARCH_FORMAT) != CYBERIADA_NO_ERROR ||
		!(doc->meta_info = cyberiada_arch_new_meta()) ||
		!(doc->state_machines = cyberiada_new_sm()) ||
		!(doc->state_machines->nodes = cyberiada_new_node(root_id ? root_id : CYBERIADA_ARCH_ROOT_DEFAULT_ID))) {
		cyberiada_cleanup_sm_document(doc);
		return CYBERIADA_MEMORY_ERROR;
	}
	doc->state_machines->nodes->type = cybNodeArchitecture;
	return CYBERIADA_NO_ERROR;
}

CyberiadaDocument* cyberiada_new_arch_document(const char* root_id)
{
	CyberiadaDocument* doc = (CyberiadaDocument*)malloc(sizeof(CyberiadaDocument));
	if (!doc) {
		return NULL;
	}
	if (cyberiada_init_arch_document(doc, root_id) != CYBERIADA_NO_ERROR) {
		free(doc);
		return NULL;
	}
	return doc;
}

/* -----------------------------------------------------------------------------
 * The violations
 * ----------------------------------------------------------------------------- */

/* a strict check stops at the first violation, a listing collects them all */
typedef struct {
	int                    collect;
	CyberiadaArchFinding*  first;
	CyberiadaArchFinding** last;
} ArchCheck;

static int arch_report(ArchCheck* c, const char* requirement, const char* rule, const char* element_id,
					   const char* format, ...)
{
	char message[ARCH_MESSAGE_MAX];
	CyberiadaArchFinding* f;
	va_list args;

	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	if (!c->collect) {
		ERROR("ARCH: %s (%s)\n", message, requirement);
		return CYBERIADA_ARCH_ERROR;
	}
	f = (CyberiadaArchFinding*)calloc(1, sizeof(CyberiadaArchFinding));
	if (!f) {
		return CYBERIADA_MEMORY_ERROR;
	}
	*(c->last) = f;
	c->last = &(f->next);
	if (cyberiada_copy_string(&(f->requirement), NULL, requirement) != CYBERIADA_NO_ERROR ||
		cyberiada_copy_string(&(f->rule), NULL, rule) != CYBERIADA_NO_ERROR ||
		cyberiada_copy_string(&(f->element_id), NULL, element_id) != CYBERIADA_NO_ERROR ||
		cyberiada_copy_string(&(f->message), NULL, message) != CYBERIADA_NO_ERROR) {
		return CYBERIADA_MEMORY_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

static const char* arch_string(const char* s)
{
	return s ? s : "";
}

/* the formal name of n bytes (PNST 1044 10.1.1) */
static int arch_formal_name(const char* s, size_t n)
{
	size_t i;
	if (n == 0 || isdigit((unsigned char)s[0])) {
		return 0;
	}
	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		if (!(c < 0x80 && (isalnum(c) || c == '_'))) {
			return 0;
		}
	}
	return 1;
}

/* a formal name or <component>.<parameter> of two formal names */
static int arch_record_name_ok(const char* name)
{
	const char* dot = strchr(name, ARCH_RECORD_PARTS);
	if (!dot) {
		return arch_formal_name(name, strlen(name));
	}
	return arch_formal_name(name, (size_t)(dot - name)) &&
		!strchr(dot + 1, ARCH_RECORD_PARTS) && arch_formal_name(dot + 1, strlen(dot + 1));
}

static int arch_not_element_record(const char* name)
{
	size_t i;
	for (i = 0; i < sizeof(arch_not_element_records) / sizeof(*arch_not_element_records); i++) {
		if (strcmp(name, arch_not_element_records[i]) == 0) {
			return 1;
		}
	}
	return 0;
}

/* the bounds of the value without the spaces around */
static void arch_strip(const char* value, const char** start, const char** end)
{
	*start = arch_string(value);
	*end = *start + strlen(*start);
	while (*start < *end && isspace((unsigned char)**start)) (*start)++;
	while (*end > *start && isspace((unsigned char)(*end)[-1])) (*end)--;
}

/* a number and a time unit: [0-9]+(\.[0-9]+)? [pnumkMG]?s */
static int arch_time_ok(const char* value)
{
	const char *s, *end;
	arch_strip(value, &s, &end);
	if (s == end || !isdigit((unsigned char)*s)) {
		return 0;
	}
	while (s < end && isdigit((unsigned char)*s)) s++;
	if (s < end && *s == '.') {
		s++;
		if (s == end || !isdigit((unsigned char)*s)) {
			return 0;
		}
		while (s < end && isdigit((unsigned char)*s)) s++;
	}
	if (s == end || *s++ != ' ') {
		return 0;
	}
	if (s < end && strchr(ARCH_TIME_PREFIXES, *s) && s + 1 < end) {
		s++;
	}
	return s + 1 == end && *s == ARCH_TIME_UNIT;
}

/* the first record with a name: a chunk without one is no record */
static const CyberiadaMetaStringList* arch_first_record(const CyberiadaMetaStringList* r)
{
	while (r && !(r->name && *(r->name))) r = r->next;
	return r;
}

static int arch_check_element_records(ArchCheck* c, const CyberiadaNode* element)
{
	const CyberiadaMetaStringList *first, *r, *prev;
	const char *s, *end;
	size_t runs = 0;
	int empty_run = 0, res = CYBERIADA_NO_ERROR;

	first = arch_first_record(element->records);
	if (!element->records) {
		res = arch_report(c, ARCH_REQ_ELEMENT_TYPE, ARCH_RULE_ELEMENT, element->id,
						  "element %s has no body", element->id);
	} else if (!first || strcmp(first->name, CYBERIADA_ARCH_RECORD_TYPE) != 0) {
		res = arch_report(c, ARCH_REQ_ELEMENT_TYPE, ARCH_RULE_ELEMENT, element->id,
						  "element %s: the first record is not type/", element->id);
	} else {
		arch_strip(first->value, &s, &end);
		while (s < end && !isspace((unsigned char)*s)) s++;
		if (s == arch_string(first->value) + strspn(arch_string(first->value), " \t\r\n\v\f") || s != end) {
			res = arch_report(c, ARCH_REQ_ELEMENT_TYPE, ARCH_RULE_ELEMENT, element->id,
							  "element %s: type %s is empty or has spaces", element->id, arch_string(first->value));
		}
	}
	for (r = element->records; r && res == CYBERIADA_NO_ERROR; r = r->next) {
		if (!r->name || !*(r->name)) {
			res = arch_report(c, ARCH_REQ_RECORD_NAMES, ARCH_RULE_RECORDS, element->id,
							  "element %s: a record without a name", element->id);
			continue;
		}
		if (!arch_record_name_ok(r->name)) {
			res = arch_report(c, ARCH_REQ_RECORD_NAMES, ARCH_RULE_RECORDS, element->id,
							  "element %s: record name %s", element->id, r->name);
		} else if (arch_not_element_record(r->name)) {
			res = arch_report(c, ARCH_REQ_RECORD_NAMES, ARCH_RULE_RECORDS, element->id,
							  "element %s: %s/ is not an element record", element->id, r->name);
		} else {
			for (prev = element->records; prev != r; prev = prev->next) {
				if (prev->name && strcmp(prev->name, r->name) == 0) {
					res = arch_report(c, ARCH_REQ_RECORD_NAMES, ARCH_RULE_RECORDS, element->id,
									  "element %s: record %s is repeated", element->id, r->name);
					break;
				}
			}
		}
		if (strcmp(r->name, CYBERIADA_ARCH_RECORD_RUN) == 0) {
			runs++;
			arch_strip(r->value, &s, &end);
			if (s == end) {
				empty_run = 1;
			}
		} else if (res == CYBERIADA_NO_ERROR && strcmp(r->name, CYBERIADA_ARCH_RECORD_ARCHITECTURE) == 0) {
			arch_strip(r->value, &s, &end);
			if (s == end) {
				res = arch_report(c, ARCH_REQ_REFERENCE, ARCH_RULE_RECORDS, element->id,
								  "element %s: architecture/ is empty", element->id);
			}
		}
	}
	if (res == CYBERIADA_NO_ERROR && (runs > 1 || empty_run)) {
		res = arch_report(c, ARCH_REQ_RUN, ARCH_RULE_RECORDS, element->id,
						  "element %s: run/ is repeated or empty", element->id);
	}
	return res;
}

static int arch_check_ports(ArchCheck* c, const CyberiadaNode* element)
{
	const CyberiadaNode *port, *prev;
	int res = CYBERIADA_NO_ERROR;
	for (port = element->children; port && res == CYBERIADA_NO_ERROR; port = port->next) {
		if (port->type != cybNodePort) {
			res = arch_report(c, ARCH_REQ_PORTS, ARCH_RULE_VERTEX, port->id,
							  "node %s in the nested graph of element %s is not a port", port->id, element->id);
			continue;
		}
		if (!port->title) {
			res = arch_report(c, ARCH_REQ_PORTS, ARCH_RULE_VERTEX, port->id, "port %s has no dName", port->id);
			continue;
		}
		for (prev = element->children; prev != port; prev = prev->next) {
			if (prev->type == cybNodePort && prev->title && strcmp(prev->title, port->title) == 0) {
				res = arch_report(c, ARCH_REQ_PORT_NAMES, ARCH_RULE_VERTEX, port->id,
								  "element %s: port name %s is repeated", element->id, port->title);
				break;
			}
		}
	}
	return res;
}

static int arch_check_level(ArchCheck* c, const CyberiadaNode* level)
{
	const CyberiadaMetaStringList* r;
	int res = CYBERIADA_NO_ERROR;
	if (level->parent && level->parent->type == cybNodeLevel) {
		res = arch_report(c, ARCH_REQ_LEVELS, ARCH_RULE_LEVELS, level->id, "level %s inside level %s",
						  level->id, level->parent->id);
	}
	if (res == CYBERIADA_NO_ERROR && !level->title) {
		res = arch_report(c, ARCH_REQ_LEVELS, ARCH_RULE_LEVELS, level->id, "level %s has no dName", level->id);
	}
	for (r = level->records; r && res == CYBERIADA_NO_ERROR; r = r->next) {
		if (r->name && strcmp(r->name, CYBERIADA_ARCH_RECORD_TIME) == 0 && !arch_time_ok(r->value)) {
			res = arch_report(c, ARCH_REQ_TIME, ARCH_RULE_RECORDS, level->id, "level %s: time/ %s is not a time",
							  level->id, arch_string(r->value));
		}
	}
	return res;
}

/* the element names are unique in the document */
static int arch_check_unique_name(ArchCheck* c, const CyberiadaNode* root, const CyberiadaNode* element,
								  const CyberiadaNode* nodes, int* seen)
{
	const CyberiadaNode* n;
	int res = CYBERIADA_NO_ERROR;
	for (n = nodes; n && !*seen && res == CYBERIADA_NO_ERROR; n = n->next) {
		if (n == element) {
			*seen = 1;
			break;
		}
		if (n->type == cybNodeElement && n->title && strcmp(n->title, element->title) == 0) {
			*seen = 1;
			return arch_report(c, ARCH_REQ_ELEMENT_NAME, ARCH_RULE_ELEMENT, element->id,
							   "elements %s and %s share the name %s", n->id, element->id, element->title);
		}
		if (n->children) {
			res = arch_check_unique_name(c, root, element, n->children, seen);
		}
	}
	return res;
}

static int arch_check_nodes(ArchCheck* c, const CyberiadaNode* root, const CyberiadaNode* nodes)
{
	const CyberiadaNode* n;
	int seen, res = CYBERIADA_NO_ERROR;
	for (n = nodes; n && res == CYBERIADA_NO_ERROR; n = n->next) {
		if (n->formal_title || n->collapsed_flag || n->link) {
			res = arch_report(c, ARCH_REQ_KEYS, ARCH_RULE_FORMAT, n->id,
							  "node %s has a formal name, a collapsed flag or a submachine link", n->id);
			continue;
		}
		switch (n->type) {
		case cybNodeElement:
			if (!n->title || !arch_formal_name(n->title, strlen(n->title))) {
				res = arch_report(c, ARCH_REQ_ELEMENT_NAME, ARCH_RULE_ELEMENT, n->id,
								  "element %s: dName %s is not a formal name", n->id, arch_string(n->title));
			} else {
				seen = 0;
				res = arch_check_unique_name(c, root, n, root->children, &seen);
			}
			if (res == CYBERIADA_NO_ERROR) {
				res = arch_check_element_records(c, n);
			}
			if (res == CYBERIADA_NO_ERROR) {
				res = arch_check_ports(c, n);
			}
			break;
		case cybNodeLevel:
			res = arch_check_level(c, n);
			break;
		case cybNodePort:
			if (!n->parent || n->parent->type != cybNodeElement) {
				res = arch_report(c, ARCH_REQ_PORTS, ARCH_RULE_VERTEX, n->id, "port %s outside an element", n->id);
			}
			break;
		case cybNodeJunction:
			if (n->geometry_rect) {
				res = arch_report(c, ARCH_REQ_JUNCTION, ARCH_RULE_VERTEX, n->id, "junction %s has a rect geometry",
								  n->id);
			}
			break;
		case cybNodeComment:
		case cybNodeFormalComment:
			break;
		default:
			res = arch_report(c, ARCH_REQ_VERTEX, ARCH_RULE_VERTEX, n->id,
							  "node %s of type %d is not admissible in an architecture", n->id, (int)n->type);
			break;
		}
		if (res == CYBERIADA_NO_ERROR && n->children) {
			res = arch_check_nodes(c, root, n->children);
		}
	}
	return res;
}

/* the end of an edge, by its id when a document built in memory has no pointer */
static const CyberiadaNode* arch_edge_end(const CyberiadaSM* sm, const CyberiadaNode* node, const char* id)
{
	return node ? node : (id ? cyberiada_graph_find_node_by_id(sm->nodes, id) : NULL);
}

static size_t arch_count_meta(const CyberiadaNode* nodes)
{
	size_t n = 0;
	for (; nodes; nodes = nodes->next) {
		if (cyberiada_graph_node_is_meta(nodes)) {
			n++;
		}
		n += arch_count_meta(nodes->children);
	}
	return n;
}

/* an element of the architecture runs a program */
static int arch_has_run(const CyberiadaNode* nodes)
{
	for (; nodes; nodes = nodes->next) {
		if (nodes->type == cybNodeElement && cyberiada_record_value(nodes->records, CYBERIADA_ARCH_RECORD_RUN)) {
			return 1;
		}
		if (arch_has_run(nodes->children)) {
			return 1;
		}
	}
	return 0;
}

/* the level of the whole diagram in the metainformation */
static int arch_check_mark(ArchCheck* c, const CyberiadaDocument* doc, const CyberiadaSM* sm)
{
	const char* kind = cyberiada_record_value(doc->meta_info->strings, CYBERIADA_ARCH_RECORD_LEVEL);
	const char* time = cyberiada_record_value(doc->meta_info->strings, CYBERIADA_ARCH_RECORD_TIME);
	const CyberiadaNode* n;
	const char *s, *end;
	int res = CYBERIADA_NO_ERROR;

	if (time && !arch_time_ok(time)) {
		res = arch_report(c, ARCH_REQ_MARK, ARCH_RULE_RECORDS, NULL, "CGML_META: time/ %s is not a time", time);
	}
	if (!kind || res != CYBERIADA_NO_ERROR) {
		return res;
	}
	arch_strip(kind, &s, &end);
	if (s == end) {
		res = arch_report(c, ARCH_REQ_MARK, ARCH_RULE_LEVELS, NULL, "CGML_META: level/ is empty");
	}
	for (n = sm->nodes->children; n && res == CYBERIADA_NO_ERROR; n = n->next) {
		if (n->type == cybNodeLevel) {
			return arch_report(c, ARCH_REQ_MARK, ARCH_RULE_LEVELS, n->id,
							   "level/ in CGML_META beside the level %s", n->id);
		}
	}
	return res;
}

static int arch_check_meta(ArchCheck* c, const CyberiadaDocument* doc, const CyberiadaSM* sm)
{
	const CyberiadaEdge* e;
	int res = CYBERIADA_NO_ERROR;

	if (!doc->meta_info) {
		return arch_report(c, ARCH_REQ_META, ARCH_RULE_META, sm->nodes->id, "no CGML_META in the root");
	}
	if (arch_count_meta(sm->nodes->children) > 1) {
		res = arch_report(c, ARCH_REQ_META, ARCH_RULE_META, NULL, "a second CGML_META");
	}
	if (res == CYBERIADA_NO_ERROR && !cyberiada_record_value(doc->meta_info->strings, CYBERIADA_META_NAME)) {
		res = arch_report(c, ARCH_REQ_META, ARCH_RULE_META, NULL, "CGML_META has no %s/", CYBERIADA_META_NAME);
	}
	if (res == CYBERIADA_NO_ERROR && !cyberiada_record_value(doc->meta_info->strings, CYBERIADA_META_PLATFORM) &&
		arch_has_run(sm->nodes->children)) {
		res = arch_report(c, ARCH_REQ_META, ARCH_RULE_META, NULL, "CGML_META has no %s/", CYBERIADA_META_PLATFORM);
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = arch_check_mark(c, doc, sm);
	}
	for (e = sm->edges; e && res == CYBERIADA_NO_ERROR; e = e->next) {
		if (e->type == cybEdgeComment &&
			(cyberiada_graph_node_is_meta(arch_edge_end(sm, e->source, e->source_id)) ||
			 cyberiada_graph_node_is_meta(arch_edge_end(sm, e->target, e->target_id)))) {
			res = arch_report(c, ARCH_REQ_META, ARCH_RULE_META, e->id, "comment link %s on CGML_META", e->id);
		}
	}
	return res;
}

static int arch_end_ok(const CyberiadaNode* node)
{
	return node && (node->type == cybNodePort || node->type == cybNodeJunction);
}

static int arch_subject_ok(const CyberiadaSM* sm, const CyberiadaEdge* link)
{
	const CyberiadaNode* target;
	const CyberiadaEdge* target_edge = link->target_edge;
	if (!target_edge && !link->target && link->target_id) {
		target_edge = cyberiada_graph_find_edge_by_id(sm->edges, link->target_id);
	}
	if (target_edge) {
		return target_edge->type != cybEdgeComment;
	}
	target = arch_edge_end(sm, link->target, link->target_id);
	return target && (target->type == cybNodeElement || target->type == cybNodePort ||
					  target->type == cybNodeJunction || target->type == cybNodeLevel);
}

static int arch_check_edges(ArchCheck* c, const CyberiadaSM* sm)
{
	const CyberiadaEdge* e;
	const CyberiadaMetaStringList* r;
	int res = CYBERIADA_NO_ERROR;

	for (e = sm->edges; e && res == CYBERIADA_NO_ERROR; e = e->next) {
		const CyberiadaNode* source = arch_edge_end(sm, e->source, e->source_id);
		if (e->type == cybEdgeComment) {
			if (!source || (source->type != cybNodeComment && source->type != cybNodeFormalComment)) {
				res = arch_report(c, ARCH_REQ_SUBJECTS, ARCH_RULE_ENDS, e->id,
								  "comment link %s: source %s is not a comment", e->id, arch_string(e->source_id));
			} else if (!arch_subject_ok(sm, e)) {
				res = arch_report(c, ARCH_REQ_SUBJECTS, ARCH_RULE_ENDS, e->id,
								  "comment link %s: %s is not a subject", e->id, arch_string(e->target_id));
			}
			continue;
		}
		if (!arch_end_ok(source)) {
			res = arch_report(c, ARCH_REQ_ENDS, ARCH_RULE_ENDS, e->id,
							  "connection %s: %s is not a port or a junction", e->id, arch_string(e->source_id));
		} else if (!arch_end_ok(arch_edge_end(sm, e->target, e->target_id))) {
			res = arch_report(c, ARCH_REQ_ENDS, ARCH_RULE_ENDS, e->id,
							  "connection %s: %s is not a port or a junction", e->id, arch_string(e->target_id));
		}
		if (res == CYBERIADA_NO_ERROR && e->records) {
			r = e->records;
			if (r->next || !r->name || strcmp(r->name, CYBERIADA_ARCH_RECORD_LABEL) != 0) {
				res = arch_report(c, ARCH_REQ_CONNECTION, ARCH_RULE_RECORDS, e->id,
								  "connection %s: dData is not a single label/", e->id);
			}
		}
		if (res == CYBERIADA_NO_ERROR && e->action) {
			res = arch_report(c, ARCH_REQ_CONNECTION, ARCH_RULE_RECORDS, e->id,
							  "connection %s carries a transition action", e->id);
		}
	}
	return res;
}

static int arch_check_document(ArchCheck* c, const CyberiadaDocument* doc)
{
	const CyberiadaSM* sm = doc->state_machines;
	const CyberiadaNode* root;
	int res = CYBERIADA_NO_ERROR;

	if (!sm || !sm->nodes) {
		return arch_report(c, ARCH_REQ_ROOT, ARCH_RULE_ROOT, NULL, "the document has no root graph");
	}
	root = sm->nodes;
	if (sm->next) {
		res = arch_report(c, ARCH_REQ_ROOT, ARCH_RULE_ROOT, sm->next->nodes ? sm->next->nodes->id : NULL,
						  "more than one top-level graph");
	}
	if (res == CYBERIADA_NO_ERROR && root->type != cybNodeArchitecture) {
		res = arch_report(c, ARCH_REQ_ROOT, ARCH_RULE_ROOT, root->id, "the root %s is not an architecture root",
						  root->id);
	}
	if (res == CYBERIADA_NO_ERROR && root->title) {
		res = arch_report(c, ARCH_REQ_ROOT, ARCH_RULE_ROOT, root->id, "the root graph has a dName");
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = arch_check_meta(c, doc, sm);
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = arch_check_nodes(c, root, root->children);
	}
	if (res == CYBERIADA_NO_ERROR) {
		res = arch_check_edges(c, sm);
	}
	return res;
}

int cyberiada_check_arch(const CyberiadaDocument* doc)
{
	ArchCheck c;
	if (!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}
	memset(&c, 0, sizeof(ArchCheck));
	return arch_check_document(&c, doc);
}

int cyberiada_check_arch_document(const CyberiadaDocument* doc, CyberiadaArchFinding** findings)
{
	ArchCheck c;
	int res;

	if (!doc || !findings) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*findings = NULL;
	if (!cyberiada_document_is_architecture(doc)) {
		return CYBERIADA_NO_ERROR;
	}
	c.collect = 1;
	c.first = NULL;
	c.last = &(c.first);
	res = arch_check_document(&c, doc);
	if (res != CYBERIADA_NO_ERROR) {
		cyberiada_destroy_arch_findings(c.first);
		return res;
	}
	*findings = c.first;
	return c.first ? CYBERIADA_ARCH_ERROR : CYBERIADA_NO_ERROR;
}

int cyberiada_destroy_arch_findings(CyberiadaArchFinding* findings)
{
	CyberiadaArchFinding* next;
	while (findings) {
		next = findings->next;
		free(findings->requirement);
		free(findings->rule);
		free(findings->element_id);
		free(findings->message);
		free(findings);
		findings = next;
	}
	return CYBERIADA_NO_ERROR;
}
