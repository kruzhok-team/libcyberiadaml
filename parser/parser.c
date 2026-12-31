/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The command line GraphML parser program
 *
 * Copyright (C) 2024-2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 * ----------------------------------------------------------------------------- */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

#include "cyberiadaml.h"
#include "listing.h"

#define CMD_PRINT                   1
#define CMD_CONVERT                 2
#define CMD_ISOMORPH                3
#define CMD_DIFF                    4
#define CMD_LISTING                 5
#define CMD_CHECK                   6
#define CMD_TEXT                    7

#define CMD_PARAM_INDEX_FROM_TYPE   0
#define CMD_PARAM_INDEX_TO_TYPE     1
#define CMD_PARAM_INDEX_GRAPH       2
#define CMD_PARAM_INDEX_GRAPH2      3
#define CMD_PARAM_INDEX_SILENT      4
#define CMD_PARAM_INDEX_SKIP_GEOM   5
#define CMD_PARAM_INDEX_SKIP_EMPTY  6
#define CMD_PARAM_INDEX_RECONSTR    7
#define CMD_PARAM_INDEX_RECONSTR_SM 8
#define CMD_PARAM_INDEX_SIMPLIFY_ID 9
#define CMD_PARAM_INDEX_SKIP_META   10
#define CMD_PARAM_INDEX_STRICT      11
#define CMD_PARAM_INDEX_NO_COMMENTS 12
#define CMD_PARAM_INDEX_GEOMETRY    13

#define CMD_PARAMETER_FROM_TYPE     1
#define CMD_PARAMETER_TO_TYPE       2
#define CMD_PARAMETER_GRAPH         4
#define CMD_PARAMETER_GRAPH2        8
#define CMD_PARAMETER_SILENT        16
#define CMD_PARAMETER_SKIP_GEOM     32
#define CMD_PARAMETER_SKIP_EMPTY    64
#define CMD_PARAMETER_RECONSTR      128
#define CMD_PARAMETER_RECONSTR_SM   256
#define CMD_PARAMETER_SIMPLIFY_ID   512
#define CMD_PARAMETER_SKIP_META     1024
#define CMD_PARAMETER_STRICT        2048
#define CMD_PARAMETER_NO_COMMENTS   4096
#define CMD_PARAMETER_GEOMETRY      8192

const char* formats[] = {
	"cyberiada",    /* cybxmlCyberiada10 */
	"yed",          /* cybxmlYED */
	"yed-ostranna", /* cybxmlYEDOstranna */
	"yed-berloga",  /* cybxmlYEDBerloga16 */
	"lapki"         /* cybxmlLapki */
};

const char* format_descr[] = {
	"Cyberiada-GraphML 1.0 format",
	"yEd editor format (the Ostranna dialect is written)",
	"yEd editor format used by Ostranna projects and the Orbita Simulator",
	"yEd editor format of the Berloga 1.6 tool",
	"Cyberiada-GraphML 1.0 dialect of the Lapki IDE (lapki-client, lapki-compiler)"
};

size_t format_count = sizeof(formats) / sizeof(char*);

typedef enum {
	argNone = 0,
	argFile,
	argFormat
} CommandArgumentType;

typedef struct {
	int                 code;
	const char*         short_name;
	const char*         long_name;
	CommandArgumentType argument;
	const char*         descr;
	int                 present;
	const char*         arg_value;
	CyberiadaXMLFormat  arg_format;
} CyberiadaCommandParameters;

CyberiadaCommandParameters parameters[] = {
	{CMD_PARAMETER_FROM_TYPE,   "-f",  "--file-format",         argFormat, "source graph format (see below)", 0, NULL, cybxmlUnknown},
	{CMD_PARAMETER_TO_TYPE,     "-t",  "--output-format",       argFormat, "target/compared graph format (see below)", 0, NULL, cybxmlUnknown},
	{CMD_PARAMETER_GRAPH,       "-g",  "--graph",               argFile,   "path to the source graph file", 0, NULL, -1},
	{CMD_PARAMETER_GRAPH2,      "-o",  "--output-graph",        argFile,   "path to the target/compared graph file", 0, NULL, -1},
	{CMD_PARAMETER_SILENT,      "-s",  "--silent",              argNone,   "do not print information to stdout", 0, NULL, -1},
	{CMD_PARAMETER_SKIP_GEOM,   "-S",  "--skip-geometry",       argNone,   "skip geometry of the loaded graph", 0, NULL, -1},
	{CMD_PARAMETER_SKIP_EMPTY,  "-e",  "--skip-empty-behavior", argNone,   "skip empty behavior in actions of the loaded graph", 0, NULL, -1},
	{CMD_PARAMETER_RECONSTR,    "-r",  "--reconstruct",         argNone,   "reconstruct geometry of the loaded graph (w/o SM)", 0, NULL, -1},
	{CMD_PARAMETER_RECONSTR_SM, "-R",  "--reconstruct-sm",      argNone,   "reconstruct geometry of the loaded graph (with SM)", 0, NULL, -1},
	{CMD_PARAMETER_SIMPLIFY_ID, "-i",  "--simplify-ids",        argNone,   "simplify graph identifiers", 0, NULL, -1},
	{CMD_PARAMETER_SKIP_META,   "-m",  "--skip-meta",           argNone,   "skip meta from the loaded graph", 0, NULL, -1},
	{CMD_PARAMETER_STRICT,      "-x",  "--strict",              argNone,   "strictly check the standard requirements", 0, NULL, -1},
	{CMD_PARAMETER_NO_COMMENTS, "-C",  "--ignore-comments",     argNone,   "leave the comments out of the diff", 0, NULL, -1},
	{CMD_PARAMETER_GEOMETRY,    "-G",  "--geometry",            argNone,   "compare the geometry in the diff", 0, NULL, -1},
};

size_t parameters_count = sizeof(parameters) / sizeof(CyberiadaCommandParameters);

typedef struct {
	int         code;
	const char* name;
	int         single_parameter;
	int         required_parameters;
	int         optional_parameters;
	const char* descr;
} CyberiadaCommand;

CyberiadaCommand commands[] = {
	{CMD_PRINT,   "print", CMD_PARAMETER_GRAPH, CMD_PARAMETER_GRAPH,
	 CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_SILENT | CMD_PARAMETER_RECONSTR | CMD_PARAMETER_RECONSTR_SM | CMD_PARAMETER_SKIP_GEOM |
	 CMD_PARAMETER_SKIP_EMPTY | CMD_PARAMETER_SIMPLIFY_ID | CMD_PARAMETER_SKIP_META | CMD_PARAMETER_STRICT,
	 "read the HSM diagram and print its content to stdout; use -f key to set the graph format (default - unknown)"},
	{CMD_CONVERT, "convert", 0, CMD_PARAMETER_GRAPH | CMD_PARAMETER_GRAPH2,
	 CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_TO_TYPE | CMD_PARAMETER_SILENT | CMD_PARAMETER_RECONSTR | CMD_PARAMETER_RECONSTR_SM |
	 CMD_PARAMETER_SIMPLIFY_ID | CMD_PARAMETER_SKIP_META | CMD_PARAMETER_STRICT,
	 "convert HSM from -f <from-format> to -t <output-format> into the file named -o <output-graph>"},
	{CMD_ISOMORPH, "isomorph", 0, CMD_PARAMETER_GRAPH | CMD_PARAMETER_GRAPH2,
	 CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_TO_TYPE | CMD_PARAMETER_SILENT | CMD_PARAMETER_SKIP_GEOM | CMD_PARAMETER_SKIP_EMPTY |
	 CMD_PARAMETER_SIMPLIFY_ID | CMD_PARAMETER_SKIP_META | CMD_PARAMETER_STRICT,
	 "check the structural similarity of the single HSMs from <graph> and <output-graph> and print the differences"},
	{CMD_DIFF,    "diff", 0, CMD_PARAMETER_GRAPH | CMD_PARAMETER_GRAPH2,
	 CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_TO_TYPE | CMD_PARAMETER_SILENT | CMD_PARAMETER_SKIP_GEOM | CMD_PARAMETER_SKIP_EMPTY |
	 CMD_PARAMETER_SKIP_META | CMD_PARAMETER_STRICT | CMD_PARAMETER_NO_COMMENTS | CMD_PARAMETER_GEOMETRY,
	 "compare the revisions <graph> and <output-graph> of a document, print a line per changed element; exit 1 when they differ"},
	{CMD_LISTING, "listing", CMD_PARAMETER_GRAPH, CMD_PARAMETER_GRAPH, CMD_PARAMETER_FROM_TYPE,
	 "print the elements of the HSM diagram a line each, without the geometry: the textconv driver of git"},
	{CMD_CHECK,   "check", CMD_PARAMETER_GRAPH, CMD_PARAMETER_GRAPH, CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_STRICT,
	 "print the broken constraints of the PRIMS standard a line each: the clause, the element, the message; exit 1 when found"},
	{CMD_TEXT,    "text", CMD_PARAMETER_GRAPH, CMD_PARAMETER_GRAPH,
	 CMD_PARAMETER_FROM_TYPE | CMD_PARAMETER_SKIP_META | CMD_PARAMETER_STRICT,
	 "print the HSM diagram in the text notation CyberiadaML-Text (experimental)"}
};

size_t commands_count = sizeof(commands) / sizeof(CyberiadaCommand);
	
static void print_usage(const char* name)
{
	size_t i;
	fprintf(stderr, "%s <command> <command-parameters>\n", name);
#ifdef __DEBUG__
	fprintf(stderr, "Debug verision\n");
#endif
	fprintf(stderr, "\nSupported commands:\n");
	for (i = 0; i < commands_count; i++) {
		fprintf(stderr, "  %-20s %s\n", commands[i].name, commands[i].descr);
	}
	fprintf(stderr, "\nSupported parameters:\n");
	for (i = 0; i < parameters_count; i++) {
		fprintf(stderr, "  %-3s %-15s %s\n", parameters[i].short_name, parameters[i].long_name, parameters[i].descr);
	}
	fprintf(stderr, "\nSupported formats:\n");
	for (i = 0; i < format_count; i++) {
		fprintf(stderr, "  %-20s %s\n", formats[i], format_descr[i]);
	}
	fprintf(stderr, "\n");
}

int parse_arguments(int argc, char** argv)
{
	CyberiadaCommand* cmd = NULL;
	int a;
	size_t i, j;
	
	for (i = 0; i < commands_count; i++) {
		if (strcmp(argv[1], commands[i].name) == 0) {
			cmd = commands + i;
			break;
		}
	}
	if (!cmd) {
		return 0;
	}

	/* the only parameter w/o key */
	if (argc == 3 && cmd->single_parameter) {
		for (i = 0; i < parameters_count; i++) {
			if (parameters[i].code == cmd->single_parameter) {
				parameters[i].present = 1;
				parameters[i].arg_value = argv[2];
				return cmd->code;
			}
		}
	} else {
		for (a = 2; a < argc; a++) {
			const char* arg_str = argv[a];
			for (i = 0; i < parameters_count; i++) {
				if (strcmp(arg_str, parameters[i].short_name) == 0 ||
					strcmp(arg_str, parameters[i].long_name) == 0) {
					
					parameters[i].present = 1;
					if (parameters[i].argument != argNone) {
						if (a + 1 == argc) {
							fprintf(stderr, "Argument required!\n");
							return 0;
						}
						parameters[i].arg_value = argv[a + 1];
						a++;
						if (parameters[i].argument == argFormat) {
							int found = 0;
							for(j = 0; j < format_count; j++) {
								if (strcmp(parameters[i].arg_value, formats[j]) == 0) {
									found = 1;
									parameters[i].arg_format = (CyberiadaXMLFormat)j; 
									break;
								}
							}
							if (!found) {
								fprintf(stderr, "Wrong graphml format specified: %s\n\n", parameters[i].arg_value);
								return 0;
							}
						}
					}
					break;
				}
			}
		}
	}
	
	return cmd->code;
}

/* the names of the CYBERIADA_DIFF_FLAG_* bits, from the lowest */
const char* diff_flag_names[] = {
	"added", "removed", "type", "title", "actions", "parent", "link", "comment", "color", "geometry",
	"collapsed", "source", "target", "trigger", "guard", "behavior", "propagation", "subject", "meta",
	"elements", "records"
};

size_t diff_flag_names_count = sizeof(diff_flag_names) / sizeof(char*);

static void print_diff_line(const char* kind, const char* id1, const char* id2, unsigned int flags)
{
	size_t i;
	printf("%s %s %s", kind, id1 ? id1 : "-", id2 ? id2 : "-");
	for (i = 0; i < diff_flag_names_count; i++) {
		if (flags & (1U << i)) {
			printf(" %s", diff_flag_names[i]);
		}
	}
	printf("\n");
}

static void print_document_diff(const CyberiadaDocumentDiff* diff)
{
	size_t i, j;
	for (i = 0; i < diff->meta_size; i++) {
		const CyberiadaMetaDiff* m = diff->meta + i;
		printf("meta %s: %s -> %s\n", m->name, m->value1 ? m->value1 : "-", m->value2 ? m->value2 : "-");
	}
	for (i = 0; i < diff->sms_size; i++) {
		const CyberiadaSMDiff* sm = diff->sms + i;
		if (!sm->flags) continue;
		print_diff_line("sm", sm->sm1 ? sm->sm1->nodes->id : NULL, sm->sm2 ? sm->sm2->nodes->id : NULL, sm->flags);
		for (j = 0; j < sm->nodes_size; j++) {
			const CyberiadaNodeDiff* n = sm->nodes + j;
			if (n->flags) {
				print_diff_line(" node", n->n1 ? n->n1->id : NULL, n->n2 ? n->n2->id : NULL, n->flags);
			}
		}
		for (j = 0; j < sm->edges_size; j++) {
			const CyberiadaEdgeDiff* e = sm->edges + j;
			if (e->flags) {
				print_diff_line(" edge", e->e1 ? e->e1->id : NULL, e->e2 ? e->e2->id : NULL, e->flags);
			}
		}
	}
}

static int print_findings(const CyberiadaDocument* doc)
{
	CyberiadaSMFinding *findings = NULL, *f;
	int res = cyberiada_check_sm_document(doc, &findings);

	for (f = findings; f; f = f->next) {
		printf("%s %s %s\n", f->clause, f->element_id, f->message);
	}
	cyberiada_destroy_sm_findings(findings);
	return res;
}

#ifdef _WIN32
/* The arguments in UTF-8, the file names of the library: the narrow argv of Windows is in
   the ANSI code page. They live as long as the program; NULL keeps the narrow argv. */
static char** utf8_arguments(int* argc)
{
	int count, i, j, size;
	char** args;
	wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);

	if (!wide) {
		return NULL;
	}
	args = (char**)calloc((size_t)count + 1, sizeof(char*));
	for (i = 0; args && i < count; i++) {
		size = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
		args[i] = size > 0 ? (char*)malloc((size_t)size) : NULL;
		if (!args[i] || WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, args[i], size, NULL, NULL) <= 0) {
			for (j = 0; j <= i; j++) {
				free(args[j]);
			}
			free(args);
			args = NULL;
		}
	}
	LocalFree(wide);
	if (args) {
		*argc = count;
	}
	return args;
}
#endif

int main(int argc, char** argv)
{
	int command = 0;
	int flags = CYBERIADA_FLAG_ARCHITECTURE; /* the tool reads the architectures too */
    const char *source_filename, *dest_filename;
	int silent = 0, require_initial = 0, ignore_comments = 1, reconstruct = 0, reconstruct_sm = 0, skip = 0,
		skip_empty = 0, simplify = 0, skip_meta = 0, strict = 0;
	CyberiadaXMLFormat source_format, dest_format;
	CyberiadaDocument doc;
	size_t i;

	int res = CYBERIADA_NO_ERROR;
#ifdef _WIN32
	char** utf8_argv = utf8_arguments(&argc);
	if (utf8_argv) {
		argv = utf8_argv;
	}
#endif

	if (argc < 3) {
		print_usage(argv[0]);
		return 1;
	}

	command = parse_arguments(argc, argv);
	if (!command) {
		print_usage(argv[0]);
		return 1;
	}
    source_filename = parameters[CMD_PARAM_INDEX_GRAPH].arg_value;
    dest_filename = parameters[CMD_PARAM_INDEX_GRAPH2].arg_value;
	source_format = parameters[CMD_PARAM_INDEX_FROM_TYPE].arg_format;
	dest_format = parameters[CMD_PARAM_INDEX_TO_TYPE].arg_format;
	silent = parameters[CMD_PARAM_INDEX_SILENT].present;
	skip = parameters[CMD_PARAM_INDEX_SKIP_GEOM].present;
	skip_empty = parameters[CMD_PARAM_INDEX_SKIP_EMPTY].present;
	reconstruct_sm = parameters[CMD_PARAM_INDEX_RECONSTR_SM].present;
	reconstruct = parameters[CMD_PARAM_INDEX_RECONSTR].present | reconstruct_sm;
	simplify = parameters[CMD_PARAM_INDEX_SIMPLIFY_ID].present;
	skip_meta = parameters[CMD_PARAM_INDEX_SKIP_META].present;
	strict = parameters[CMD_PARAM_INDEX_STRICT].present;
	require_initial = 0;
	ignore_comments = 1;

	if (command == CMD_LISTING) {
		res = print_listing(source_filename, source_format);
		cyberiada_cleanup_library();
		return res;
	}

	cyberiada_init_sm_document(&doc);

	if (reconstruct) {
		flags |= CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY;
		if (reconstruct_sm) {
			flags |= CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY;
		}
	}

	if (skip) {
		flags |= CYBERIADA_FLAG_SKIP_GEOMETRY;
	}
	if (skip_empty) {
		flags |= CYBERIADA_FLAG_SKIP_EMPTY_BEHAVIOR;
	}
	if (simplify) {
		flags |= CYBERIADA_FLAG_SIMPLIFY_IDS;
	}
	if (skip_meta) {
		flags |= CYBERIADA_FLAG_SKIP_META;
	}
	if (strict) {
		flags |= CYBERIADA_FLAG_STRICT;
	}
	
	if ((res = cyberiada_read_sm_document(&doc, source_filename, source_format, flags)) != CYBERIADA_NO_ERROR) {
		fprintf(stderr, "Error while reading %s file: %s (%d)\n",
				source_filename, cyberiada_error_str(res), res);
		cyberiada_cleanup_sm_document(&doc);
	cyberiada_cleanup_library();
		return 2;
	}

	if (command == CMD_PRINT && !silent) {
		cyberiada_print_sm_document(&doc);
	} else if (command == CMD_CHECK) {
		res = print_findings(&doc);
		if (res == CYBERIADA_NO_ERROR || res == CYBERIADA_CONSTRAINT_ERROR) {
			cyberiada_cleanup_sm_document(&doc);
			return res == CYBERIADA_NO_ERROR ? 0 : 1;
		}
	} else if (command == CMD_TEXT) {
		char* text = NULL;
		size_t text_size = 0;
		res = cyberiada_encode_text(&doc, skip_meta ? CYBERIADA_FLAG_SKIP_META : CYBERIADA_FLAG_NO,
									&text, &text_size);
		if (res == CYBERIADA_NO_ERROR) {
			fwrite(text, 1, text_size, stdout);
			free(text);
		} else {
			fprintf(stderr, "Error while writing the text of %s: %s (%d)\n",
					source_filename, cyberiada_error_str(res), res);
		}
		cyberiada_cleanup_sm_document(&doc);
		return res == CYBERIADA_NO_ERROR ? 0 : 3;
	} else if (command == CMD_CONVERT) {
		if ((res = cyberiada_write_sm_document(&doc, dest_filename, dest_format, CYBERIADA_FLAG_NO)) != CYBERIADA_NO_ERROR) {
			fprintf(stderr, "Error while writing %s file: %s (%d)\n",
					dest_filename, cyberiada_error_str(res), res);
			return 3;
		}
	} else if (command == CMD_DIFF) {
		CyberiadaDocument doc2;
		CyberiadaDocumentDiff diff;
		CyberiadaDiffOptions options;

		cyberiada_init_sm_document(&doc2);
		if ((res = cyberiada_read_sm_document(&doc2, dest_filename, dest_format, flags)) != CYBERIADA_NO_ERROR) {
			fprintf(stderr, "Error while reading %s file: %s (%d)\n",
					dest_filename, cyberiada_error_str(res), res);
			cyberiada_cleanup_sm_document(&doc);
			cyberiada_cleanup_sm_document(&doc2);
			return 5;
		}

		cyberiada_default_diff_options(&options);
		if (parameters[CMD_PARAM_INDEX_NO_COMMENTS].present) {
			options.flags |= CYBERIADA_DIFF_OPTION_IGNORE_COMMENTS;
		}
		if (parameters[CMD_PARAM_INDEX_GEOMETRY].present) {
			options.flags |= CYBERIADA_DIFF_OPTION_GEOMETRY;
		}
		res = cyberiada_diff_documents(&doc, &doc2, &options, &diff);
		if (res == CYBERIADA_NO_ERROR) {
			int differ = diff.flags != 0;
			if (!silent) {
				print_document_diff(&diff);
			}
			cyberiada_cleanup_document_diff(&diff);
			cyberiada_cleanup_sm_document(&doc2);
			cyberiada_cleanup_sm_document(&doc);
			return differ ? 1 : 0;
		}
		fprintf(stderr, "Error while comparing the documents: %s (%d)\n", cyberiada_error_str(res), res);
		cyberiada_cleanup_sm_document(&doc2);
	} else if (command == CMD_ISOMORPH) {
		CyberiadaDocument doc2;
		CyberiadaIsomorphismResult iso;
		
		if (!doc.state_machines || doc.state_machines->next) {
			fprintf(stderr, "The graph %s should contain a single state machine\n", source_filename);

			cyberiada_cleanup_sm_document(&doc);

			return 4;
		}
		
		cyberiada_init_sm_document(&doc2);

		if (require_initial) {
			flags |= CYBERIADA_FLAG_CHECK_INITIAL;
		}
		
		if ((res = cyberiada_read_sm_document(&doc2, dest_filename, dest_format, flags)) != CYBERIADA_NO_ERROR) {
			fprintf(stderr, "Error while reading %s file: %s (%d)\n",
					dest_filename, cyberiada_error_str(res), res);

			cyberiada_cleanup_sm_document(&doc);
			cyberiada_cleanup_sm_document(&doc2);

			return 5;
		}

		if (!doc2.state_machines || doc2.state_machines->next) {
			fprintf(stderr, "The graph %s should contain a single state machine\n", dest_filename);

			cyberiada_cleanup_sm_document(&doc);
			cyberiada_cleanup_sm_document(&doc2);

			return 6;
		}


		/* ignore comments and do not require the initial state on the top level */
		res = cyberiada_check_sm_isomorphism(doc.state_machines, doc2.state_machines,
											 ignore_comments, require_initial, &iso);

		if (res == CYBERIADA_NO_ERROR) {
			if (!silent) {
				printf("Graph comparison result (%d): ", iso.flags);
				if (iso.flags == CYBERIADA_ISOMORPH_FLAG_IDENTICAL) {
					printf("the SM graphs are identical");
				} else if (iso.flags == CYBERIADA_ISOMORPH_FLAG_EQUAL) {
					printf("the SM graphs are equal");
				} else if (iso.flags == CYBERIADA_ISOMORPH_FLAG_ISOMORPHIC) {
					printf("the SM graphs are isomorphic");			
				} else {
					printf("the SM graphs are not isomorphic - ");
					if (iso.flags & CYBERIADA_ISOMORPH_FLAG_DIFF_STATES) {
						printf("have different states, ");
					}
					if (iso.flags & CYBERIADA_ISOMORPH_FLAG_DIFF_INITIAL) {
						printf("have different initial pseudostates, ");
					}
					if (iso.flags & CYBERIADA_ISOMORPH_FLAG_DIFF_EDGES) {
						printf("have different edges");
					}
				}
				printf("\n");
				if (iso.new_initial) {
					printf("\nNew initial pseudostate: ");
					cyberiada_print_node(iso.new_initial, 0);
				}
				if (iso.diff_nodes_size > 0) {
					printf("\nThere are %zu different nodes in the second graph:\n", iso.diff_nodes_size);
					if (iso.diff_nodes_flags) {
						for (i = 0; i < iso.diff_nodes_size; i++) {
							size_t flag = iso.diff_nodes_flags[i];
							printf(" %zu. ", i + 1);
							if (flag & CYBERIADA_NODE_DIFF_ID) {
								printf("id ");
							}
							if (flag & CYBERIADA_NODE_DIFF_TYPE) {
								printf("type ");
							}
							if (flag & CYBERIADA_NODE_DIFF_TITLE) {
								printf("title ");
							}
							if (flag & CYBERIADA_NODE_DIFF_ACTIONS) {
								printf("actions ");
							}
							if (flag & CYBERIADA_NODE_DIFF_SM_LINK) {
								printf("SM-links ");
							}
							if (flag & CYBERIADA_NODE_DIFF_CHILDREN) {
								printf("children ");
							}
							if (flag & CYBERIADA_NODE_DIFF_EDGES) {
								printf("edges ");
							}
							printf("\n");
						}
					}
					if (iso.diff_nodes) {
						printf("\n The different nodes:\n");
						for (i = 0; i < iso.diff_nodes_size; i++) {
							printf(" %zu sm1:\n", i + 1);
							cyberiada_print_node(iso.diff_nodes[i].n1, 1);
							printf(" %zu sm2:\n", i + 1);
							cyberiada_print_node(iso.diff_nodes[i].n2, 1);
						}
					}
				}
				if (iso.new_nodes_size > 0 && iso.new_nodes) {
					printf("\nThe new nodes added in the second graph:\n");
					for (i = 0; i < iso.new_nodes_size; i++) {
						cyberiada_print_node(iso.new_nodes[i], 0);
					}
				}
				if (iso.missing_nodes_size > 0 && iso.missing_nodes) {
					printf("\nThe nodes of the first graph missing in the second graph:\n");
					for (i = 0; i < iso.missing_nodes_size; i++) {
						cyberiada_print_node(iso.missing_nodes[i], 0);
					}
				}
				if (iso.diff_edges_size > 0) {
					printf("\nThere are %zu different edges in the second graph:\n", iso.diff_edges_size);
					if (iso.diff_edges_flags) {
						for (i = 0; i < iso.diff_edges_size; i++) {
							size_t flag = iso.diff_edges_flags[i];
							printf(" %zu. ", i + 1);
							if (flag & CYBERIADA_EDGE_DIFF_ID) {
								printf("id ");
							}
							if (flag & CYBERIADA_EDGE_DIFF_ACTION) {
								printf("action ");
							}
							printf("\n");
						}
					}
					if (iso.diff_edges) {
						printf("\n The different edges (version from the second graph):\n");
						for (i = 0; i < iso.diff_edges_size; i++) {
							printf(" %zu sm1: ", i + 1);
							cyberiada_print_edge(iso.diff_edges[i].e1);
							printf(" %zu sm2: ", i + 1);
							cyberiada_print_edge(iso.diff_edges[i].e2);
						}
					}
				}
				if (iso.new_edges_size > 0 && iso.new_edges) {
					printf("\nThe new edges added in the second graph:\n");
					for (i = 0; i < iso.new_edges_size; i++) {
						cyberiada_print_edge(iso.new_edges[i]);
					}
				}
				if (iso.missing_edges_size > 0 && iso.missing_edges) {
					printf("\nThe edges of the first graph missing in the second graph:\n");
					for (i = 0; i < iso.missing_edges_size; i++) {
						cyberiada_print_edge(iso.missing_edges[i]);
					}
				}
			}
		} else {
			fprintf(stderr, "Error while comparing graphs: %s (%d)\n", cyberiada_error_str(res), res);			
		}

		cyberiada_cleanup_isomorphism_result(&iso);

		cyberiada_cleanup_sm_document(&doc2);
	}

	cyberiada_cleanup_sm_document(&doc);

	if (res == CYBERIADA_NO_ERROR) {
		return 0;
	} else {
		return 7;
	}
}
