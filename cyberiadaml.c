/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The C library implementation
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

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <libxml/encoding.h>
#include <libxml/xmlwriter.h>
#include <stddef.h>

#include "cyberiadaml.h"
#include "cyb_actions.h"
#include "cyb_arch.h"
#include "cyb_error.h"
#include "cyb_file.h"
#include "cyb_graph.h"
#include "cyb_graph_recon.h"
#include "cyb_meta.h"
#include "cyb_fa.h"
#include "cyb_node_stack.h"
#include "cyb_regexps.h"
#include "cyb_string.h"
#include "cyb_types.h"
#include "geometry.h"
#include "utf8enc.h"

/* -----------------------------------------------------------------------------
 * Cyberiada parser constants 
 * ----------------------------------------------------------------------------- */

/* Core GraphML constants */

#define GRAPHML_XML_ENCODING                     "utf-8"
#define GRAPHML_NAMESPACE_URI 				     "http://graphml.graphdrawing.org/xmlns"
#define GRAPHML_GRAPHML_ELEMENT				     "graphml"
#define GRAPHML_GRAPH_ELEMENT				     "graph"
#define GRAPHML_NODE_ELEMENT				     "node"
#define GRAPHML_EDGE_ELEMENT				     "edge"
#define GRAPHML_DATA_ELEMENT				     "data"
#define GRAPHML_KEY_ELEMENT					     "key"
#define GRAPHML_PORT_ELEMENT                     "port"
#define GRAPHML_POINT_ELEMENT					 "point"
#define GRAPHML_RECT_ELEMENT					 "rect"
#define GRAPHML_ID_ATTRIBUTE				     "id"
#define GRAPHML_KEY_ATTRIBUTE				     "key"
#define GRAPHML_FOR_ATTRIBUTE				     "for"
#define GRAPHML_NAME_ATTRIBUTE				     "name"
#define GRAPHML_ATTR_NAME_ATTRIBUTE		     "attr.name"
#define GRAPHML_EDGEDEFAULT_ATTRIBUTE            "edgedefault"
#define GRAPHML_ATTR_NAME_ATTRIBUTE			     "attr.name"
#define GRAPHML_ATTR_TYPE_ATTRIBUTE			     "attr.type"
#define GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE      "directed"
#define GRAPHML_SOURCE_ATTRIBUTE			     "source"
#define GRAPHML_TARGET_ATTRIBUTE			     "target"

/* Common GraphML constants */

#define GRAPHML_GEOM_X_ATTRIBUTE			     "x"
#define GRAPHML_GEOM_Y_ATTRIBUTE			     "y"
#define GRAPHML_GEOM_WIDTH_ATTRIBUTE		     "width"
#define GRAPHML_GEOM_HEIGHT_ATTRIBUTE		     "height"

/* Cyberiada-GraphML format constants */

#define GRAPHML_CYB_GRAPH_VERTEX_INITIAL         "initial"
#define GRAPHML_CYB_GRAPH_VERTEX_FINAL           "final"
#define GRAPHML_CYB_GRAPH_VERTEX_CHOICE          "choice"
#define GRAPHML_CYB_GRAPH_VERTEX_TERMINATE       "terminate"
#define GRAPHML_CYB_GRAPH_VERTEX_SHALLOW_HISTORY "shallowHistory"
#define GRAPHML_CYB_GRAPH_VERTEX_DEEP_HISTORY    "deepHistory"
#define GRAPHML_CYB_GRAPH_VERTEX_ENTRY_POINT     "entryPoint"
#define GRAPHML_CYB_GRAPH_VERTEX_EXIT_POINT      "exitPoint"
#define GRAPHML_CYB_GRAPH_VERTEX_FORK            "fork"
#define GRAPHML_CYB_GRAPH_VERTEX_JOIN            "join"
#define GRAPHML_CYB_GRAPH_VERTEX_PORT            "port"
#define GRAPHML_CYB_GRAPH_VERTEX_JUNCTION        "junction"

#define GRAPHML_CYB_COMMENT_FORMAL               "formal"
#define GRAPHML_CYB_COMMENT_INFORMAL             "informal"
#define GRAPHML_CYB_ELSE_GUARD                   "else"

/* YED format constants */

#define GRAPHML_NAMESPACE_URI_YED			     "http://www.yworks.com/xml/graphml"
#define GRAPHML_BERLOGA_SCHEMENAME_ATTR 	     "SchemeName"
#define GRAPHML_YED_YFILES_TYPE_ATTR             "yfiles.type"
#define GRAPHML_YED_GEOMETRYNODE			     "Geometry"
#define GRAPHML_YED_BORDERSTYLENODE			     "BorderStyle"
#define GRAPHML_YED_LINESTYLENODE			     "LineStyle"
#define GRAPHML_YED_FILLNODE			         "Fill"
#define GRAPHML_YED_PATHNODE				     "Path"
#define GRAPHML_YED_POINTNODE				     "Point"
#define GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE	     "sx"
#define GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE	     "sy"
#define GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE	     "tx"
#define GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE	     "ty"
#define GRAPHML_YED_COMMENTNODE				     "UMLNoteNode"
#define GRAPHML_YED_GROUPNODE				     "GroupNode"
#define GRAPHML_YED_GENERICNODE				     "GenericNode"
#define GRAPHML_YED_LABELNODE				     "NodeLabel"
#define GRAPHML_YED_NODE_CONFIG_ATTRIBUTE	     "configuration"
#define GRAPHML_YED_NODE_CONFIG_START		     "com.yworks.bpmn.Event"
#define GRAPHML_YED_NODE_CONFIG_START2		     "com.yworks.bpmn.Event.withShadow"
#define GRAPHML_YED_NODE_CONFIG_CHOICE		     "com.yworks.bpmn.Gateway"
#define GRAPHML_YED_NODE_CONFIG_CHOICE2		     "com.yworks.bpmn.Gateway.withShadow"
#define GRAPHML_YED_NODE_CONFIG_STATE		     "com.yworks.entityRelationship.big_entity"
#define GRAPHML_YED_STYLEPROPNODE			     "StyleProperties"
#define GRAPHML_YED_PROPNODE				     "Property"
#define GRAPHML_YED_PROP_VALUE_ATTRIBUTE	     "value"
#define GRAPHML_YED_PROP_VALUE_START		     "EVENT_CHARACTERISTIC_START"
#define GRAPHML_YED_PROP_VALUE_END               "EVENT_CHARACTERISTIC_END"
#define GRAPHML_YED_PROP_VALUE_GATEWAY           "GATEWAY_TYPE_PLAIN"
#define GRAPHML_YED_PROP_CLASS_EVENT             "com.yworks.yfiles.bpmn.view.EventCharEnum"
#define GRAPHML_YED_PROP_NAME_EVENT              "com.yworks.bpmn.characteristic"
#define GRAPHML_YED_PROP_CLASS_TYPE              "com.yworks.yfiles.bpmn.view.BPMNTypeEnum"
#define GRAPHML_YED_PROP_NAME_TYPE               "com.yworks.bpmn.type"
#define GRAPHML_YED_EDGELABEL				     "EdgeLabel"
#define GRAPHML_YED_POLYLINEEDGE                 "PolyLineEdge"

/* HSM format / standard constants */

#define CYBERIADA_FORMAT_CYBERIADAML             "Cyberiada-GraphML-1.0"       /* standard 1.0 compatible         */
#define CYBERIADA_FORMAT_BERLOGA                 "yEd Berloga"                 /* hacked version of AD ver. <1.6  */
#define CYBERIADA_FORMAT_OSTRANNA                "yEd Ostranna"                /* default yEd-based versions      */
#define CYBERIADA_FORMAT_BERLOGA_16              "yEd Berloga-1.6"             /* hacked version of AD ver. >=1.6 */
#define CYBERIADA_FORMAT_ARENA                   "Cyberiada-GraphML-Arena"     /* broken version of AD: Arena     */ 
#define CYBERIADA_FORMAT_LAPKI                   "Cyberiada-GraphML-Lapki"     /* Lapki IDE / cyberiadaml-js      */
#define CYBERIADA_META_LAPKI_VISUAL              "lapkiVisual"                 /* the Lapki IDE meta parameter    */
#define CYBERIADA_LAPKI_KEY_PREFIX               "dLapki"                      /* the Lapki IDE private keys      */
#define CYBERIADA_FORMAT_NO_VERSION              "Cyberiada-GraphML"           /* the Lapki IDE format label      */
#define CYBERIADA_COMPONENT_ID_PARAM             "id/"                         /* the Lapki component id          */

/* CybediadaML metadata constants */

#define YED_CORE_META                            "coreMeta"

/* Misc. constants */

#define PSEUDO_NODE_SIZE					     20
#define DEFAULT_NODE_SIZE                        100
#define EMPTY_TITLE                              EMPTY_LINE

/* Types & macros for XML/GraphML processing */

#define INDENT_STR      "  "
#define XML_WRITE_OPEN_E(w, e)                         if ((res = xmlTextWriterStartElement(w, (const xmlChar *)e)) < 0) {	\
		                                                   fprintf(stderr, "xml open element error %d at %s:%d", res, __FILE__, __LINE__); \
												           return CYBERIADA_XML_ERROR; \
                                                       }
#define XML_WRITE_OPEN_E_I(w, e, indent)               xmlTextWriterWriteRaw(w, (const xmlChar *)"\n"); \
                                                       for (int _i = 0; _i < indent; _i++) { \
                                                           xmlTextWriterWriteRaw(w, (const xmlChar *)INDENT_STR); \
                                                       } \
                                                       if ((res = xmlTextWriterStartElement(w, (const xmlChar *)e)) < 0) {	\
		                                                   fprintf(stderr, "xml open element error %d at %s:%d", res, __FILE__, __LINE__); \
												           return CYBERIADA_XML_ERROR; \
                                                       }
#define XML_WRITE_OPEN_E_NS_I(w, e, ns, indent)        xmlTextWriterWriteRaw(w, (const xmlChar *)"\n"); \
                                                       for (int _i = 0; _i < indent; _i++) { \
                                                           xmlTextWriterWriteRaw(w, (const xmlChar *)INDENT_STR); \
                                                       } \
                                                       if ((res = xmlTextWriterStartElementNS(w, (const xmlChar *)ns, \
																							  (const xmlChar *)e, NULL)) < 0) { \
		                                                   fprintf(stderr, "xml open element error %d at %s:%d", res, __FILE__, __LINE__); \
														   return CYBERIADA_XML_ERROR; \
													   }

#define XML_WRITE_ATTR(w, a, v)                        if ((res = xmlTextWriterWriteAttribute(w, (const xmlChar *)a, \
																							  (const xmlChar *)v)) < 0) { \
		                                                   fprintf(stderr, "xml attribute error %d at %s:%d", res, __FILE__, __LINE__); \
														   return CYBERIADA_XML_ERROR; \
	                                                   }

#define XML_WRITE_TEXT(w, txt)                         if ((res = xmlTextWriterWriteString(w, (const xmlChar *)txt)) < 0) { \
		                                                   fprintf(stderr, "xml text error %d at %s:%d", res, __FILE__, __LINE__); \
												           return CYBERIADA_XML_ERROR; \
                                                       }

#define XML_WRITE_CLOSE_E(w)                           if ((res = xmlTextWriterEndElement(w)) < 0) { \
		                                                   fprintf(stderr, "xml close element error %d at %s:%d", res, __FILE__, __LINE__); \
												           return CYBERIADA_XML_ERROR; \
                                                       }
#define XML_WRITE_CLOSE_E_I(w, indent)                 xmlTextWriterWriteRaw(w, (const xmlChar *)"\n"); \
                                                       for (int _i = 0; _i < indent; _i++) { \
                                                           xmlTextWriterWriteRaw(w, (const xmlChar *)INDENT_STR); \
                                                       } \
                                                       if ((res = xmlTextWriterEndElement(w)) < 0) { \
		                                                   fprintf(stderr, "xml close element error %d at %s:%d", res, __FILE__, __LINE__); \
												           return CYBERIADA_XML_ERROR; \
                                                       }
# define XML_READMEMORY_BASENAME                       "noname.xml"

typedef struct {
	const char* attr_id;
	const char* attr_for;
	const char* attr_name;
	const char* attr_type;
	const char* extra;
	char  standard;
} GraphMLKey;

#define GRAPHML_CYB_KEY_FORMAT                  "gFormat"
#define GRAPHML_CYB_KEY_NAME				    "dName"
#define GRAPHML_CYB_KEY_STATE_MACHINE		    "dStateMachine"
#define GRAPHML_CYB_KEY_SUBMACHINE              "dSubmachineState"
#define GRAPHML_CYB_KEY_REGION                  "dRegion"
#define GRAPHML_CYB_KEY_DATA				    "dData"
#define GRAPHML_CYB_KEY_COMMENT                 "dNote"
#define GRAPHML_CYB_KEY_COMMENT_SUBJECT         "dPivot"
#define GRAPHML_CYB_KEY_COMMENT_CHUNK           "dChunk"
#define GRAPHML_CYB_KEY_GEOMETRY			    "dGeometry"
#define GRAPHML_CYB_KEY_SOURCE_POINT            "dSourcePoint"
#define GRAPHML_CYB_KEY_TARGET_POINT            "dTargetPoint"
#define GRAPHML_CYB_KEY_LABEL_GEOMETRY          "dLabelGeometry"
#define GRAPHML_CYB_KEY_VERTEX			        "dVertex"
#define GRAPHML_CYB_KEY_FORMAL_NAME				"dFormalName"
#define GRAPHML_CYB_KEY_MARKUP                  "dMarkup"
#define GRAPHML_CYB_KEY_COLLAPSED			    "dCollapsed"
#define GRAPHML_CYB_KEY_COLOR			        "dColor"
/* Compatibility (because of some lazy programmers */
#define GRAPHML_CYB_KEY_ARENA_REFERENCE_ID      "referenceGraphID"

#define GRAPHML_CYB_KEY_FORMAT_NAME				"format"
#define GRAPHML_CYB_KEY_NAME_NAME				"name"
#define GRAPHML_CYB_KEY_STATE_MACHINE_NAME		"stateMachine"
#define GRAPHML_CYB_KEY_REGION_NAME		        "region"
#define GRAPHML_CYB_KEY_SUBMACHINE_NAME         "submachineState"
#define GRAPHML_CYB_KEY_DATA_NAME				"data"
#define GRAPHML_CYB_KEY_COMMENT_NAME            "note"
#define GRAPHML_CYB_KEY_COMMENT_SUBJECT_NAME    "pivot"
#define GRAPHML_CYB_KEY_COMMENT_CHUNK_NAME      "chunk"
#define GRAPHML_CYB_KEY_GEOMETRY_NAME			"geometry"
#define GRAPHML_CYB_KEY_SOURCE_POINT_NAME       "sourcePoint"
#define GRAPHML_CYB_KEY_TARGET_POINT_NAME       "targetPoint"
#define GRAPHML_CYB_KEY_LABEL_GEOMETRY_NAME     "labelGeometry"
#define GRAPHML_CYB_KEY_VERTEX_NAME			    "vertex"
#define GRAPHML_CYB_KEY_FORMAL_NAME_NAME		"formalName"
#define GRAPHML_CYB_KEY_MARKUP_NAME             "markup"
#define GRAPHML_CYB_KEY_COLLAPSED_NAME          "collapsed"
#define GRAPHML_CYB_KEY_COLOR_NAME			    "color"
#define GRAPHML_CYB_KEY_ARENA_REFERENCE_ID_NAME "referenceGraphID"

static const GraphMLKey cyberiada_graphml_keys[] = {
	{ GRAPHML_CYB_KEY_FORMAT,            GRAPHML_GRAPHML_ELEMENT, GRAPHML_CYB_KEY_FORMAT_NAME,            "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_NAME,              GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_NAME_NAME,              "string", NULL, 1 },	
	{ GRAPHML_CYB_KEY_NAME,              GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_NAME_NAME,              "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_STATE_MACHINE,     GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_STATE_MACHINE_NAME,     "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_REGION,            GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_REGION_NAME,            "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_SUBMACHINE,        GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_SUBMACHINE_NAME,        "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_GEOMETRY,          GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_GEOMETRY_NAME,          NULL,     NULL, 1 },
    { GRAPHML_CYB_KEY_GEOMETRY,          GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_GEOMETRY_NAME,          NULL,     NULL, 1 },
	{ GRAPHML_CYB_KEY_GEOMETRY,          GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_GEOMETRY_NAME,          NULL,     NULL, 1 },
	{ GRAPHML_CYB_KEY_SOURCE_POINT,      GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_SOURCE_POINT_NAME,      NULL,     NULL, 1 },
	{ GRAPHML_CYB_KEY_TARGET_POINT,      GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_TARGET_POINT_NAME,      NULL,     NULL, 1 },
	{ GRAPHML_CYB_KEY_LABEL_GEOMETRY,    GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_LABEL_GEOMETRY_NAME,    NULL,     NULL, 1 },
	{ GRAPHML_CYB_KEY_COMMENT,           GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_COMMENT_NAME,           "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_VERTEX,            GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_VERTEX_NAME,            "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_DATA,              GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_DATA_NAME,              "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_DATA,              GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_DATA_NAME,              "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_COMMENT_SUBJECT,   GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_COMMENT_SUBJECT_NAME,   "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_COMMENT_CHUNK,     GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_COMMENT_CHUNK_NAME,     "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_COLLAPSED,         GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_COLLAPSED_NAME,         "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_MARKUP,            GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_MARKUP_NAME,            "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_COLOR,             GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_COLOR_NAME,             "string", NULL, 1 },	  
	{ GRAPHML_CYB_KEY_COLOR,             GRAPHML_EDGE_ELEMENT,    GRAPHML_CYB_KEY_COLOR_NAME,             "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_FORMAL_NAME,       GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_FORMAL_NAME_NAME,       "string", NULL, 1 },	
	{ GRAPHML_CYB_KEY_FORMAL_NAME,       GRAPHML_NODE_ELEMENT,    GRAPHML_CYB_KEY_FORMAL_NAME_NAME,       "string", NULL, 1 },
	{ GRAPHML_CYB_KEY_ARENA_REFERENCE_ID,GRAPHML_GRAPH_ELEMENT,   GRAPHML_CYB_KEY_ARENA_REFERENCE_ID_NAME,"string", NULL, 0 }
};
static const size_t cyberiada_graphml_keys_count = sizeof(cyberiada_graphml_keys) / sizeof(GraphMLKey);

#define GRAPHML_YED_KEY_GRAPH_DESCR     "d0"
#define GRAPHML_YED_KEY_PORT_GRAPHICS   "d1"
#define GRAPHML_YED_KEY_PORT_GEOMETRY   "d2"
#define GRAPHML_YED_KEY_PORT_USER_DATA  "d3"
#define GRAPHML_YED_KEY_NODE_URL        "d4"
#define GRAPHML_YED_KEY_NODE_DESCR      "d5"
#define GRAPHML_YED_KEY_NODE_GRAPHICS   "d6"
#define GRAPHML_YED_KEY_GRAPHML_RES     "d7"
#define GRAPHML_YED_KEY_EDGE_URL        "d8"
#define GRAPHML_YED_KEY_EDGE_DESCR      "d9"
#define GRAPHML_YED_KEY_EDGE_GRAPHICS   "d10"

static const GraphMLKey yed_graphml_keys[] = {
	{ GRAPHML_YED_KEY_GRAPH_DESCR,    GRAPHML_GRAPH_ELEMENT,   "Description", "string", NULL,           1 },
	{ GRAPHML_YED_KEY_PORT_GRAPHICS,  GRAPHML_PORT_ELEMENT,    NULL,          NULL,     "portgraphics", 1 },
	{ GRAPHML_YED_KEY_PORT_GEOMETRY,  GRAPHML_PORT_ELEMENT,    NULL,          NULL,     "portgeometry", 1 },
	{ GRAPHML_YED_KEY_PORT_USER_DATA, GRAPHML_PORT_ELEMENT,    NULL,          NULL,     "portuserdata", 1 },
	{ GRAPHML_YED_KEY_NODE_URL,       GRAPHML_NODE_ELEMENT,    "url",         "string", NULL,           1 },
	{ GRAPHML_YED_KEY_NODE_DESCR,     GRAPHML_NODE_ELEMENT,    "description", "string", NULL,           1 },
	{ GRAPHML_YED_KEY_NODE_GRAPHICS,  GRAPHML_NODE_ELEMENT,    NULL,          NULL,     "nodegraphics", 1 },
	{ GRAPHML_YED_KEY_GRAPHML_RES,    GRAPHML_GRAPHML_ELEMENT, NULL,          NULL,     "resources",    1 },
	{ GRAPHML_YED_KEY_EDGE_URL,       GRAPHML_EDGE_ELEMENT,    "url",         "string", NULL,           1 },
	{ GRAPHML_YED_KEY_EDGE_DESCR,     GRAPHML_EDGE_ELEMENT,    "description", "string", NULL,           1 },
	{ GRAPHML_YED_KEY_EDGE_GRAPHICS,  GRAPHML_EDGE_ELEMENT,    NULL,          NULL,     "edgegraphics", 1 }
};
static const size_t yed_graphml_keys_count = sizeof(yed_graphml_keys) / sizeof(GraphMLKey);

/* The per-document parser context */
typedef struct {
	CyberiadaRegexps* regexps;  /* the action regexps and the dialect flags */
	CyberiadaList*    key_map;  /* the document key ids bound to non-default attributes */
	int               cyb_format; /* the document is in the CyberiadaML format */
	int               strict;     /* check the optional requirements of the standard */
	CyberiadaNode*    data_node;  /* the node whose data keys are being read */
	size_t            data_keys;  /* the data keys of the node read so far */
	CyberiadaList*    unmarked_regions; /* the region nodes read without the dRegion key */
	CyberiadaList*    dropped_nodes;    /* the repeated meta nodes dropped in the non-strict mode */
	int               lapki;            /* a Lapki dialect repair was applied */
	int               arch;             /* the document is an architecture (EXT-ARCH) */
	CyberiadaList*    arch_graphs;      /* the elements and levels with a nested graph read */
} CyberiadaParserContext; 

/* -----------------------------------------------------------------------------
 * Graph manipulation functions
 * ----------------------------------------------------------------------------- */

typedef int (*CyberiadaGraphHandler)(CyberiadaNode* node,
									 CyberiadaNode* parent);

static int cyberiada_process_graph(CyberiadaNode* root,
								   CyberiadaNode* parent,
								   CyberiadaGraphHandler handler)
{
	int res;
	CyberiadaNode *node;
	for (node = root; node; node = node->next) {
		if ((res = handler(node, parent)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (node->children) {
			if ((res = cyberiada_process_graph(node->children,
											   node, handler)) != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML XML processor state machine types
 * ----------------------------------------------------------------------------- */

typedef enum {
	/* Common states */
	gpsInit = 0,
	gpsGraph,
	gpsNode,
	gpsEdge,
	/* CyberiadaML format states */
	gpsNodeGeometry,
	gpsRegion,
	gpsSubmachineGraph,
	gpsEdgeGeometry,
	gpsEdgeSourcePoint,
	gpsEdgeTargetPoint,
	gpsEdgeLabelGeometry,
	/* YED format states */
	gpsNodeTitle,
	gpsNodeAction,
	gpsNodeStart,
	gpsMeta,
	/* Architecture format states: the content of a nested graph */
	gpsArchGraph,
	/* The element skipped with its content */
	gpsSkip,
	/* The invalid states */
	gpsInvalid,
	gpsInvalidMeta,
	gpsInvalidArch
} GraphProcessorState;

/*#ifdef __DEBUG__
static const char* debug_state_names[] = {
	"Init",
	"Graph",
	"Node",
	"Edge",
	
	"NodeGeometry",
	"Region",
	"EdgeGeometry",
	"EdgeSourcePoint",
	"EdgeTargetPoint",
	"EdgeLabelGeometry",

	"NodeTitle",
	"NodeAction",
	"NodeStart",
	"Meta",

	"Invalid",
	"InvalidMeta",
};
#endif*/

/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML XML reader functions
 * ----------------------------------------------------------------------------- */

static int cyberiada_has_attr(xmlNode* node, const char* attrname)
{
	xmlAttr* attribute = node->properties;
	while(attribute) {
		if (strcmp((const char*)attribute->name, attrname) == 0) {
			return CYBERIADA_NO_ERROR;
		}
		attribute = attribute->next;
	}
	return CYBERIADA_NOT_FOUND;
}

static int cyberiada_get_attr_value(char* buffer, size_t buffer_len,
									xmlNode* node, const char* attrname)
{
	xmlAttr* attribute = node->properties;
	while(attribute) {
		if (strcmp((const char*)attribute->name, attrname) == 0) {
			xmlChar* value = xmlNodeListGetString(node->doc, attribute->children, 1);
			if (!value) {
				buffer[0] = 0;
				return CYBERIADA_NO_ERROR;
			}
			strncpy(buffer, (char*)value, buffer_len - 1);
			buffer[buffer_len - 1] = 0;
			xmlFree(value);
			return CYBERIADA_NO_ERROR;
		}
		attribute = attribute->next;
	}
	return CYBERIADA_NOT_FOUND;
}

/* get the element text of arbitrary length; the caller frees the result,
   NULL is returned when the element has no content */
static char* cyberiada_get_element_text(xmlNode* node)
{
	char* result = NULL;
	xmlChar* value = xmlNodeListGetString(node->doc,
										  node->xmlChildrenNode,
										  1);
	if (value) {
		cyberiada_copy_string(&result, NULL, (const char*)value);
		xmlFree(value);
	}
	return result;
}

static int cyberiada_xml_read_coord(xmlNode* xml_node,
									const char* attr_name,
									double* result)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 attr_name) != CYBERIADA_NO_ERROR) {
		return CYBERIADA_BAD_PARAMETER;
	}
	*result = (double)atof(buffer);
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_xml_read_point(xmlNode* xml_node,
									CyberiadaPoint** point)
{
	CyberiadaPoint* p = htree_new_point();
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_X_ATTRIBUTE,
								 &(p->x))) {
		p->x = 0.0;
	}
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_Y_ATTRIBUTE,
								 &(p->y)) != CYBERIADA_NO_ERROR) {
		p->y = 0.0;
	}
	*point = p;
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_xml_read_rect(xmlNode* xml_node,
								   CyberiadaRect** rect)
{
	CyberiadaRect* r = htree_new_rect();
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_X_ATTRIBUTE,
								 &(r->x)) != CYBERIADA_NO_ERROR) {
		r->x = 0.0;
	}
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_Y_ATTRIBUTE,
								 &(r->y)) != CYBERIADA_NO_ERROR) {
		r->y = 0.0;
	}
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_WIDTH_ATTRIBUTE,
								 &(r->width)) != CYBERIADA_NO_ERROR) {
		r->width = 0.0;
	}
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_GEOM_HEIGHT_ATTRIBUTE,
								 &(r->height)) != CYBERIADA_NO_ERROR) {
		r->height = 0.0;
	}
	*rect = r;
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * Common handlers for the GraphML processor 
 * ----------------------------------------------------------------------------- */

static int cyberiada_check_sm_marker(xmlNode* xml_node, CyberiadaParserContext* ctx);
static int cyberiada_check_region_marker(xmlNode* xml_node, CyberiadaParserContext* ctx,
										 CyberiadaNode* first_region, CyberiadaNode* region);

static GraphProcessorState handle_new_graph(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaSM* sm = doc->state_machines;
	CyberiadaNode* parent = node_stack_current_node(stack);
	/* process the top graph element only */
	if(cyberiada_get_attr_value(buffer, buffer_len,
								xml_node,
								GRAPHML_ID_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	/* DEBUG("found graph %s\n", buffer); */
	if (parent == NULL) {
		if (ctx->strict && ctx->cyb_format &&
			cyberiada_check_sm_marker(xml_node, ctx) != CYBERIADA_NO_ERROR) {
			return gpsInvalid;
		}
		while (sm->next) sm = sm->next;
		if (sm->nodes != NULL) {
			sm->next = cyberiada_new_sm();
			sm = sm->next;
		}
		sm->nodes = cyberiada_new_node(buffer);
		sm->nodes->type = cybNodeSM;
		node_stack_set_top_node(stack, sm->nodes);
		return gpsGraph;
	} else if (parent->type == cybNodeSubmachineState) {
		/* the submachine subgraph holds only entry/exit points and carries no
		   keys (8.1.1); the submachine node stays current so the points attach
		   directly to it, and only child nodes are accepted */
		return gpsSubmachineGraph;
	} else {
		/* DEBUG("graph parent %s type %d\n", parent->id, parent->type); */
		if (parent->type != cybNodeSimpleState && parent->type != cybNodeCompositeState) {
			ERROR("Children graph for region is allowed only for states\n");
			return gpsInvalid;
		}
		while (sm->next) sm = sm->next;
		if (!ctx->strict && cyberiada_graph_find_node_by_id(sm->nodes, buffer)) {
			/* Lapki names the region graph after its parent node */
			char base[MAX_STR_LEN - 32];
			unsigned int n = 2;
			snprintf(base, sizeof(base), "%.*s::region", (int)(sizeof(base) - 16), parent->id);
			snprintf(buffer, buffer_len, "%s", base);
			while (cyberiada_graph_find_node_by_id(sm->nodes, buffer)) {
				snprintf(buffer, buffer_len, "%s-%u", base, n++);
			}
			ctx->lapki = 1;
		}
		CyberiadaNode* region_node = cyberiada_new_node(buffer);
		CyberiadaNode* first_region;
		region_node->type = cybNodeRegion;
		region_node->parent = parent;
		first_region = parent->children;
		if (first_region) {
			cyberiada_graph_add_sibling_node(first_region, region_node);
		} else {
			parent->children = region_node;
		}
		if (ctx->strict && ctx->cyb_format) {
			if (cyberiada_check_region_marker(xml_node, ctx, first_region, region_node) != CYBERIADA_NO_ERROR) {
				return gpsInvalid;
			}
			if (first_region && cyberiada_list_find_data(&(ctx->unmarked_regions), first_region)) {
				ERROR("The first region %s of the node %s requires the first %s key\n",
					  first_region->id, parent->id, GRAPHML_CYB_KEY_REGION);
				return gpsInvalid;
			}
		}
		node_stack_set_top_node(stack, region_node);
		parent->type = cybNodeCompositeState;
		/* DEBUG("region node added\n"); */
		return gpsRegion;
	}
}

static GraphProcessorState handle_new_node(xmlNode* xml_node,	
										   CyberiadaDocument* doc,
										   NodeStack** stack,
										   CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */
	(void)ctx; /* unused parameter */

	CyberiadaNode* node;	
	CyberiadaNode* parent;	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ID_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	/* DEBUG("found node %s\n", buffer); */
	parent = node_stack_current_node(stack);
	if (parent == NULL) {
		ERROR("Cannot process new node: current node is invalid\n");
		return gpsInvalid;
	}
	node = cyberiada_new_node(buffer);
	node->parent = parent;
	node_stack_set_top_node(stack, node);
	if (parent->children) {
		cyberiada_graph_add_sibling_node(parent->children, node);
	} else {
		parent->children = node;
	}
	return gpsNode;
}

static GraphProcessorState handle_new_edge(xmlNode* xml_node,
										   CyberiadaDocument* doc,
										   NodeStack** stack,
										   CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	char source_buffer[MAX_STR_LEN];
	size_t source_buffer_len = sizeof(source_buffer);
	char target_buffer[MAX_STR_LEN];
	size_t target_buffer_len = sizeof(target_buffer);
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	if(cyberiada_get_attr_value(source_buffer, source_buffer_len,
								xml_node,
								GRAPHML_SOURCE_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	if(cyberiada_get_attr_value(target_buffer, target_buffer_len,
								xml_node,
								GRAPHML_TARGET_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	if(cyberiada_get_attr_value(buffer, buffer_len,
								xml_node,
								GRAPHML_ID_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		buffer[0] = 0;
	}
	if (ctx->regexps->arena_legacy) {
		/* check if the edge with the same name found */
		unsigned int n = 2;
		if (cyberiada_graph_find_edge_by_id(sm->edges, buffer) != NULL) {
			char buffer2[MAX_STR_LEN - 64];
			snprintf(buffer2, sizeof(buffer2), "%.*s",
					 (int)(sizeof(buffer2) - 1), buffer);
			do {
				snprintf(buffer, MAX_STR_LEN - 20, "%s-%u", buffer2, n);
				n++;
			} while (cyberiada_graph_find_edge_by_id(sm->edges, buffer) != NULL);
		}
	} else if (!ctx->strict && *buffer && cyberiada_graph_find_edge_by_id(sm->edges, buffer) != NULL) {
		/* Lapki repeats edge ids: the later edge gets <id>#N (5.8.1) */
		char base[MAX_STR_LEN - 32];
		unsigned int n = 1;
		snprintf(base, sizeof(base), "%.*s", (int)(sizeof(base) - 1), buffer);
		do {
			snprintf(buffer, buffer_len, "%s#%u", base, n++);
		} while (cyberiada_graph_find_edge_by_id(sm->edges, buffer) != NULL);
		ctx->lapki = 1;
	}
	/*DEBUG("add edge '%s' '%s' -> '%s'\n", buffer, source_buffer, target_buffer);*/
	if (cyberiada_graph_add_edge(sm, buffer, source_buffer, target_buffer, 0) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsEdge;
}

static GraphProcessorState handle_edge_point(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaEdge *current;
	CyberiadaPoint* p;
	CyberiadaPolyline *pl, *last_pl;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (cyberiada_xml_read_point(xml_node, &p) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	pl = htree_new_polyline();
	pl->point.x = p->x;
	pl->point.y = p->y;
	htree_destroy_point(p);
	if (current->geometry_polyline == NULL) {
		current->geometry_polyline = pl;
	} else {
		last_pl = current->geometry_polyline;
		while (last_pl->next) last_pl = last_pl->next;
		last_pl->next = pl;
	}
	return gpsEdgeGeometry;
}

/* -----------------------------------------------------------------------------
 * YED-specific handlers for the GraphML processor 
 * ----------------------------------------------------------------------------- */

static GraphProcessorState handle_new_yed_node(xmlNode* xml_node,	
											   CyberiadaDocument* doc,
											   NodeStack** stack,
											   CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */
	(void)ctx; /* unused parameter */

	CyberiadaNode* node;	
	CyberiadaNode* parent;	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ID_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	/* DEBUG("found node %s\n", buffer); */
	parent = node_stack_current_node(stack);
	if (parent == NULL) {
		ERROR("Cannot process new node: current node is invalid\n");
		return gpsInvalid;
	}
	node = cyberiada_new_node(buffer);
	node->parent = parent;
	node_stack_set_top_node(stack, node);
	if (parent->children) {
		cyberiada_graph_add_sibling_node(parent->children, node);
	} else {
		parent->children = node;
	}
	if (strcmp(buffer, YED_CORE_META) == 0) {
		/* comment node */
		node->type = cybNodeFormalComment;
		cyberiada_copy_string(&(node->title),
							  &(node->title_len), CYBERIADA_META_NODE_TITLE);
		ctx->regexps->berloga_legacy = 16;
		return gpsMeta;
	} else {
		return gpsNode;
	}
}

static GraphProcessorState handle_meta_data(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("no current node\n");
		return gpsInvalid;
	}
	if (current->type != cybNodeFormalComment) {
		ERROR("trying to read meta data for non-comment node\n");
		return gpsInvalid;		
	}
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_KEY_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		ERROR("no data node key attribute\n");
		return gpsInvalid;
	}
	if (strcmp(buffer, GRAPHML_CYB_KEY_DATA) != 0) {
		ERROR("bad metainfo data attribute: %s\n", buffer);
		return gpsInvalid;
	}
		
	if (current->comment_data != NULL) {
		if (current->comment_data->body) {
			ERROR("Trying to set metadata comment %s body twice\n", current->id);
			return gpsInvalid;
		}
	} else {
		current->comment_data = cyberiada_new_comment_data();
	}
	
	{
		char* text = cyberiada_get_element_text(xml_node);
		size_t body_size = strlen(CYBERIADA_META_STANDARD_VERSION) +
			strlen(CYBERIADA_STANDARD_VERSION_CYBERIADAML) +
			(text ? strlen(text) : 0) + 8;
		char* body = (char*)malloc(body_size);
		if (!body) {
			free(text);
			return gpsInvalid;
		}
		snprintf(body, body_size, "%s/ %s\n\n%s",
				 CYBERIADA_META_STANDARD_VERSION,
				 CYBERIADA_STANDARD_VERSION_CYBERIADAML,
				 text ? text : "");
		cyberiada_copy_string(&(current->comment_data->body),
							  &(current->comment_data->body_len), body);
		if (cyberiada_decode_meta(doc, body, ctx->regexps, ctx->strict) != CYBERIADA_NO_ERROR) {
			ERROR("Error while decoding metainfo comment\n");
			free(body);
			free(text);
			return gpsInvalidMeta;
		}
		free(body);
		free(text);
	}
	return gpsGraph;
}

static GraphProcessorState handle_group_node(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	(void)xml_node; /* unused parameter */	
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (!current) {
		ERROR("Current node invalid\n");
		return gpsInvalid;
	}
	if (!current->parent) {
		ERROR("Current node %s has no parent", current->id);
		return gpsInvalid;
	}
	if (current->type != cybNodeRegion) {
		/* DEBUG("group node for simple node\n"); */
		if (current->type != cybNodeSimpleState) {
			ERROR("Current node %s is not a simple node: type %d", current->id, current->type);
			return gpsInvalid;
		}
		current->type = cybNodeCompositeState;
	} else {
		/* DEBUG("group node for region node\n"); */
		if (!current->parent->parent) {
			ERROR("The parent region node %s has no parent", current->parent->id);
			return gpsInvalid;
		}
		current->parent->parent->type = cybNodeCompositeState;
	}
	return gpsNodeGeometry;
}

static GraphProcessorState handle_comment_node(xmlNode* xml_node,
											   CyberiadaDocument* doc,
											   NodeStack** stack,
											   CyberiadaParserContext* ctx)
{
	(void)xml_node; /* unused parameter */	
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("current node invalid\n");
		return gpsInvalid;
	}
	current->type = cybNodeComment;
	/* DEBUG("Set node type comment\n"); */
	/*cyberiada_copy_string(&(current->title), &(current->title_len), COMMENT_TITLE);*/
	return gpsNodeGeometry;
}

static GraphProcessorState handle_generic_node(xmlNode* xml_node,
											   CyberiadaDocument* doc,
											   NodeStack** stack,
											   CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("current node invalid\n");
		return gpsInvalid;
	}
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_YED_NODE_CONFIG_ATTRIBUTE) == CYBERIADA_NO_ERROR &&
		(strcmp(buffer, GRAPHML_YED_NODE_CONFIG_START) == 0 ||
		 strcmp(buffer, GRAPHML_YED_NODE_CONFIG_START2) == 0)) {
		current->type = cybNodeInitial;
		if (current->title != NULL) {
			ERROR("Trying to set start node %s label twice\n", current->id);
			return gpsInvalid;
		}
		cyberiada_copy_string(&(current->title), &(current->title_len), "");
	} else if (cyberiada_get_attr_value(buffer, buffer_len,
										xml_node,
										GRAPHML_YED_NODE_CONFIG_ATTRIBUTE) == CYBERIADA_NO_ERROR &&
			   (strcmp(buffer, GRAPHML_YED_NODE_CONFIG_CHOICE) == 0 ||
				strcmp(buffer, GRAPHML_YED_NODE_CONFIG_CHOICE2) == 0)) {
		/* the yEd gateway node is the choice pseudostate */
		current->type = cybNodeChoice;
	} else {
		current->type = cybNodeSimpleState;
	}
	return gpsNodeGeometry;
}

static GraphProcessorState handle_node_geometry(xmlNode* xml_node,
												CyberiadaDocument* doc,
												NodeStack** stack,
												CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaNodeType type;
	CyberiadaNode* current = node_stack_current_node(stack);
	CyberiadaRect* rect;
	if (current == NULL) {
		ERROR("current node invalid\n");
		return gpsInvalid;
	}
	/* DEBUG("found geometry node\n"); */
	type = current->type;
	if (cyberiada_xml_read_rect(xml_node,
								&rect) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	if (type == cybNodeInitial || type == cybNodeFinal) {
		current->geometry_point = htree_new_point();
		current->geometry_point->x = rect->x + rect->width / 2.0;
		current->geometry_point->y = rect->y + rect->height / 2.0;
		htree_destroy_rect(rect);
		return gpsNodeStart;
	} else {
		if (rect->width == 0.0 && rect->height == 0.0) {
			/* rect with zero width & height is empty actually */
			htree_destroy_rect(rect);
			current->geometry_rect = NULL;
		} else {
			current->geometry_rect = rect;
		}
		if (type == cybNodeComment) {					
			return gpsNodeAction;
		} else {
			return gpsNodeTitle;
		}
	}
}

static GraphProcessorState handle_property(xmlNode* xml_node,
										   CyberiadaDocument* doc,
										   NodeStack** stack,
										   CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_YED_PROP_VALUE_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	if (strcmp(buffer, GRAPHML_YED_PROP_VALUE_START) == 0) {
		return gpsGraph;
	}
	if (strcmp(buffer, GRAPHML_YED_PROP_VALUE_END) == 0) {
		CyberiadaNode* current = node_stack_current_node(stack);
		if (current == NULL) {
			ERROR("current node invalid\n");
			return gpsInvalid;
		}
		current->type = cybNodeFinal;
		return gpsGraph;
	}
	return gpsNodeStart;
}

static GraphProcessorState handle_node_title(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */
	(void)ctx; /* unused parameter */		
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("current node invalid\n");
		return gpsInvalid;
	}
	if (current->title != NULL) {
		ERROR("Trying to set node %s label twice\n", current->id);
		return gpsInvalid;
	}
	{
		char* text = cyberiada_get_element_text(xml_node);
		cyberiada_copy_string(&(current->title), &(current->title_len),
							  text ? text : "");
		free(text);
	}
	cyberiada_string_trim(current->title);
	/* DEBUG("After trim: '%s'\n", current->title); */
	return gpsNodeAction;
}

static GraphProcessorState handle_node_action(xmlNode* xml_node,
											  CyberiadaDocument* doc,
											  NodeStack** stack,
											  CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("current node invalid\n");
		return gpsInvalid;
	}
	if (current->actions != NULL) {
		ERROR("Trying to set node %s actions twice\n", current->id);
		return gpsInvalid;
	}
	{
		char* text = cyberiada_get_element_text(xml_node);
		const char* value = text ? text : "";
		if (current->type == cybNodeComment) {
			if (current->comment_data != NULL) {
				if (current->comment_data->body) {
					ERROR("Trying to set node %s body twice\n", current->id);
					free(text);
					return gpsInvalid;
				}
			} else {
				current->comment_data = cyberiada_new_comment_data();
			}
			cyberiada_copy_string(&(current->comment_data->body),
								  &(current->comment_data->body_len), value);
		} else {
			if (cyberiada_decode_state_actions_yed(value, &(current->actions), ctx->regexps) != CYBERIADA_NO_ERROR) {
				ERROR("cannot decode yed node action\n");
				free(text);
				return gpsInvalid;
			}
		}
		free(text);
	}
	return gpsGraph;
}

static GraphProcessorState handle_edge_geometry(xmlNode* xml_node,
												CyberiadaDocument* doc,
												NodeStack** stack,
												CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	current->geometry_source_point = htree_new_point();
	current->geometry_target_point = htree_new_point();
	if (cyberiada_xml_read_coord(xml_node,
								 GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE,
								 &(current->geometry_source_point->x)) != CYBERIADA_NO_ERROR ||
		cyberiada_xml_read_coord(xml_node,
								 GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE,
								 &(current->geometry_source_point->y)) != CYBERIADA_NO_ERROR ||
		cyberiada_xml_read_coord(xml_node,
								 GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE,
								 &(current->geometry_target_point->x)) != CYBERIADA_NO_ERROR ||
		cyberiada_xml_read_coord(xml_node,
								 GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE,
								 &(current->geometry_target_point->y)) != CYBERIADA_NO_ERROR) {
		htree_destroy_point(current->geometry_source_point);
		htree_destroy_point(current->geometry_target_point);
		current->geometry_source_point = NULL;
		current->geometry_target_point = NULL;
		return gpsInvalid;
	}
	return gpsEdgeGeometry;
}

static GraphProcessorState handle_edge_label(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	
	double x = 0.0, y = 0.0;
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (current->action != NULL) {
		ERROR("Trying to set edge %s:%s label twice\n",
			  current->source_id, current->target_id);
		return gpsInvalid;
	}
	{
		char* text = cyberiada_get_element_text(xml_node);
		if (cyberiada_decode_edge_action(text ? text : "", &(current->action),
										 ctx->regexps) != CYBERIADA_NO_ERROR) {
			ERROR("cannot decode edge action\n");
			free(text);
			return gpsInvalid;
		}
		free(text);
	}
	if (current->action &&
		cyberiada_has_attr(xml_node, GRAPHML_GEOM_X_ATTRIBUTE) == CYBERIADA_NO_ERROR &&
		cyberiada_has_attr(xml_node, GRAPHML_GEOM_Y_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
		
		if (cyberiada_xml_read_coord(xml_node, GRAPHML_GEOM_X_ATTRIBUTE, &x) == CYBERIADA_NO_ERROR &&
			cyberiada_xml_read_coord(xml_node, GRAPHML_GEOM_Y_ATTRIBUTE, &y) == CYBERIADA_NO_ERROR) {
			
			if (current->geometry_label_point) {
				ERROR("Trying to set edge %s:%s label coordinates twice\n",
					  current->source_id, current->target_id);
				return gpsInvalid;
			}
		
			current->geometry_label_point = htree_new_point();
			current->geometry_label_point->x = x;
			current->geometry_label_point->y = y;
		}
	}
	return gpsGraph;
}

/* -----------------------------------------------------------------------------
 * CyberiadaML-specific handlers for the GraphML processor 
 * ----------------------------------------------------------------------------- */

typedef struct {
	const char*       name;
	CyberiadaNodeType type;
} CyberidaVertex;

static const CyberidaVertex cyberiada_vertexes[] = {
	{ GRAPHML_CYB_GRAPH_VERTEX_INITIAL,         cybNodeInitial },
	{ GRAPHML_CYB_GRAPH_VERTEX_FINAL,           cybNodeFinal },
	{ GRAPHML_CYB_GRAPH_VERTEX_CHOICE,          cybNodeChoice },
	{ GRAPHML_CYB_GRAPH_VERTEX_TERMINATE,       cybNodeTerminate },
	{ GRAPHML_CYB_GRAPH_VERTEX_SHALLOW_HISTORY, cybNodeShallowHistory },
	{ GRAPHML_CYB_GRAPH_VERTEX_DEEP_HISTORY,    cybNodeDeepHistory },
	{ GRAPHML_CYB_GRAPH_VERTEX_ENTRY_POINT,     cybNodeEntryPoint },
	{ GRAPHML_CYB_GRAPH_VERTEX_EXIT_POINT,      cybNodeExitPoint },
	{ GRAPHML_CYB_GRAPH_VERTEX_FORK,            cybNodeFork },
	{ GRAPHML_CYB_GRAPH_VERTEX_JOIN,            cybNodeJoin },
};
static const size_t cyberiada_vertexes_count = sizeof(cyberiada_vertexes) / sizeof(CyberidaVertex); 

/* the state machine keys of a node the architecture dialect does not have (3.1-3) and
   the draft node field that keeps each, 0 for none */
#define CYBERIADA_ARCH_DRAFT_FORMAL_NAME  1
#define CYBERIADA_ARCH_DRAFT_COLLAPSED    2
#define CYBERIADA_ARCH_DRAFT_LINK         4

typedef struct {
	const char*  name;
	unsigned int draft;
} CyberiadaArchForeignKey;

static const CyberiadaArchForeignKey cyberiada_arch_foreign_keys[] = {
	{ GRAPHML_CYB_KEY_STATE_MACHINE_NAME, 0 },
	{ GRAPHML_CYB_KEY_REGION_NAME,        0 },
	{ GRAPHML_CYB_KEY_SUBMACHINE_NAME,    CYBERIADA_ARCH_DRAFT_LINK },
	{ GRAPHML_CYB_KEY_COLLAPSED_NAME,     CYBERIADA_ARCH_DRAFT_COLLAPSED },
	{ GRAPHML_CYB_KEY_FORMAL_NAME_NAME,   CYBERIADA_ARCH_DRAFT_FORMAL_NAME },
};

static const CyberiadaArchForeignKey* cyberiada_arch_foreign_key(const char* name)
{
	size_t i;
	for (i = 0; i < sizeof(cyberiada_arch_foreign_keys) / sizeof(*cyberiada_arch_foreign_keys); i++) {
		if (strcmp(name, cyberiada_arch_foreign_keys[i].name) == 0) {
			return cyberiada_arch_foreign_keys + i;
		}
	}
	return NULL;
}

static const char* cyberiada_init_table_find_id(const char* element, const char* name, size_t* index)
{
	size_t i;
	for (i = 0; i < cyberiada_graphml_keys_count; i++ ) {
		if (strcmp(cyberiada_graphml_keys[i].attr_name, name) == 0 &&
			strcmp(cyberiada_graphml_keys[i].attr_for, element) == 0) {
			if (index) {
				*index = i;
			}
			return cyberiada_graphml_keys[i].attr_id;
		}
	}
	return NULL;
}

static const char* cyberiada_init_table_find_name(const char* id)
{
	size_t i;
	for (i = 0; i < cyberiada_graphml_keys_count; i++ ) {
		if (strcmp(cyberiada_graphml_keys[i].attr_id, id) == 0) {
			return cyberiada_graphml_keys[i].attr_name;
		}
	}
	return NULL;	
}

/* the standard key id is bound to the fixed element and attribute (appendix B) */
static int cyberiada_init_table_check_key(const char* id, const char* element,
										  const char* name, const char* type)
{
	size_t i;
	int standard_id = 0;
	for (i = 0; i < cyberiada_graphml_keys_count; i++) {
		if (strcmp(cyberiada_graphml_keys[i].attr_id, id) != 0) {
			continue;
		}
		standard_id = 1;
		if (strcmp(cyberiada_graphml_keys[i].attr_for, element) == 0 &&
			(!name || strcmp(cyberiada_graphml_keys[i].attr_name, name) == 0)) {
			/* the key redeclaration keeps the standard attribute type (5.5) */
			if (type && cyberiada_graphml_keys[i].attr_type &&
				strcmp(cyberiada_graphml_keys[i].attr_type, type) != 0) {
				ERROR("Standard key %s is declared with the '%s' type\n", id, type);
				return CYBERIADA_FORMAT_ERROR;
			}
			return CYBERIADA_NO_ERROR;
		}
	}
	if (standard_id) {
		ERROR("Standard key %s is declared for the %s element\n", id, element);
		return CYBERIADA_FORMAT_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

/* the node kind marker keys (5.7): at most one, placed first */
static int cyberiada_key_is_marker(const char* name)
{
	return (strcmp(name, GRAPHML_CYB_KEY_COMMENT_NAME) == 0 ||
			strcmp(name, GRAPHML_CYB_KEY_VERTEX_NAME) == 0 ||
			strcmp(name, GRAPHML_CYB_KEY_SUBMACHINE_NAME) == 0);
}

/* the formal name charset (10.1): a latin letter or underscore, then letters, digits, underscores */
static int cyberiada_check_formal_name(const char* name)
{
	const char* c;
	if (!name || !*name) {
		return CYBERIADA_FORMAT_ERROR;
	}
	for (c = name; *c; c++) {
		if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '_') {
			continue;
		}
		if (c != name && *c >= '0' && *c <= '9') {
			continue;
		}
		return CYBERIADA_FORMAT_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

/* the identifier charset (5.9): the printable ASCII w/o quotes, backtick and backslash */
static int cyberiada_check_id_chars(const char* id)
{
	const char* c;
	if (!id) {
		return CYBERIADA_NO_ERROR;
	}
	for (c = id; *c; c++) {
		if (*c < '!' || *c > '~' ||
			*c == '"' || *c == '\'' || *c == '`' || *c == '\\') {
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the identifier length limit (5.9) */
#define CYBERIADA_ID_MAX_LEN                    256

static int cyberiada_check_id_len(const char* id)
{
	if (id && strlen(id) > CYBERIADA_ID_MAX_LEN) {
		ERROR("The identifier is longer than %d characters: %s\n", CYBERIADA_ID_MAX_LEN, id);
		return CYBERIADA_FORMAT_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

/* the CSS/HTML named colors accepted beside the hex value (9.2) */
static const char* cyberiada_color_names[] = {
	"aliceblue", "antiquewhite", "aqua", "aquamarine", "azure", "beige", "bisque", "black",
	"blanchedalmond", "blue", "blueviolet", "brown", "burlywood", "cadetblue", "chartreuse",
	"chocolate", "coral", "cornflowerblue", "cornsilk", "crimson", "cyan", "darkblue", "darkcyan",
	"darkgoldenrod", "darkgray", "darkgreen", "darkgrey", "darkkhaki", "darkmagenta",
	"darkolivegreen", "darkorange", "darkorchid", "darkred", "darksalmon", "darkseagreen",
	"darkslateblue", "darkslategray", "darkslategrey", "darkturquoise", "darkviolet", "deeppink",
	"deepskyblue", "dimgray", "dimgrey", "dodgerblue", "firebrick", "floralwhite", "forestgreen",
	"fuchsia", "gainsboro", "ghostwhite", "gold", "goldenrod", "gray", "green", "greenyellow",
	"grey", "honeydew", "hotpink", "indianred", "indigo", "ivory", "khaki", "lavender",
	"lavenderblush", "lawngreen", "lemonchiffon", "lightblue", "lightcoral", "lightcyan",
	"lightgoldenrodyellow", "lightgray", "lightgreen", "lightgrey", "lightpink", "lightsalmon",
	"lightseagreen", "lightskyblue", "lightslategray", "lightslategrey", "lightsteelblue",
	"lightyellow", "lime", "limegreen", "linen", "magenta", "maroon", "mediumaquamarine",
	"mediumblue", "mediumorchid", "mediumpurple", "mediumseagreen", "mediumslateblue",
	"mediumspringgreen", "mediumturquoise", "mediumvioletred", "midnightblue", "mintcream",
	"mistyrose", "moccasin", "navajowhite", "navy", "oldlace", "olive", "olivedrab", "orange",
	"orangered", "orchid", "palegoldenrod", "palegreen", "paleturquoise", "palevioletred",
	"papayawhip", "peachpuff", "peru", "pink", "plum", "powderblue", "purple", "rebeccapurple",
	"red", "rosybrown", "royalblue", "saddlebrown", "salmon", "sandybrown", "seagreen",
	"seashell", "sienna", "silver", "skyblue", "slateblue", "slategray", "slategrey", "snow",
	"springgreen", "steelblue", "tan", "teal", "thistle", "tomato", "turquoise", "violet",
	"wheat", "white", "whitesmoke", "yellow", "yellowgreen"
};
static const size_t cyberiada_color_names_count = (sizeof(cyberiada_color_names) /
													sizeof(const char*));

/* the table is sorted and lowercase, the name is matched case-insensitively */
static int cyberiada_compare_color_names(const void* key, const void* element)
{
	const char* name = (const char*)key;
	const char* table_name = *(const char* const*)element;
	for (; *name && *table_name; name++, table_name++) {
		int diff = tolower((unsigned char)*name) - (unsigned char)*table_name;
		if (diff) {
			return diff;
		}
	}
	return tolower((unsigned char)*name) - (unsigned char)*table_name;
}

/* the color value (9.2): #RRGGBB, #RRGGBBAA or a CSS/HTML color name */
static int cyberiada_check_color(const char* color)
{
	size_t len;
	const char* c;
	if (!color || !*color) {
		return CYBERIADA_FORMAT_ERROR;
	}
	if (*color != '#') {
		if (bsearch(color, cyberiada_color_names, cyberiada_color_names_count,
					sizeof(const char*), cyberiada_compare_color_names)) {
			return CYBERIADA_NO_ERROR;
		}
		return CYBERIADA_FORMAT_ERROR;
	}
	len = strlen(color + 1);
	if (len != 6 && len != 8) {
		return CYBERIADA_FORMAT_ERROR;
	}
	for (c = color + 1; *c; c++) {
		if (!isxdigit((unsigned char)*c)) {
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the private keys of the Lapki IDE are skipped in the non-strict mode */
static int cyberiada_lapki_key(const char* id, CyberiadaParserContext* ctx)
{
	if (ctx->strict || strncmp(id, CYBERIADA_LAPKI_KEY_PREFIX, strlen(CYBERIADA_LAPKI_KEY_PREFIX)) != 0) {
		return 0;
	}
	ERROR("warning: skipping the data of the Lapki key %s\n", id);
	ctx->lapki = 1;
	return 1;
}

static const char* cyberiada_parser_find_key_name(CyberiadaParserContext* ctx, const char* id)
{
	const char* name = (const char*)cyberiada_list_find(&(ctx->key_map), id);
	if (name) {
		return name;
	}
	return cyberiada_init_table_find_name(id);
}

/* the state machine graph starts with the empty dStateMachine key (6.1) */
/* the first data key of the graph element is the given marker */
static int cyberiada_graph_first_key_is(xmlNode* xml_node, CyberiadaParserContext* ctx, const char* marker)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	xmlNode* n;
	const char* key_name;
	for (n = xml_node->children; n; n = n->next) {
		if (n->type != XML_ELEMENT_NODE) {
			continue;
		}
		if (strcmp((const char*)n->name, GRAPHML_DATA_ELEMENT) == 0 &&
			cyberiada_get_attr_value(buffer, buffer_len, n,
									 GRAPHML_KEY_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
			key_name = cyberiada_parser_find_key_name(ctx, buffer);
			if (key_name && strcmp(key_name, marker) == 0) {
				return 1;
			}
		}
		break;
	}
	return 0;
}

static int cyberiada_check_sm_marker(xmlNode* xml_node, CyberiadaParserContext* ctx)
{
	if (cyberiada_graph_first_key_is(xml_node, ctx, GRAPHML_CYB_KEY_STATE_MACHINE_NAME)) {
		return CYBERIADA_NO_ERROR;
	}
	ERROR("The state machine graph requires the first %s key\n", GRAPHML_CYB_KEY_STATE_MACHINE);
	return CYBERIADA_FORMAT_ERROR;
}

/* with two or more regions each of them starts with the dRegion key (6.5-5) */
static int cyberiada_check_region_marker(xmlNode* xml_node, CyberiadaParserContext* ctx,
										 CyberiadaNode* first_region, CyberiadaNode* region)
{
	if (cyberiada_graph_first_key_is(xml_node, ctx, GRAPHML_CYB_KEY_REGION_NAME)) {
		return CYBERIADA_NO_ERROR;
	}
	if (!first_region) {
		cyberiada_list_add(&(ctx->unmarked_regions), "", region);
		return CYBERIADA_NO_ERROR;
	}
	ERROR("The region %s of the node %s requires the first %s key\n",
		  region->id, region->parent->id, GRAPHML_CYB_KEY_REGION);
	return CYBERIADA_FORMAT_ERROR;
}

static void cyberiada_parser_free_key_map(CyberiadaParserContext* ctx)
{
	CyberiadaList* item;
	for (item = ctx->key_map; item; item = item->next) {
		free(item->key);
	}
	cyberiada_list_free(&(ctx->key_map));
	cyberiada_list_free(&(ctx->unmarked_regions));
	cyberiada_list_free(&(ctx->dropped_nodes));
	cyberiada_list_free(&(ctx->arch_graphs));
}

/* the node and edge identifiers of the state machine (5.9) */
static int cyberiada_check_node_ids_chars(CyberiadaNode* nodes)
{
	CyberiadaNode* n;
	int res;
	for (n = nodes; n; n = n->next) {
		if (cyberiada_check_id_chars(n->id) != CYBERIADA_NO_ERROR) {
			ERROR("Bad character in the node identifier '%s'\n", n->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if ((res = cyberiada_check_id_len(n->id)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (n->children &&
			(res = cyberiada_check_node_ids_chars(n->children)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_sm_ids_chars(CyberiadaSM* sm)
{
	CyberiadaEdge* e;
	int res;
	if ((res = cyberiada_check_node_ids_chars(sm->nodes)) != CYBERIADA_NO_ERROR) {
		return res;
	}
	for (e = sm->edges; e; e = e->next) {
		if (cyberiada_check_id_chars(e->id) != CYBERIADA_NO_ERROR) {
			ERROR("Bad character in the edge identifier '%s'\n", e->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if ((res = cyberiada_check_id_len(e->id)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the metainformation comment node of the state machine (6.9) */
static CyberiadaNode* cyberiada_find_meta_node(CyberiadaNode* nodes)
{
	CyberiadaNode* n;
	for (n = nodes; n; n = n->next) {
		if (cyberiada_graph_node_is_meta(n)) {
			return n;
		}
	}
	return NULL;
}

static GraphProcessorState handle_new_init_data(xmlNode* xml_node,
												CyberiadaDocument* doc,
												NodeStack** stack,
												CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	const char* format_name; 
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_KEY_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
		format_name = cyberiada_parser_find_key_name(ctx, buffer);
		if (format_name == NULL) {
			ERROR("cannot find format key with id %s\n", buffer);
			return gpsInvalid;
		}
		{
			char* text = cyberiada_get_element_text(xml_node);
			if (ctx->arch) {
				if (text && strcmp(text, CYBERIADA_ARCH_FORMAT) == 0) {
					cyberiada_copy_string(&(doc->format), &(doc->format_len), CYBERIADA_ARCH_FORMAT);
					free(text);
					return gpsInit;
				}
				ERROR("Bad Cyberiada-GraphML format: %s\n", text ? text : "");
				free(text);
				return gpsInvalid;
			}
			if (text && (strcmp(text, CYBERIADA_FORMAT_CYBERIADAML) == 0 ||
						 (!ctx->strict && strcmp(text, CYBERIADA_FORMAT_NO_VERSION) == 0))) {
				/* Lapki writes the format without the version */
				if (strcmp(text, CYBERIADA_FORMAT_CYBERIADAML) != 0) {
					ctx->lapki = 1;
				}
				cyberiada_copy_string(&(doc->format), &(doc->format_len),
									  CYBERIADA_FORMAT_CYBERIADAML);
				free(text);
				return gpsInit;
			}
			ERROR("Bad Cyberiada-GraphML format: %s\n", text ? text : "");
			free(text);
		}
	} else {
		ERROR("No standard format node\n");
	}
	return gpsInvalid;
}

static GraphProcessorState handle_new_init_key(xmlNode* xml_node,
											   CyberiadaDocument* doc,
											   NodeStack** stack,
											   CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */
	(void)stack; /* unused parameter */

	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	char *attr_id = NULL, *attr_for = NULL, *attr_name = NULL, *attr_type = NULL;
	const char *table_id;
	size_t index;
	GraphProcessorState next = gpsInit;
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_FOR_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInit;
	}
	cyberiada_copy_string(&attr_for, NULL, buffer);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ID_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
		cyberiada_copy_string(&attr_id, NULL, buffer);
	}
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ATTR_NAME_ATTRIBUTE) == CYBERIADA_NO_ERROR ||
		cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_NAME_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
		cyberiada_copy_string(&attr_name, NULL, buffer);
	}
	if (ctx->strict &&
		cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ATTR_TYPE_ATTRIBUTE) == CYBERIADA_NO_ERROR) {
		cyberiada_copy_string(&attr_type, NULL, buffer);
	}
	do {
		if (attr_id &&
			cyberiada_init_table_check_key(attr_id, attr_for, attr_name, attr_type) != CYBERIADA_NO_ERROR) {
			next = gpsInvalid;
			break;
		}
		if (!attr_name) {
			break;
		}
		table_id = cyberiada_init_table_find_id(attr_for, attr_name, &index);
		if (!table_id) {
			break;
		}
		if (!attr_id) {
			ERROR("Cannot find 'id' attribute of the key node\n");
			next = gpsInvalid;
			break;
		}
		if (strcmp(table_id, attr_id) != 0) {
			/* the map owns the non-default id string */
			cyberiada_list_add(&(ctx->key_map), attr_id,
							   (void*)cyberiada_graphml_keys[index].attr_name);
			attr_id = NULL;
		}
	} while (0);
	free(attr_for);
	free(attr_name);
	free(attr_type);
	free(attr_id);
	return next;
}

static GraphProcessorState handle_node_data_value(const char* key_name, const char* buffer,
												   CyberiadaDocument* doc, CyberiadaNode* current,
												   CyberiadaParserContext* ctx)
{
	size_t i;
	int found;
	/* DEBUG("node id %s data key '%s' value '%s'\n", current->id, key_name, buffer); */
	if (strcmp(key_name, GRAPHML_CYB_KEY_NAME_NAME) == 0) {
		if (current->title != NULL) {
			ERROR("Trying to set node %s title twice\n", current->id);
			return gpsInvalid;
		}
		/* DEBUG("Set node %s title %s\n", current->id, buffer); */
		cyberiada_copy_string(&(current->title), &(current->title_len), buffer);
		cyberiada_string_trim(current->title);
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_FORMAL_NAME_NAME) == 0) {
		if (current->formal_title != NULL) {
			ERROR("Trying to set node %s formal title twice\n", current->id);
			return gpsInvalid;
		}
		/* DEBUG("Set node %s title %s\n", current->id, buffer); */
		cyberiada_copy_string(&(current->formal_title), &(current->formal_title_len), buffer);
		cyberiada_string_trim(current->formal_title);
		if (cyberiada_check_formal_name(current->formal_title) != CYBERIADA_NO_ERROR) {
			ERROR("Bad formal name '%s' of the node %s\n", current->formal_title, current->id);
			return gpsInvalid;
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_STATE_MACHINE_NAME) == 0) {
		if (current->type != cybNodeSM) {
			ERROR("Using state machine key outside the graph element in %s\n", current->id);
			return gpsInvalid;
		}
		return gpsGraph;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_REGION_NAME) == 0) {
		if (current->type != cybNodeRegion) {
			ERROR("Using region key outside the graph element in %s\n", current->id);
			return gpsInvalid;
		}
		return gpsRegion;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
		if (current->actions != NULL) {
			ERROR("Trying to set node %s action twice\n", current->id);
			return gpsInvalid;
		}
		if (current->type == cybNodeComment || current->type == cybNodeFormalComment) {
			if (current->comment_data != NULL) {
				if (current->comment_data->body) {
					ERROR("Trying to set node %s body twice\n", current->id);
					return gpsInvalid;
				}
			} else {
				current->comment_data = cyberiada_new_comment_data();
			}
			cyberiada_copy_string(&(current->comment_data->body),
								  &(current->comment_data->body_len), buffer);
			if (cyberiada_graph_node_is_meta(current) && doc->meta_info && !ctx->strict) {
				/* Lapki repeats the document meta in every state machine */
				cyberiada_list_add(&(ctx->dropped_nodes), "", current);
				ctx->lapki = 1;
			} else if (cyberiada_graph_node_is_meta(current)) {
				char* meta_copy = NULL;
				cyberiada_copy_string(&meta_copy, NULL, buffer);
				if (cyberiada_decode_meta(doc, meta_copy, ctx->regexps, ctx->strict) != CYBERIADA_NO_ERROR) {
					ERROR("Error while decoding metainfo comment\n");
					free(meta_copy);
					return gpsInvalidMeta;
				}
				free(meta_copy);
			}
		} else {
			/* DEBUG("Set node %s action %s\n", current->id, buffer); */
			if (cyberiada_decode_state_actions(buffer, &(current->actions), ctx->regexps) != CYBERIADA_NO_ERROR) {
				ERROR("Cannot decode cyberiada node action\n");
				return gpsInvalid;
			}
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_VERTEX_NAME) == 0) {
		if (current->actions != NULL) {
			ERROR("Trying to set the vertex %s action\n", current->id);
			return gpsInvalid;
		}
		found = 0;
		for (i = 0; i < cyberiada_vertexes_count; i++) {
			if (strcmp(buffer, cyberiada_vertexes[i].name) == 0) {
				current->type = cyberiada_vertexes[i].type;
				found = 1;
				break;
			}
		}
		if (!found) {
			ERROR("Unknown vertex type '%s'\n", buffer);
			return gpsInvalid;
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COMMENT_NAME) == 0) {
		if (strcmp(buffer, GRAPHML_CYB_COMMENT_FORMAL) == 0) {
			current->type = cybNodeFormalComment;
		} else if (strcmp(buffer, GRAPHML_CYB_COMMENT_INFORMAL) == 0 ||
				   cyberiada_string_is_empty(buffer)) { /* default */
			current->type = cybNodeComment;
		} else {
			ERROR("Bad comment type '%s'\n", buffer);
			return gpsInvalid;
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COLOR_NAME) == 0) {
		if (current->color) {
			ERROR("Trying to set node %s color twice\n", current->id);
			return gpsInvalid;
		}
		if (ctx->strict) {
			if (current->type == cybNodeSM || current->type == cybNodeRegion) {
				ERROR("Trying to set color of the graph %s\n", current->id);
				return gpsInvalid;
			}
			if (cyberiada_check_color(buffer) != CYBERIADA_NO_ERROR) {
				ERROR("Bad color '%s' of the node %s\n", buffer, current->id);
				return gpsInvalid;
			}
		}
		cyberiada_copy_string(&(current->color), &(current->color_len), buffer);
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COLLAPSED_NAME) == 0) {
		if (current->type != cybNodeSimpleState && current->type != cybNodeCompositeState) {
			ERROR("Trying to set collapsed flag for non-state node %s\n", current->id);
			return gpsInvalid;			
		}
		if (current->collapsed_flag) {
			ERROR("Trying to set node %s collapsed flag twice\n", current->id);
			return gpsInvalid;
		}
		current->collapsed_flag = 1;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_MARKUP_NAME) == 0) {
		if (current->type != cybNodeComment && current->type != cybNodeFormalComment) {
			ERROR("Trying to set markup for non-comment node %s\n", current->id);
			return gpsInvalid;
		}
		if (current->comment_data != NULL) {
			if (current->comment_data->markup) {
				ERROR("Trying to set node %s markup twice\n", current->id);
				return gpsInvalid;
			}
		} else {
			current->comment_data = cyberiada_new_comment_data();
		}
		cyberiada_copy_string(&(current->comment_data->markup),
							  &(current->comment_data->markup_len), buffer);
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_SUBMACHINE_NAME) == 0) {
		if (current->link != NULL) {
			ERROR("Trying to set submachine node %s link twice\n", current->id);
			return gpsInvalid;
		}
		if (cyberiada_string_is_empty(buffer)) {
			ERROR("Empty link in the submachine state node %s\n", current->id);
			return gpsInvalid;
		}
		current->link = cyberiada_new_link(buffer);
		current->type = cybNodeSubmachineState;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_GEOMETRY_NAME) == 0) {
		return gpsNodeGeometry;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_ARENA_REFERENCE_ID_NAME) == 0) {
		/* ugly Arena-specific Cyberiada GraphML found */
		ctx->regexps->arena_legacy = 1;
	} else {
		ERROR("Bad data key attribute '%s'\n", key_name);
		return gpsInvalid;
	}
	return gpsNode;
}

/* -----------------------------------------------------------------------------
 * Architecture handlers for the GraphML processor (EXT-ARCH)
 * ----------------------------------------------------------------------------- */

/* the state machine keys of the node an architecture has (3.1-3): the strict mode
   refuses them, a draft keeps what its nodes can hold for the check */
static GraphProcessorState handle_arch_foreign_key(const CyberiadaArchForeignKey* key, const char* buffer,
												   CyberiadaNode* current, CyberiadaParserContext* ctx)
{
	if (ctx->strict) {
		ERROR("ARCH: the key %s of the node %s is not in the architecture dialect (CGML-ARCH-3.1-3)\n",
			  key->name, current->id);
		return gpsInvalidArch;
	}
	if (key->draft == CYBERIADA_ARCH_DRAFT_FORMAL_NAME) {
		if (current->formal_title != NULL) {
			ERROR("Trying to set node %s formal title twice\n", current->id);
			return gpsInvalid;
		}
		cyberiada_copy_string(&(current->formal_title), &(current->formal_title_len), buffer);
		cyberiada_string_trim(current->formal_title);
	} else if (key->draft == CYBERIADA_ARCH_DRAFT_COLLAPSED) {
		current->collapsed_flag = 1;
	} else if (key->draft == CYBERIADA_ARCH_DRAFT_LINK) {
		if (current->link != NULL) {
			ERROR("Trying to set submachine node %s link twice\n", current->id);
			return gpsInvalid;
		}
		current->link = cyberiada_new_link(buffer);
	} else {
		ERROR("The key %s of the node %s has no place in an architecture\n", key->name, current->id);
		return gpsInvalid;
	}
	return gpsNode;
}

static GraphProcessorState handle_arch_node_data_value(const char* key_name, const char* buffer,
													   CyberiadaDocument* doc, CyberiadaNode* current,
													   CyberiadaParserContext* ctx)
{
	size_t i;
	const CyberiadaMetaStringList* first;
	const CyberiadaArchForeignKey* foreign = cyberiada_arch_foreign_key(key_name);
	if (foreign) {
		return handle_arch_foreign_key(foreign, buffer, current, ctx);
	}
	if (strcmp(key_name, GRAPHML_CYB_KEY_VERTEX_NAME) == 0) {
		char* kind = NULL;
		cyberiada_copy_string(&kind, NULL, buffer);
		cyberiada_string_trim(kind);
		if (kind && strcmp(kind, GRAPHML_CYB_GRAPH_VERTEX_PORT) == 0) {
			current->type = cybNodePort;
		} else if (kind && strcmp(kind, GRAPHML_CYB_GRAPH_VERTEX_JUNCTION) == 0) {
			current->type = cybNodeJunction;
		} else {
			/* a pseudostate is a draft the check reports (5-1), any other value no vertex */
			for (i = 0; i < cyberiada_vertexes_count; i++) {
				if (kind && strcmp(kind, cyberiada_vertexes[i].name) == 0) {
					current->type = cyberiada_vertexes[i].type;
					break;
				}
			}
			if (i == cyberiada_vertexes_count) {
				ERROR("Unknown vertex type '%s'\n", buffer);
				free(kind);
				return gpsInvalid;
			}
		}
		free(kind);
		return gpsNode;
	}
	if (strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0 &&
		current->type != cybNodeComment && current->type != cybNodeFormalComment) {
		if (current->records != NULL) {
			ERROR("Trying to set node %s data twice\n", current->id);
			return gpsInvalid;
		}
		if (cyberiada_arch_parse_records(buffer, &(current->records)) != CYBERIADA_NO_ERROR) {
			return gpsInvalid;
		}
		first = current->records;
		if (current->type == cybNodeElement && first && first->name &&
			strcmp(first->name, CYBERIADA_ARCH_RECORD_LEVEL) == 0) {
			current->type = cybNodeLevel;
		}
		return gpsNode;
	}
	if (strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
		if (current->comment_data != NULL && current->comment_data->body) {
			ERROR("Trying to set node %s body twice\n", current->id);
			return gpsInvalid;
		}
		if (!current->comment_data) {
			current->comment_data = cyberiada_new_comment_data();
		}
		cyberiada_copy_string(&(current->comment_data->body),
							  &(current->comment_data->body_len), buffer);
		if (cyberiada_graph_node_is_meta(current) && !doc->meta_info &&
			current->parent && current->parent->type == cybNodeArchitecture &&
			cyberiada_arch_decode_meta(doc, buffer, ctx->strict) != CYBERIADA_NO_ERROR) {
			ERROR("Error while decoding the architecture metainformation\n");
			return gpsInvalidMeta;
		}
		return gpsNode;
	}
	if (strcmp(key_name, GRAPHML_CYB_KEY_ARENA_REFERENCE_ID_NAME) == 0) {
		ERROR("Bad data key attribute '%s'\n", key_name);
		return gpsInvalid;
	}
	return handle_node_data_value(key_name, buffer, doc, current, ctx);
}

/* the root graph and the nested graph of an element (its ports) or a level */
static GraphProcessorState handle_arch_graph(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaSM* sm = doc->state_machines;
	CyberiadaNode* parent = node_stack_current_node(stack);
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_ID_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	if (parent == NULL) {
		while (sm->next) sm = sm->next;
		if (sm->nodes != NULL) {
			/* one top-level graph (ARCH-2): a draft keeps the next one for the check */
			if (ctx->strict) {
				ERROR("ARCH: a second top-level graph %s (CGML-ARCH-3.2-1)\n", buffer);
				return gpsInvalidArch;
			}
			sm->next = cyberiada_new_sm();
			sm = sm->next;
		}
		sm->nodes = cyberiada_new_node(buffer);
		sm->nodes->type = cybNodeArchitecture;
		node_stack_set_top_node(stack, sm->nodes);
		return gpsGraph;
	}
	/* the nested graph carries no keys; the node stays current, so its nodes attach
	   directly to it */
	if (parent->type != cybNodeElement && parent->type != cybNodeLevel) {
		ERROR("The nested graph %s is allowed only in an element or a level\n", buffer);
		return gpsInvalid;
	}
	if (cyberiada_list_find_data(&(ctx->arch_graphs), parent)) {
		ERROR("The node %s has a second nested graph\n", parent->id);
		return gpsInvalid;
	}
	cyberiada_list_add(&(ctx->arch_graphs), "", parent);
	return gpsArchGraph;
}

static GraphProcessorState handle_arch_node(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	GraphProcessorState next = handle_new_node(xml_node, doc, stack, ctx);
	CyberiadaNode* node = node_stack_current_node(stack);
	if (next == gpsNode && node) {
		/* an element until its keys tell otherwise */
		node->type = cybNodeElement;
	}
	return next;
}

/* the edges belong to the root graph (3.2-2): a draft moves them there */
static GraphProcessorState handle_arch_nested_edge(xmlNode* xml_node,
												   CyberiadaDocument* doc,
												   NodeStack** stack,
												   CyberiadaParserContext* ctx)
{
	if (ctx->strict) {
		ERROR("ARCH: an edge in a nested graph (CGML-ARCH-3.2-2)\n");
		return gpsInvalidArch;
	}
	return handle_new_edge(xml_node, doc, stack, ctx);
}

static GraphProcessorState handle_arch_graph_data(xmlNode* xml_node,
												  CyberiadaDocument* doc,
												  NodeStack** stack,
												  CyberiadaParserContext* ctx)
{
	(void)xml_node; /* unused parameter */
	(void)doc; /* unused parameter */
	(void)stack; /* unused parameter */
	/* the nested graph has no node to hold a key */
	if (ctx->strict) {
		ERROR("ARCH: a key of a nested graph (CGML-ARCH-3.1-3)\n");
		return gpsInvalidArch;
	}
	ERROR("A nested graph of an architecture has no keys\n");
	return gpsInvalid;
}

static GraphProcessorState handle_node_data(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaNode* current = node_stack_current_node(stack);
	const char* key_name;
	if (current == NULL) {
		ERROR("no current node\n");
		return gpsInvalid;
	}
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 xml_node,
								 GRAPHML_KEY_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		ERROR("no data node key attribute\n");
		return gpsInvalid;
	}
	if (cyberiada_lapki_key(buffer, ctx)) {
		return gpsSkip;
	}
	key_name = cyberiada_parser_find_key_name(ctx, buffer);
	if (key_name == NULL) {
		ERROR("cannot find key with id %s\n", buffer);
		return gpsInvalid;
	}
	if (ctx->data_node != current) {
		ctx->data_node = current;
		ctx->data_keys = 0;
	}
	if (ctx->strict && cyberiada_key_is_marker(key_name) && ctx->data_keys > 0) {
		ERROR("The marker key %s of the node %s is not the first data key\n",
			  key_name, current->id);
		return gpsInvalid;
	}
	ctx->data_keys++;
	{
		GraphProcessorState next;
		char* text = cyberiada_get_element_text(xml_node);
		if (ctx->arch) {
			next = handle_arch_node_data_value(key_name, text ? text : "", doc, current, ctx);
		} else {
			next = handle_node_data_value(key_name, text ? text : "", doc, current, ctx);
		}
		free(text);
		return next;
	}
}

static GraphProcessorState handle_node_point(xmlNode* xml_node,
											 CyberiadaDocument* doc,
											 NodeStack** stack,
											 CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("no current node\n");
		return gpsInvalid;
	}
	if (current->geometry_point) {
		ERROR("Trying to set node %s geometry point twice\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_point(xml_node,
								 &(current->geometry_point)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsNode;
}

static GraphProcessorState handle_node_rect(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	(void)doc; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaNode* current = node_stack_current_node(stack);
	if (current == NULL) {
		ERROR("no current node\n");
		return gpsInvalid;
	}
	if (current->geometry_rect) {
		ERROR("Trying to set node %s geometry rect twice\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_rect(xml_node,
							   &(current->geometry_rect)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	/* if (current->geometry_rect->width == 0.0 && current->geometry_rect->height == 0.0) { */
	/* 	/\* rect with zero width & height is empty actually *\/ */
	/* 	htree_destroy_rect(current->geometry_rect); */
	/* 	current->geometry_rect = NULL; */
	/* } */
	if (current->type == cybNodeSM) {
		return gpsGraph;
	} else if (current->type == cybNodeRegion) {
		return gpsRegion;
	} else {
		return gpsNode;
	}
}

static GraphProcessorState handle_edge_data_value(const char* key_name, const char* buffer,
												   CyberiadaEdge* current,
												   CyberiadaParserContext* ctx)
{
	if (ctx->arch && strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
		/* a connection has records (label/), not a transition action */
		if (current->records != NULL) {
			ERROR("Trying to set edge %s data twice\n", current->id);
			return gpsInvalid;
		}
		if (cyberiada_arch_parse_records(buffer, &(current->records)) != CYBERIADA_NO_ERROR) {
			return gpsInvalid;
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
		if (current->action != NULL) {
			ERROR("Trying to set edge %s action twice\n", current->id);
			return gpsInvalid;
		}
		/* DEBUG("Set edge %s action %s\n", current->id, buffer); */
		if (cyberiada_decode_edge_action(buffer, &(current->action), ctx->regexps) != CYBERIADA_NO_ERROR) {
			ERROR("cannot decode edge action\n");
			return gpsInvalid;
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_GEOMETRY_NAME) == 0) {
		return gpsEdgeGeometry;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_SOURCE_POINT_NAME) == 0) {
		return gpsEdgeSourcePoint;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_TARGET_POINT_NAME) == 0) {
		return gpsEdgeTargetPoint;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_LABEL_GEOMETRY_NAME) == 0) {
		return gpsEdgeLabelGeometry;
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COLOR_NAME) == 0) {
		if (ctx->strict && cyberiada_check_color(buffer) != CYBERIADA_NO_ERROR) {
			ERROR("Bad color '%s' of the edge %s\n", buffer, current->id);
			return gpsInvalid;
		}
		cyberiada_copy_string(&(current->color), &(current->color_len), buffer);
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COMMENT_SUBJECT_NAME) == 0) {
		if (current->comment_subject) {
			ERROR("Trying to set edge %s comment subject twice\n", current->id);
			return gpsInvalid;
		}
		current->type = cybEdgeComment;
		if (cyberiada_string_is_empty(buffer)) {
			current->comment_subject = cyberiada_new_comment_subject(cybCommentSubjectNode);
		} else {
			key_name = cyberiada_parser_find_key_name(ctx, buffer);
			if (key_name == NULL) {
				ERROR("cannot find pivot key with id %s\n", buffer);
				return gpsInvalid;
			}
			if (strcmp(key_name, GRAPHML_CYB_KEY_NAME_NAME) == 0) {
				current->comment_subject = cyberiada_new_comment_subject(cybCommentSubjectNameFragment);
			} else if (strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
				current->comment_subject = cyberiada_new_comment_subject(cybCommentSubjectDataFragment);
			} else {
				ERROR("Unsupported edge comment subject type %s\n", key_name);
				return gpsInvalid;
			}
		}
	} else if (strcmp(key_name, GRAPHML_CYB_KEY_COMMENT_CHUNK_NAME) == 0) {
		if (!current->comment_subject) {
			ERROR("Edge %s comment subject is empty\n", current->id);
			return gpsInvalid;
		}
		if (current->comment_subject->type == cybCommentSubjectNameFragment ||
			current->comment_subject->type == cybCommentSubjectDataFragment) {
			if (current->comment_subject->fragment) {
				ERROR("Trying to set edge %s comment subject fragent twice", current->id);
				return gpsInvalid;
			}
			cyberiada_copy_string(&(current->comment_subject->fragment),
								  &(current->comment_subject->fragment_len),
								  buffer);
		}
	} else {
		ERROR("bad data key attribute %s\n", key_name);
		return gpsInvalid;
	}
	return gpsEdge;
}

static GraphProcessorState handle_edge_data(xmlNode* xml_node,
											CyberiadaDocument* doc,
											NodeStack** stack,
											CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaEdge *current;
	const char* key_name;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (cyberiada_get_attr_value(buffer, buffer_len, xml_node,
								 GRAPHML_KEY_ATTRIBUTE) != CYBERIADA_NO_ERROR) {
		ERROR("no data node key attribute\n");
		return gpsInvalid;
	}
	if (cyberiada_lapki_key(buffer, ctx)) {
		return gpsSkip;
	}
	key_name = cyberiada_parser_find_key_name(ctx, buffer);
	if (key_name == NULL) {
		ERROR("cannot find key with id %s\n", buffer);
		return gpsInvalid;
	}
	{
		GraphProcessorState next;
		char* text = cyberiada_get_element_text(xml_node);
		CyberiadaNode* source = current->source_id ?
			cyberiada_graph_find_node_by_id(sm->nodes, current->source_id) : NULL;
		if (!ctx->strict && text && !strchr(text, '/') && !cyberiada_string_is_empty(text) &&
			source && source->type == cybNodeInitial &&
			strcmp(key_name, GRAPHML_CYB_KEY_DATA_NAME) == 0) {
			/* the initial transition has no trigger: Lapki writes its behavior alone */
			char* behavior = (char*)malloc(strlen(text) + 3);
			if (behavior) {
				sprintf(behavior, "/\n%s", text);
				free(text);
				text = behavior;
				ctx->lapki = 1;
			}
		}
		next = handle_edge_data_value(key_name, text ? text : "", current, ctx);
		free(text);
		return next;
	}
}

static GraphProcessorState handle_edge_source_point(xmlNode* xml_node,
													CyberiadaDocument* doc,
													NodeStack** stack,
													CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (current->geometry_source_point) {
		ERROR("Trying to set edge %s source point twice\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_point(xml_node,
								 &(current->geometry_source_point)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsEdge;
}

static GraphProcessorState handle_edge_target_point(xmlNode* xml_node,
													CyberiadaDocument* doc,
													NodeStack** stack,
													CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */
	(void)ctx; /* unused parameter */
	
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (current->geometry_target_point) {
		ERROR("Trying to set edge %s target point twice\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_point(xml_node,
								 &(current->geometry_target_point)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsEdge;
}

static GraphProcessorState handle_edge_label_point(xmlNode* xml_node,
												   CyberiadaDocument* doc,
												   NodeStack** stack,
												   CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (current->geometry_label_point || current->geometry_label_rect) {
		ERROR("Trying to set edge %s label geometry twice (point)\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_point(xml_node,
								 &(current->geometry_label_point)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsEdge;
}

static GraphProcessorState handle_edge_label_rect(xmlNode* xml_node,
												  CyberiadaDocument* doc,
												  NodeStack** stack,
												  CyberiadaParserContext* ctx)
{
	(void)stack; /* unused parameter */	
	(void)ctx; /* unused parameter */	
	
	CyberiadaEdge *current;
	CyberiadaSM* sm = doc->state_machines;
	while (sm->next) sm = sm->next;
	current = cyberiada_graph_find_last_edge(sm);
	if (current == NULL) {
		ERROR("no current edge\n");
		return gpsInvalid;
	}
	if (current->geometry_label_point || current->geometry_label_rect) {
		ERROR("Trying to set edge %s label geometry twice (rect)\n", current->id);
		return gpsInvalid;
	}
	if (cyberiada_xml_read_rect(xml_node,
								&(current->geometry_label_rect)) != CYBERIADA_NO_ERROR) {
		return gpsInvalid;
	}
	return gpsEdge;
}

typedef GraphProcessorState (*GraphProcessorHandler)(xmlNode* xml_root,
													 CyberiadaDocument* doc,
													 NodeStack** stack,
													 CyberiadaParserContext* ctx);

typedef struct {
	GraphProcessorState		state;
	const char* 			symbol;
	GraphProcessorHandler	handler;
} ProcessorTransition;

static ProcessorTransition cyb_processor_state_table[] = {
	{gpsInit,                GRAPHML_DATA_ELEMENT,  &handle_new_init_data},
	{gpsInit,                GRAPHML_KEY_ELEMENT,   &handle_new_init_key},
	{gpsInit,                GRAPHML_GRAPH_ELEMENT, &handle_new_graph},
	{gpsGraph,               GRAPHML_NODE_ELEMENT,  &handle_new_node},
	{gpsGraph,               GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsGraph,               GRAPHML_DATA_ELEMENT,  &handle_node_data},
	{gpsNode,                GRAPHML_DATA_ELEMENT,  &handle_node_data},
	{gpsNode,                GRAPHML_NODE_ELEMENT,  &handle_new_node},
	{gpsNode,                GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsNode,                GRAPHML_GRAPH_ELEMENT, &handle_new_graph},
	{gpsRegion,              GRAPHML_DATA_ELEMENT,  &handle_node_data},
	{gpsRegion,              GRAPHML_NODE_ELEMENT,  &handle_new_node},
	{gpsRegion,              GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsSubmachineGraph,     GRAPHML_NODE_ELEMENT,  &handle_new_node},
	{gpsEdge,                GRAPHML_DATA_ELEMENT,  &handle_edge_data},
	{gpsEdge,                GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsNodeGeometry,        GRAPHML_POINT_ELEMENT, &handle_node_point},
	{gpsNodeGeometry,        GRAPHML_RECT_ELEMENT,  &handle_node_rect},
	{gpsEdgeGeometry,        GRAPHML_POINT_ELEMENT, &handle_edge_point},
	{gpsEdgeGeometry,        GRAPHML_DATA_ELEMENT,  &handle_edge_data},
	{gpsEdgeGeometry,        GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsEdgeSourcePoint,     GRAPHML_POINT_ELEMENT, &handle_edge_source_point},
	{gpsEdgeTargetPoint,     GRAPHML_POINT_ELEMENT, &handle_edge_target_point},
	{gpsEdgeLabelGeometry,   GRAPHML_POINT_ELEMENT, &handle_edge_label_point},
	{gpsEdgeLabelGeometry,   GRAPHML_RECT_ELEMENT,  &handle_edge_label_rect},
};
static const size_t cyb_processor_state_table_size = sizeof(cyb_processor_state_table) / sizeof(ProcessorTransition);

static ProcessorTransition arch_processor_state_table[] = {
	{gpsInit,                GRAPHML_DATA_ELEMENT,  &handle_new_init_data},
	{gpsInit,                GRAPHML_KEY_ELEMENT,   &handle_new_init_key},
	{gpsInit,                GRAPHML_GRAPH_ELEMENT, &handle_arch_graph},
	{gpsGraph,               GRAPHML_NODE_ELEMENT,  &handle_arch_node},
	{gpsGraph,               GRAPHML_EDGE_ELEMENT,  &handle_new_edge},
	{gpsGraph,               GRAPHML_DATA_ELEMENT,  &handle_node_data},
	{gpsNode,                GRAPHML_DATA_ELEMENT,  &handle_node_data},
	{gpsNode,                GRAPHML_GRAPH_ELEMENT, &handle_arch_graph},
	{gpsArchGraph,           GRAPHML_NODE_ELEMENT,  &handle_arch_node},
	{gpsArchGraph,           GRAPHML_EDGE_ELEMENT,  &handle_arch_nested_edge},
	{gpsArchGraph,           GRAPHML_DATA_ELEMENT,  &handle_arch_graph_data},
	{gpsEdge,                GRAPHML_DATA_ELEMENT,  &handle_edge_data},
	{gpsNodeGeometry,        GRAPHML_POINT_ELEMENT, &handle_node_point},
	{gpsNodeGeometry,        GRAPHML_RECT_ELEMENT,  &handle_node_rect},
	{gpsEdgeGeometry,        GRAPHML_POINT_ELEMENT, &handle_edge_point},
	{gpsEdgeSourcePoint,     GRAPHML_POINT_ELEMENT, &handle_edge_source_point},
	{gpsEdgeTargetPoint,     GRAPHML_POINT_ELEMENT, &handle_edge_target_point},
	{gpsEdgeLabelGeometry,   GRAPHML_POINT_ELEMENT, &handle_edge_label_point},
	{gpsEdgeLabelGeometry,   GRAPHML_RECT_ELEMENT,  &handle_edge_label_rect},
};
static const size_t arch_processor_state_table_size = sizeof(arch_processor_state_table) / sizeof(ProcessorTransition);

static ProcessorTransition yed_processor_state_table[] = {
	{gpsInit,         GRAPHML_GRAPH_ELEMENT,    &handle_new_graph},
	{gpsGraph,        GRAPHML_NODE_ELEMENT,     &handle_new_yed_node},
	{gpsGraph,        GRAPHML_EDGE_ELEMENT,     &handle_new_edge},
	{gpsGraph,        GRAPHML_GRAPH_ELEMENT,    &handle_new_graph},
	{gpsNode,         GRAPHML_YED_COMMENTNODE,  &handle_comment_node},
	{gpsNode,         GRAPHML_YED_GENERICNODE,  &handle_generic_node},
	{gpsNode,         GRAPHML_GRAPH_ELEMENT,    &handle_new_graph},
	{gpsNode,         GRAPHML_YED_GROUPNODE,    &handle_group_node},
	{gpsRegion,       GRAPHML_YED_GROUPNODE,    &handle_group_node},
	{gpsRegion,       GRAPHML_NODE_ELEMENT,     &handle_new_node},
	{gpsRegion,       GRAPHML_EDGE_ELEMENT,     &handle_new_edge},
	{gpsNodeGeometry, GRAPHML_YED_GEOMETRYNODE, &handle_node_geometry},
	{gpsNodeStart,    GRAPHML_YED_PROPNODE,     &handle_property},
	{gpsNodeStart,    GRAPHML_NODE_ELEMENT,     &handle_new_node},
	{gpsNodeTitle,    GRAPHML_YED_LABELNODE,    &handle_node_title},
	{gpsNodeAction,   GRAPHML_YED_LABELNODE,    &handle_node_action},
	{gpsNodeAction,   GRAPHML_NODE_ELEMENT,     &handle_new_node},
	{gpsMeta,         GRAPHML_DATA_ELEMENT,     &handle_meta_data},
	{gpsEdge,         GRAPHML_EDGE_ELEMENT,     &handle_new_edge},
	{gpsEdge,         GRAPHML_YED_PATHNODE,     &handle_edge_geometry},
	{gpsEdgeGeometry, GRAPHML_YED_POINTNODE,    &handle_edge_point},
	{gpsEdgeGeometry, GRAPHML_YED_EDGELABEL,    &handle_edge_label},
	{gpsEdgeGeometry, GRAPHML_EDGE_ELEMENT,     &handle_new_edge},
};
static const size_t yed_processor_state_table_size = sizeof(yed_processor_state_table) / sizeof(ProcessorTransition);

static int dispatch_processor(xmlNode* xml_node,
							  CyberiadaDocument* doc,
							  NodeStack** stack,
							  GraphProcessorState* gps,
							  ProcessorTransition* processor_state_table,
							  size_t processor_state_table_size,
							  CyberiadaParserContext* ctx)
{
	size_t i;
	if (xml_node->type == XML_ELEMENT_NODE) {
		const char* xml_element_name = (const char*)xml_node->name;
		node_stack_set_top_element(stack, xml_element_name);
		for (i = 0; i < processor_state_table_size; i++) {
			if (processor_state_table[i].state == *gps &&
				strcmp(xml_element_name, processor_state_table[i].symbol) == 0) {
				*gps = (*(processor_state_table[i].handler))(xml_node, doc, stack, ctx);
				return CYBERIADA_NO_ERROR;
			}
		}
	}
	return CYBERIADA_NOT_FOUND;
}

static int cyberiada_build_graphs(xmlNode* xml_root,
								  CyberiadaDocument* doc,
								  NodeStack** stack,
								  GraphProcessorState* gps,
								  ProcessorTransition* processor_state_table,
								  size_t processor_state_table_size,
								  CyberiadaParserContext* ctx)
{
	int res;
	GraphProcessorState element_gps;
	xmlNode *cur_xml_node = NULL;
	for (cur_xml_node = xml_root; cur_xml_node; cur_xml_node = cur_xml_node->next) {
		element_gps = *gps;
		node_stack_push(stack);
		res = dispatch_processor(cur_xml_node, doc, stack, gps,
								 processor_state_table, processor_state_table_size,
								 ctx);
		if (res == CYBERIADA_NOT_FOUND && ctx->cyb_format &&
			cur_xml_node->type == XML_ELEMENT_NODE) {
			/* the admissible tag tree (appendix A) */
			ERROR("Tag %s is not allowed here\n", (const char*)cur_xml_node->name);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (*gps == gpsInvalid) {
			return CYBERIADA_FORMAT_ERROR;
		}
		if (*gps == gpsInvalidMeta) {
			return CYBERIADA_METADATA_FORMAT_ERROR;
		}
		if (*gps == gpsInvalidArch) {
			return CYBERIADA_ARCH_ERROR;
		}
		if (cur_xml_node->children && *gps != gpsSkip) {
			res = cyberiada_build_graphs(cur_xml_node->children, doc, stack, gps,
										 processor_state_table, processor_state_table_size,
										 ctx);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
		node_stack_pop(stack);
		if (ctx->cyb_format) {
			/* the CyberiadaML element state is local to the element */
			*gps = element_gps;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_decode_yed_xml(xmlNode* root, CyberiadaDocument* doc, CyberiadaParserContext* ctx)
{
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	GraphProcessorState gps = gpsInit;
	CyberiadaNode* node = NULL;
	NodeStack* stack = NULL;
	char berloga_format = 0;
	ctx->cyb_format = 0;
	int res;
	char* sm_name;
	
	if (cyberiada_get_attr_value(buffer, buffer_len,
								 root,
								 GRAPHML_BERLOGA_SCHEMENAME_ATTR) == CYBERIADA_NO_ERROR) {
		cyberiada_copy_string(&(doc->format), &(doc->format_len), CYBERIADA_FORMAT_BERLOGA);
		berloga_format = 1;
		ctx->regexps->berloga_legacy = 1;
	} else {
		cyberiada_copy_string(&(doc->format), &(doc->format_len), CYBERIADA_FORMAT_OSTRANNA);
		berloga_format = 0;
	}
	/* DEBUG("doc format %s\n", doc->format); */
	
	if ((res = cyberiada_build_graphs(root, doc, &stack, &gps,
									  yed_processor_state_table,
									  yed_processor_state_table_size,
									  ctx)) != CYBERIADA_NO_ERROR) {
		node_stack_free(&stack);
		return res;
	}
	
	if (!node_stack_empty(&stack)) {
		ERROR("error with node stack\n");
		node_stack_free(&stack);
		return CYBERIADA_FORMAT_ERROR;
	}

	if (berloga_format) {
		sm_name = buffer;
		if (ctx->regexps->berloga_legacy > 1) {
			if (doc->format) {
				free(doc->format);
			}
			cyberiada_copy_string(&(doc->format), &(doc->format_len), CYBERIADA_FORMAT_BERLOGA_16);
		}
	} else {
		if (doc->state_machines->nodes) {
			node = cyberiada_graph_find_node_by_type(doc->state_machines->nodes, cybNodeCompositeState);
		}
		if (node) {
			sm_name = node->title;
		} else {
			sm_name = EMPTY_TITLE;
		}
	}
	cyberiada_add_default_meta(doc, sm_name);
	if (doc->state_machines->nodes && !doc->state_machines->nodes->title) {
		cyberiada_copy_string(&(doc->state_machines->nodes->title),
							  &(doc->state_machines->nodes->title_len),
							  sm_name);
	}

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_xml_tag_is(xmlNode* xml_node, const char* tag)
{
	return strcmp((const char*)xml_node->name, tag) == 0;
}

/* the rect and point attributes are mandatory, the size may be loose but not absent (7.2) */
static int cyberiada_check_xml_geometry(xmlNode* xml_node, int rect)
{
	static const char* attributes[] = {
		GRAPHML_GEOM_X_ATTRIBUTE, GRAPHML_GEOM_Y_ATTRIBUTE,
		GRAPHML_GEOM_WIDTH_ATTRIBUTE, GRAPHML_GEOM_HEIGHT_ATTRIBUTE
	};
	static const size_t point_attributes = 2;
	size_t i, count = rect ? sizeof(attributes) / sizeof(const char*) : point_attributes;
	double value;
	for (i = 0; i < count; i++) {
		if (cyberiada_xml_read_coord(xml_node, attributes[i], &value) != CYBERIADA_NO_ERROR) {
			ERROR("The tag %s has no %s attribute\n", (const char*)xml_node->name, attributes[i]);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the order of the tags inside their parent the document model does not keep:
   the keys precede the graphs (5.5), the data of a graph its nodes and edges (6.1),
   the data of a node its regions (appendix A), the edges are out of the regions (6.5) */
static int cyberiada_check_xml_order(xmlNode* parent)
{
	xmlNode* n;
	int res, content = 0;
	int in_graph = cyberiada_xml_tag_is(parent, GRAPHML_GRAPH_ELEMENT);
	int in_node = cyberiada_xml_tag_is(parent, GRAPHML_NODE_ELEMENT);
	int in_region = in_graph && parent->parent &&
		cyberiada_xml_tag_is(parent->parent, GRAPHML_NODE_ELEMENT);

	for (n = parent->children; n; n = n->next) {
		if (n->type != XML_ELEMENT_NODE) {
			continue;
		}
		if (cyberiada_xml_tag_is(n, GRAPHML_KEY_ELEMENT)) {
			if (content) {
				ERROR("The key declaration follows the graph\n");
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if (cyberiada_xml_tag_is(n, GRAPHML_DATA_ELEMENT)) {
			if (content && (in_graph || in_node)) {
				ERROR("The data key of the %s follows its content\n", (const char*)parent->name);
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if (cyberiada_xml_tag_is(n, GRAPHML_EDGE_ELEMENT) && in_region) {
			ERROR("The edge is inside a region\n");
			return CYBERIADA_FORMAT_ERROR;
		} else if (cyberiada_xml_tag_is(n, GRAPHML_RECT_ELEMENT) ||
				   cyberiada_xml_tag_is(n, GRAPHML_POINT_ELEMENT)) {
			if ((res = cyberiada_check_xml_geometry(n, cyberiada_xml_tag_is(n, GRAPHML_RECT_ELEMENT))) !=
				CYBERIADA_NO_ERROR) {
				return res;
			}
		} else {
			content = 1;
		}
		if ((res = cyberiada_check_xml_order(n)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_decode_cyberiada_xml(xmlNode* root, CyberiadaDocument* doc, CyberiadaParserContext* ctx)
{
	GraphProcessorState gps = gpsInit;
	CyberiadaSM* sm;
	NodeStack* stack = NULL;
	int res;
/*	CyberiadaNode *meta_node, *ext_node;
	CyberiadaEdge *edge, *prev_edge;*/

	ctx->cyb_format = 1;
	
	if (ctx->strict && (res = cyberiada_check_xml_order(root)) != CYBERIADA_NO_ERROR) {
		return res;
	}

	if ((res = cyberiada_build_graphs(root->children, doc, &stack, &gps,
									  cyb_processor_state_table,
									  cyb_processor_state_table_size,
									  ctx)) != CYBERIADA_NO_ERROR) {
		node_stack_free(&stack);
		return res;
	}

	if (!node_stack_empty(&stack)) {
		ERROR("error with node stack\n");
		cyberiada_stack_free(&stack);
		return CYBERIADA_FORMAT_ERROR;
	}

	/* update composite node types */
	for (sm = doc->state_machines; sm; sm = sm->next) {
		cyberiada_process_graph(sm->nodes, NULL, &cyberiada_update_complex_state);
	}

	if (!doc->format || strcmp(doc->format, CYBERIADA_FORMAT_CYBERIADAML) != 0) {
		if (!doc->format) {
			ERROR("CyberiadaML-GraphML format tag not found\n");
		} else {
			ERROR("Wrong CyberiadaML-GraphML format tag: %s\n", doc->format);
		}
		return CYBERIADA_FORMAT_ERROR;
	}

	if (ctx->strict) {
		if (!doc->state_machines || !doc->state_machines->nodes) {
			ERROR("At least one state machine graph required\n");
			return CYBERIADA_FORMAT_ERROR;
		}
		for (sm = doc->state_machines; sm; sm = sm->next) {
			if (!sm->nodes->title) {
				ERROR("The state machine %s has no name\n", sm->nodes->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if ((res = cyberiada_check_sm_ids_chars(sm)) != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}

	/* the first state machine holds the metainformation comment (6.9) */
	if (!doc->state_machines || !doc->state_machines->nodes ||
		!cyberiada_find_meta_node(doc->state_machines->nodes->children)) {
		ERROR("The %s formal comment node required\n", CYBERIADA_META_NODE_TITLE);
		return CYBERIADA_METADATA_FORMAT_ERROR;
	}

	/*meta_node = cyberiada_graph_find_node_by_id(sm->nodes, "");

	if (meta_node == NULL) {
		ERROR("meta node not found\n");
		return CYBERIADA_FORMAT_ERROR;
	}*/

	/* check extension nodes and remove non-visible nodes & edges */
	/*if (sm->edges) {
		prev_edge = NULL;
		edge = sm->edges;
		do {
			if (*(edge->source_id) == 0) {
				ext_node = cyberiada_graph_find_node_by_id(sm->nodes, edge->target_id);
				cyberiada_graph_add_extension(sm, ext_node->id, ext_node->title, ext_node->action);
				if (cyberiada_remove_node(sm, ext_node) != CYBERIADA_NO_ERROR) {
					ERROR("cannot remove ext node %s\n", edge->target_id);
					return CYBERIADA_ASSERT;
				}
				cyberiada_destroy_node(ext_node);
				if (prev_edge == NULL) {
					sm->edges = edge->next;
				} else {
					prev_edge->next = edge->next;
				}
				edge->next = NULL;
				cyberiada_destroy_edge(edge);
			} else {
				prev_edge = edge;
			}
			edge = edge->next;
		} while (edge);
	}
	if (cyberiada_remove_node(sm, meta_node) != CYBERIADA_NO_ERROR) {
		ERROR("cannot remove meta node\n");
		return CYBERIADA_ASSERT;
	}
	cyberiada_destroy_node(meta_node);
	*/
	return CYBERIADA_NO_ERROR;
}

/* the gFormat of an architecture, looked up before the keys are read */
static int cyberiada_xml_is_architecture(xmlNode* root)
{
	xmlNode* n;
	int found = 0;
	for (n = root->children; n && !found; n = n->next) {
		if (n->type == XML_ELEMENT_NODE && strcmp((const char*)n->name, GRAPHML_DATA_ELEMENT) == 0) {
			char* text = cyberiada_get_element_text(n);
			found = text && strcmp(text, CYBERIADA_ARCH_FORMAT) == 0;
			free(text);
		}
	}
	return found;
}

static int cyberiada_decode_arch_xml(xmlNode* root, CyberiadaDocument* doc, CyberiadaParserContext* ctx)
{
	GraphProcessorState gps = gpsInit;
	NodeStack* stack = NULL;
	int res;

	ctx->cyb_format = 1;
	if ((res = cyberiada_build_graphs(root->children, doc, &stack, &gps,
									  arch_processor_state_table,
									  arch_processor_state_table_size,
									  ctx)) != CYBERIADA_NO_ERROR) {
		node_stack_free(&stack);
		return res;
	}
	if (!node_stack_empty(&stack)) {
		ERROR("error with node stack\n");
		node_stack_free(&stack);
		return CYBERIADA_FORMAT_ERROR;
	}
	if (!doc->format || strcmp(doc->format, CYBERIADA_ARCH_FORMAT) != 0) {
		ERROR("The %s format tag not found\n", CYBERIADA_ARCH_FORMAT);
		return CYBERIADA_FORMAT_ERROR;
	}
	if (!doc->state_machines || !doc->state_machines->nodes) {
		ERROR("The architecture has no graph\n");
		return CYBERIADA_FORMAT_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_entry_doubles(CyberiadaNode* nodes, int strict_entries, int skip_empty)
{
	int res;
	CyberiadaNode *n;
	
	for (n = nodes; n; n = n->next) {
		if (n->actions) {
			if (strict_entries) {
				res = cyberiada_check_action_doubles(n->actions);
				if (res != CYBERIADA_NO_ERROR) {
					ERROR("error while checking action doubles in node %s\n", n->id);
					return res;
				}
			} else {
				res = cyberiada_join_action_doubles(&(n->actions));
				if (res != CYBERIADA_NO_ERROR) {
					ERROR("error while joining action doubles in node %s\n", n->id);
					return res;
				}
			}
			if (skip_empty) {
				res = cyberiada_remove_empty_actions(&(n->actions));
				if (res != CYBERIADA_NO_ERROR) {
					ERROR("error removing empty actions in node %s\n", n->id);
					return res;
				}				
			}
		}
		if (n->children) {
			res = cyberiada_check_entry_doubles(n->children, strict_entries, skip_empty);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}			
		}
	}	
	return CYBERIADA_NO_ERROR;	
}

static int cyberiada_check_graphml_ns(xmlNode* root, CyberiadaXMLFormat* format)
{
	xmlNs* ns;
	int graphml_found = 0;
	int yed_found = 0;
	if (!root || !(ns = root->nsDef)) {
		ERROR("bad GraphML XML NS: null ns ptr\n");
		return CYBERIADA_XML_ERROR;
	}
	do {
		if (strcmp((const char*)ns->href, GRAPHML_NAMESPACE_URI) == 0) {
			graphml_found = 1;
		} else if (strcmp((const char*)ns->href, GRAPHML_NAMESPACE_URI_YED) == 0) {
			yed_found = 1;
		}  
		ns = ns->next;
	} while (ns);
	if (!graphml_found) {
		ERROR("no GraphML XML NS href\n");
		return CYBERIADA_XML_ERROR;
	}
	if (*format == cybxmlUnknown) {
		if (yed_found) {
			*format = cybxmlYED;
		} else {
			*format = cybxmlCyberiada10;
		}
	} else if (*format == cybxmlYED && !yed_found) {
		ERROR("no GraphML YED NS href\n");
		return CYBERIADA_XML_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

/* drop the listed nodes with their edges (the repeated Lapki meta) */
static void cyberiada_drop_nodes(CyberiadaDocument* doc, CyberiadaList* list)
{
	CyberiadaList* item;

	for (item = list; item; item = item->next) {
		CyberiadaNode *node = (CyberiadaNode*)item->data, *root = node, **n;
		CyberiadaEdge **e, *edge;
		CyberiadaSM* sm;

		while (root->parent) root = root->parent;
		for (sm = doc->state_machines; sm && sm->nodes != root; sm = sm->next);
		if (!sm || !node->parent) {
			continue;
		}
		ERROR("warning: dropping the repeated meta node %s\n", node->id);
		for (n = &(node->parent->children); *n; n = &((*n)->next)) {
			if (*n == node) {
				*n = node->next;
				break;
			}
		}
		e = &(sm->edges);
		while (*e) {
			edge = *e;
			if ((edge->source_id && strcmp(edge->source_id, node->id) == 0) ||
				(edge->target_id && strcmp(edge->target_id, node->id) == 0)) {
				*e = edge->next;
				cyberiada_destroy_edge(edge);
			} else {
				e = &(edge->next);
			}
		}
		node->next = NULL;
		cyberiada_destroy_node(node);
	}
}

/* take the id/ parameter out of a Lapki component body */
static char* cyberiada_lapki_take_id(char* body)
{
	char *line = body, *eol, *s, *end, *id = NULL;

	while (line && *line) {
		eol = strchr(line, '\n');
		for (s = line; *s == ' ' || *s == '\t'; s++);
		if ((line - body < 2 || line[-2] == '\n') &&
			strncmp(s, CYBERIADA_COMPONENT_ID_PARAM, strlen(CYBERIADA_COMPONENT_ID_PARAM)) == 0) {
			s += strlen(CYBERIADA_COMPONENT_ID_PARAM);
			end = eol ? eol : s + strlen(s);
			while (s < end && isspace((unsigned char)*s)) s++;
			while (end > s && isspace((unsigned char)end[-1])) end--;
			id = (char*)malloc(end - s + 1);
			if (!id) return NULL;
			memcpy(id, s, end - s);
			id[end - s] = 0;
			/* the parameter goes with the blank lines after it */
			end = eol ? eol + 1 : line + strlen(line);
			while (*end == '\n' || *end == '\r') end++;
			memmove(line, end, strlen(end) + 1);
			return id;
		}
		line = eol ? eol + 1 : NULL;
	}
	return NULL;
}

static int cyberiada_title_is(const char* title, const char* name)
{
	size_t len = strlen(name);
	if (!title) return 0;
	while (*title == ' ' || *title == '\t') title++;
	if (strncmp(title, name, len) != 0) return 0;
	for (title += len; *title; title++) {
		if (!isspace((unsigned char)*title)) return 0;
	}
	return 1;
}

/* Lapki names a component CGML_COMPONENT with the id/ parameter in the body and
   links it to the meta node; a machine may come without a name */
static void cyberiada_lapki_document(CyberiadaDocument* doc, CyberiadaParserContext* ctx)
{
	CyberiadaSM *sm, *s;
	CyberiadaNode* n;
	CyberiadaEdge **e, *edge;

	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!sm->nodes) {
			continue;
		}
		if (!sm->nodes->title || !*(sm->nodes->title)) {
			ERROR("warning: the state machine %s named after its graph\n", sm->nodes->id);
			if (sm->nodes->title) free(sm->nodes->title);
			cyberiada_copy_string(&(sm->nodes->title), &(sm->nodes->title_len), sm->nodes->id);
			ctx->lapki = 1;
		}
		for (n = sm->nodes->children; n; n = n->next) {
			char *id, *title;
			if (n->type != cybNodeFormalComment ||
				!cyberiada_title_is(n->title, CYBERIADA_COMPONENT_NODE_TITLE) ||
				!n->comment_data || !n->comment_data->body ||
				!(id = cyberiada_lapki_take_id(n->comment_data->body))) {
				continue;
			}
			title = (char*)malloc(strlen(CYBERIADA_COMPONENT_NODE_TITLE) + strlen(id) + 2);
			if (title) {
				ERROR("warning: the component %s named %s %s\n", n->id, CYBERIADA_COMPONENT_NODE_TITLE, id);
				sprintf(title, "%s %s", CYBERIADA_COMPONENT_NODE_TITLE, id);
				free(n->title);
				n->title = title;
				n->title_len = strlen(title);
				n->comment_data->body_len = strlen(n->comment_data->body);
				ctx->lapki = 1;
			}
			free(id);
		}
		/* the meta node of any machine is not a comment subject */
		e = &(sm->edges);
		while (*e) {
			int meta_source = 0;
			edge = *e;
			for (s = doc->state_machines; s && !meta_source; s = s->next) {
				for (n = s->nodes ? s->nodes->children : NULL; n; n = n->next) {
					if (cyberiada_graph_node_is_meta(n) && edge->source_id &&
						strcmp(edge->source_id, n->id) == 0) {
						meta_source = 1;
						break;
					}
				}
			}
			if (meta_source) {
				ERROR("warning: dropping the meta edge %s\n", edge->id);
				*e = edge->next;
				cyberiada_destroy_edge(edge);
				ctx->lapki = 1;
			} else {
				e = &(edge->next);
			}
		}
	}
}

/* the Lapki IDE marks its documents with the lapkiVisual meta parameter */
static int cyberiada_lapki_meta(CyberiadaDocument* doc)
{
	CyberiadaMetaStringList* s;
	if (!doc->meta_info) {
		return 0;
	}
	for (s = doc->meta_info->strings; s; s = s->next) {
		if (s->name && strcmp(s->name, CYBERIADA_META_LAPKI_VISUAL) == 0) {
			return 1;
		}
	}
	return 0;
}

static int cyberiada_check_node_ids(CyberiadaNode* root, CyberiadaNode* nodes)
{
	CyberiadaNode *n;

	if (!nodes) {
		return CYBERIADA_NO_ERROR;
	}
	
	for (n = nodes; n; n = n->next) {
		if (cyberiada_graph_find_node_by_id(root, n->id) != n) {
			ERROR("Two nodes in the SM have the same id: %s\n", n->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (n->children) {
			int res = cyberiada_check_node_ids(root, n->children);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_pseudostates(CyberiadaNode* nodes, CyberiadaEdge* edges, int check_initial, int toplevel)
{
	CyberiadaNode *n, *init_n = NULL;
	CyberiadaEdge *e;
	size_t initial = 0, initial_edges = 0;

	if (!nodes) {
		return CYBERIADA_NO_ERROR;
	}
	
	if (!nodes->parent) {
		ERROR("Node %s has no parent\n", nodes->id);
		return CYBERIADA_BAD_PARAMETER;
	}
	
	for (n = nodes; n; n = n->next) {
		if (n->type == cybNodeInitial) {
			initial++;
			init_n = n;
		}
		if (n->children) {
			int res = cyberiada_check_pseudostates(n->children, edges, check_initial, 0);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("Error while checking pseudostates: %d\n", res);
				return res;
			}
		}
	}

	if (initial > 1) {
		ERROR("Too many initial pseudostates (%zu) inside the node %s\n", initial, nodes->parent->id);
		return CYBERIADA_FORMAT_ERROR;
	}

	if (init_n) {
		for (e = edges; e; e = e->next) {
			if (e->source && e->source == init_n) {
				initial_edges++;
			}
		}
		
		if (initial_edges > 1) {
			ERROR("Too many edges from the initial pseudostate %s: %zu\n", init_n->id, initial_edges);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	
	if (check_initial && toplevel) {
		if (initial != 1) {
			ERROR("SM should have single initial pseudostate on the top level\n");
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	
	return CYBERIADA_NO_ERROR;
}

/* the optional requirements checked on the resolved graph */
/* the words an event name cannot be (6.8.1) */
static const char* cyberiada_reserved_event_names[] = {
	"entry", "exit", "do", "propagate", "block", "defer", "else"
};

static int cyberiada_event_name_is_reserved(const char* name)
{
	size_t i;
	if (!name || !*name) {
		return 0;
	}
	for (i = 0; i < sizeof(cyberiada_reserved_event_names) / sizeof(const char*); i++) {
		if (strcmp(name, cyberiada_reserved_event_names[i]) == 0) {
			return 1;
		}
	}
	return 0;
}

/* the 6.8.1 / 6.8.2 constraints on the decoded actions of a node or an edge */
static int cyberiada_check_strict_actions(CyberiadaAction* actions, const char* owner_id, int edge)
{
	CyberiadaAction* a;
	for (a = actions; a; a = a->next) {
		if (a->type != cybActionTransition) {
			if (edge) {
				ERROR("The transition %s carries the %s block of a state\n",
					  owner_id, a->trigger ? a->trigger : "");
				return CYBERIADA_FORMAT_ERROR;
			}
			continue;
		}
		if (cyberiada_event_name_is_reserved(a->trigger)) {
			ERROR("The event name '%s' of %s is a reserved word\n", a->trigger, owner_id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (a->propagation == cybEventPropagationDefer) {
			if (edge) {
				ERROR("The transition %s defers an event; defer belongs to an internal transition\n",
					  owner_id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (a->behavior && *(a->behavior)) {
				ERROR("The deferred event of %s carries a behavior after defer\n", owner_id);
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if ((a->propagation == cybEventPropagationPropagate ||
					a->propagation == cybEventPropagationBlock) &&
				   (!a->trigger || !*(a->trigger))) {
			ERROR("The event handling keyword of %s has no event name\n", owner_id);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	if (!edge) {
		return cyberiada_check_action_doubles(actions);
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_actions_contain(CyberiadaAction* actions, const char* fragment)
{
	CyberiadaAction* a;
	for (a = actions; a; a = a->next) {
		if ((a->trigger && strstr(a->trigger, fragment)) ||
			(a->guard && strstr(a->guard, fragment)) ||
			(a->behavior && strstr(a->behavior, fragment))) {
			return 1;
		}
	}
	return 0;
}

/* the commented fragment is a substring of the subject's name or data (6.7) */
static int cyberiada_check_comment_fragment(CyberiadaEdge* e)
{
	const char* fragment = e->comment_subject->fragment;
	if (e->comment_subject->type == cybCommentSubjectNameFragment) {
		if (e->target_edge) {
			ERROR("The comment link %s names a fragment of the transition %s, which has no name\n",
				  e->id, e->target_edge->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (e->target && (!e->target->title || !strstr(e->target->title, fragment))) {
			ERROR("The comment link %s names the fragment '%s' absent from the name of %s\n",
				  e->id, fragment, e->target_id);
			return CYBERIADA_FORMAT_ERROR;
		}
		return CYBERIADA_NO_ERROR;
	}
	if (e->target_edge) {
		if (!cyberiada_actions_contain(e->target_edge->action, fragment)) {
			ERROR("The comment link %s names the fragment '%s' absent from the transition %s\n",
				  e->id, fragment, e->target_edge->id);
			return CYBERIADA_FORMAT_ERROR;
		}
	} else if (e->target) {
		if (e->target->type == cybNodeComment || e->target->type == cybNodeFormalComment) {
			if (!e->target->comment_data || !e->target->comment_data->body ||
				!strstr(e->target->comment_data->body, fragment)) {
				ERROR("The comment link %s names the fragment '%s' absent from the comment %s\n",
					  e->id, fragment, e->target_id);
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if (!cyberiada_actions_contain(e->target->actions, fragment)) {
			ERROR("The comment link %s names the fragment '%s' absent from the data of %s\n",
				  e->id, fragment, e->target_id);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_strict_edges(CyberiadaSM* sm)
{
	CyberiadaEdge *e, *e2;

	for (e = sm->edges; e; e = e->next) {
		if (e->type == cybEdgeComment) {
			/* the comment link starts in a comment node and is not a loop (6.7) */
			if (!e->source ||
				(e->source->type != cybNodeComment && e->source->type != cybNodeFormalComment)) {
				ERROR("The comment link %s does not start in a comment node\n", e->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (strcmp(e->source_id, e->target_id) == 0) {
				ERROR("The comment link %s is a self-loop\n", e->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			/* the link targets a node of the diagram, never a graph (6.7) */
			if (e->target && (e->target->type == cybNodeSM || e->target->type == cybNodeRegion)) {
				ERROR("The comment link %s targets the graph %s\n", e->id, e->target_id);
				return CYBERIADA_FORMAT_ERROR;
			}
			/* the commented transition is not a comment link itself (8.5) */
			if (e->target_edge && e->target_edge->type == cybEdgeComment) {
				ERROR("The comment link %s comments the comment link %s\n",
					  e->id, e->target_edge->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (e->comment_subject &&
				(e->comment_subject->type == cybCommentSubjectNameFragment ||
				 e->comment_subject->type == cybCommentSubjectDataFragment)) {
				/* the commented fragment is required (6.7) */
				if (!e->comment_subject->fragment || !*(e->comment_subject->fragment)) {
					ERROR("The comment link %s has no commented fragment\n", e->id);
					return CYBERIADA_FORMAT_ERROR;
				}
				/* the fragment link has no target point (9.1) */
				if (e->geometry_target_point) {
					ERROR("The fragment comment link %s has a target point\n", e->id);
					return CYBERIADA_FORMAT_ERROR;
				}
				if (cyberiada_check_comment_fragment(e) != CYBERIADA_NO_ERROR) {
					return CYBERIADA_FORMAT_ERROR;
				}
			}
			continue;
		}
		/* the event name, defer and the event handling keywords (6.8) */
		if (e->action && cyberiada_check_strict_actions(e->action, e->id, 1) != CYBERIADA_NO_ERROR) {
			return CYBERIADA_FORMAT_ERROR;
		}
		/* a single else transition leaves the node (6.3) */
		if (!e->action || !e->action->guard ||
			strcmp(e->action->guard, GRAPHML_CYB_ELSE_GUARD) != 0) {
			continue;
		}
		for (e2 = e->next; e2; e2 = e2->next) {
			if (e2->type == cybEdgeComment || e2->source != e->source ||
				!e2->action || !e2->action->guard ||
				strcmp(e2->action->guard, GRAPHML_CYB_ELSE_GUARD) != 0) {
				continue;
			}
			ERROR("Two else transitions leave the node %s\n", e->source_id);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the state machine of the document with the given graph id, if any */
static CyberiadaSM* cyberiada_find_sm_by_id(CyberiadaDocument* doc, const char* id)
{
	CyberiadaSM* sm;
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (sm->nodes && sm->nodes->id && strcmp(sm->nodes->id, id) == 0) {
			return sm;
		}
	}
	return NULL;
}

/* the points of a submachine state are named after the points of the referenced machine (8.1) */
static int cyberiada_check_submachine_points(CyberiadaDocument* doc, CyberiadaNode* n)
{
	CyberiadaSM* target;
	CyberiadaNode *point, *p;
	if (!n->link || !n->link->ref || !n->children) {
		return CYBERIADA_NO_ERROR;
	}
	target = cyberiada_find_sm_by_id(doc, n->link->ref);
	if (!target) {
		return CYBERIADA_NO_ERROR;  /* an external reference */
	}
	for (point = n->children; point; point = point->next) {
		int found = 0;
		if (!point->title) {
			continue;
		}
		for (p = target->nodes->children; p && !found; p = p->next) {
			found = (p->type == cybNodeEntryPoint || p->type == cybNodeExitPoint) &&
				p->title && strcmp(p->title, point->title) == 0;
		}
		if (!found) {
			ERROR("The point %s of the submachine state %s is not a point of the state machine %s\n",
				  point->id, n->id, n->link->ref);
			return CYBERIADA_FORMAT_ERROR;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_strict_nodes(CyberiadaDocument* doc, const char* sm_id, CyberiadaNode* nodes)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		/* the collapsed state keeps its regions (8.4) */
		if (n->collapsed_flag && !n->children) {
			ERROR("The collapsed node %s has no region subgraph\n", n->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		/* the entry and exit points carry a name (8.3.1) */
		if ((n->type == cybNodeEntryPoint || n->type == cybNodeExitPoint) &&
			(!n->title || !*(n->title))) {
			ERROR("The point %s has no name\n", n->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		/* the points of a multi-region state sit in its first region (8.3-5) */
		if (n->type == cybNodeCompositeState && n->children) {
			CyberiadaNode *r, *c;
			for (r = n->children->next; r; r = r->next) {
				for (c = r->children; c; c = c->next) {
					if (c->type == cybNodeEntryPoint || c->type == cybNodeExitPoint) {
						ERROR("The point %s of the node %s is not in the first region\n", c->id, n->id);
						return CYBERIADA_FORMAT_ERROR;
					}
				}
			}
		}
		if (n->type == cybNodeSubmachineState) {
			/* no behavior (8.1.2), no reference to the own machine (8.1.1), matching points (8.1) */
			if (n->actions) {
				ERROR("The submachine state %s carries a behavior\n", n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (n->link && n->link->ref && sm_id && strcmp(n->link->ref, sm_id) == 0) {
				ERROR("The submachine state %s references its own state machine %s\n", n->id, sm_id);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (cyberiada_check_submachine_points(doc, n) != CYBERIADA_NO_ERROR) {
				return CYBERIADA_FORMAT_ERROR;
			}
		} else if (n->actions &&
				   cyberiada_check_strict_actions(n->actions, n->id, 0) != CYBERIADA_NO_ERROR) {
			return CYBERIADA_FORMAT_ERROR;
		}
		/* the dynamic component declares its type (10.3) */
		if (cyberiada_graph_node_is_component(n)) {
			if (!n->comment_data || !n->comment_data->body ||
				cyberiada_check_component(n->comment_data->body) != CYBERIADA_NO_ERROR) {
				ERROR("The component node %s has no type parameter\n", n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
		}
		if (n->children) {
			int res = cyberiada_check_strict_nodes(doc, sm_id, n->children);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the names of the sibling states are unique, each region being a name space of its
   own (6.2); the formal names of the siblings are unique too (10.1) */
static int cyberiada_check_sibling_names(CyberiadaNode* nodes)
{
	CyberiadaNode *n, *prev;
	const int states = cybNodeSimpleState | cybNodeCompositeState | cybNodeSubmachineState;
	const int comments = cybNodeComment | cybNodeFormalComment;
	int res;

	for (n = nodes; n; n = n->next) {
		for (prev = nodes; prev != n; prev = prev->next) {
			if ((n->type & states) && (prev->type & states) &&
				n->title && *(n->title) && prev->title && strcmp(n->title, prev->title) == 0) {
				ERROR("The sibling states %s and %s have the same name '%s'\n",
					  prev->id, n->id, n->title);
				return CYBERIADA_FORMAT_ERROR;
			}
			if (!(n->type & comments) && !(prev->type & comments) &&
				n->formal_title && prev->formal_title &&
				strcmp(n->formal_title, prev->formal_title) == 0) {
				ERROR("The siblings %s and %s have the same formal name '%s'\n",
					  prev->id, n->id, n->formal_title);
				return CYBERIADA_FORMAT_ERROR;
			}
		}
		if (n->children && (res = cyberiada_check_sibling_names(n->children)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the formal names of the state machines are unique in the document (10.1) */
static int cyberiada_check_sm_formal_names(CyberiadaDocument* doc)
{
	CyberiadaSM *sm, *prev;

	for (sm = doc->state_machines; sm; sm = sm->next) {
		for (prev = doc->state_machines; prev != sm; prev = prev->next) {
			if (sm->nodes && sm->nodes->formal_title && prev->nodes && prev->nodes->formal_title &&
				strcmp(sm->nodes->formal_title, prev->nodes->formal_title) == 0) {
				ERROR("The state machines %s and %s have the same formal name '%s'\n",
					  prev->nodes->id, sm->nodes->id, sm->nodes->formal_title);
				return CYBERIADA_FORMAT_ERROR;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* a submachine state subgraph holds nothing but entry/exit points (8.1.2) */
static int cyberiada_check_submachine_nodes(CyberiadaNode* nodes)
{
	CyberiadaNode *n, *c;

	for (n = nodes; n; n = n->next) {
		if (n->type == cybNodeSubmachineState) {
			for (c = n->children; c; c = c->next) {
				if (c->type != cybNodeEntryPoint && c->type != cybNodeExitPoint) {
					ERROR("The submachine state %s contains a non entry/exit child %s\n",
						  n->id, c->id);
					return CYBERIADA_FORMAT_ERROR;
				}
			}
		}
		if (n->children) {
			int res = cyberiada_check_submachine_nodes(n->children);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static CyberiadaNode* cyberiada_find_component(CyberiadaNode* nodes, const char* title, const CyberiadaNode* skip)
{
	CyberiadaNode *n, *found;

	for (n = nodes; n; n = n->next) {
		if (n != skip && cyberiada_graph_node_is_component(n) && strcmp(n->title, title) == 0) {
			return n;
		}
		if (n->children && (found = cyberiada_find_component(n->children, title, skip))) {
			return found;
		}
	}
	return NULL;
}

/* the component identifier is unique among the components of its state machine (10.3-1) */
static int cyberiada_check_component_doubles(CyberiadaNode* root, CyberiadaNode* nodes)
{
	CyberiadaNode* n;

	for (n = nodes; n; n = n->next) {
		if (cyberiada_graph_node_is_component(n) && cyberiada_find_component(root, n->title, n)) {
			ERROR("The component '%s' is defined twice in the state machine %s\n", n->title, root->id);
			return CYBERIADA_FORMAT_ERROR;
		}
		if (n->children) {
			int res = cyberiada_check_component_doubles(root, n->children);
			if (res != CYBERIADA_NO_ERROR) {
				return res;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

/* the first node whose identifier is used in the other state machine too */
static CyberiadaNode* cyberiada_find_shared_node_id(CyberiadaNode* nodes, CyberiadaNode* other)
{
	CyberiadaNode *n, *found;

	for (n = nodes; n; n = n->next) {
		if (n->id && *(n->id) && cyberiada_graph_find_node_by_id(other, n->id)) {
			return n;
		}
		if (n->children && (found = cyberiada_find_shared_node_id(n->children, other))) {
			return found;
		}
	}
	return NULL;
}

/* the node identifiers are unique in the whole document (5.9-4) */
static int cyberiada_check_document_node_ids(CyberiadaDocument* doc)
{
	CyberiadaSM *sm, *prev;
	CyberiadaNode* n;

	for (sm = doc->state_machines; sm; sm = sm->next) {
		for (prev = doc->state_machines; sm->nodes && prev != sm; prev = prev->next) {
			if (prev->nodes && (n = cyberiada_find_shared_node_id(sm->nodes, prev->nodes))) {
				ERROR("Two nodes of the document have the same id: %s (state machines %s and %s)\n",
					  n->id, prev->nodes->id, sm->nodes->id);
				return CYBERIADA_FORMAT_ERROR;
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_check_graphs(CyberiadaDocument* doc, int skip_geometry, int check_initial,
								  int strict_entries, int skip_empty, int strict)
{
	int res = CYBERIADA_NO_ERROR;
	CyberiadaSM* sm;

	if(!doc) {
		return CYBERIADA_BAD_PARAMETER;
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (sm->nodes) {
			if ((res = cyberiada_check_pseudostates(sm->nodes->children, sm->edges, check_initial, 1)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has wrong structure - bad pseudostates\n", sm->nodes->id);
				break;
			}
			if ((res = cyberiada_check_submachine_nodes(sm->nodes->children)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has wrong structure - bad submachine subgraph\n", sm->nodes->id);
				break;
			}
			if (!skip_geometry &&
				(res = cyberiada_check_nodes_geometry(sm->nodes, doc->geometry_format)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has wrong structure - bad geometry\n", sm->nodes->id);
				break;
			}
			if (!skip_geometry && (res = cyberiada_check_edges_geometry(sm->edges)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has wrong structure - bad edge geometry\n", sm->nodes->id);
				break;
			}
			/* the strict mode forbids the doubles the loader would otherwise join (6.8.1) */
			if ((res = cyberiada_check_entry_doubles(sm->nodes, strict_entries || strict, skip_empty)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has doubles in the graph's entries\n", sm->nodes->id);
				break;
			}
			if ((res = cyberiada_check_node_ids(sm->nodes, sm->nodes)) != CYBERIADA_NO_ERROR) {
				ERROR("error: state machine %s has wrong structure - non unique state ids\n", sm->nodes->id);
				break;
			}
			if (strict) {
				if ((res = cyberiada_check_strict_nodes(doc, sm->nodes->id, sm->nodes)) != CYBERIADA_NO_ERROR) {
					ERROR("error: state machine %s has wrong nodes\n", sm->nodes->id);
					break;
				}
				if ((res = cyberiada_check_sibling_names(sm->nodes->children)) != CYBERIADA_NO_ERROR) {
					ERROR("error: state machine %s has wrong names\n", sm->nodes->id);
					break;
				}
				if ((res = cyberiada_check_strict_edges(sm)) != CYBERIADA_NO_ERROR) {
					ERROR("error: state machine %s has wrong edges\n", sm->nodes->id);
					break;
				}
				if ((res = cyberiada_check_component_doubles(sm->nodes, sm->nodes)) != CYBERIADA_NO_ERROR) {
					ERROR("error: state machine %s has wrong components\n", sm->nodes->id);
					break;
				}
			}
		}
	}
	if (res == CYBERIADA_NO_ERROR && strict) {
		res = cyberiada_check_document_node_ids(doc);
	}
	if (res == CYBERIADA_NO_ERROR && strict) {
		res = cyberiada_check_sm_formal_names(doc);
	}
	/* the EXT-FA rules belong to the strict mode: a lenient reader takes an improper
	   automaton as a draft (FA 5), cyberiada_check_fa_document lists its violations */
	if (res == CYBERIADA_NO_ERROR && strict && cyberiada_document_is_fa(doc)) {
		res = cyberiada_check_fa(doc);
	}
	return res;
}

static int cyberiada_update_metainfo_comment(CyberiadaDocument* doc)
{
	CyberiadaNode *sm_node, *first_node, *meta_node;
	if (!doc->state_machines) {
		/* empty doc */
		ERROR("At least one SM required\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	sm_node = doc->state_machines->nodes;
	if (!sm_node) {
		/* no SM graphs in the document */
		ERROR("At least one SM graph required\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	if (sm_node->type != cybNodeSM ||
		sm_node->next != NULL) {
		ERROR("Inconsistem SM node\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	first_node = sm_node->children; 
	if (cyberiada_graph_node_is_meta(first_node)) {
		if (first_node->comment_data) {
			if (first_node->comment_data->body) {
				free(first_node->comment_data->body);
				first_node->comment_data->body = NULL;
				first_node->comment_data->body_len = 0;
			}
		} else {
			first_node->comment_data = cyberiada_new_comment_data();
		}
		meta_node = first_node;
	} else {
		meta_node = cyberiada_new_node(CYBERIADA_META_NODE_DEFAULT_ID);
		meta_node->type = cybNodeFormalComment;
		meta_node->comment_data = cyberiada_new_comment_data();
		cyberiada_copy_string(&(meta_node->title),
							  &(meta_node->title_len),
							  CYBERIADA_META_NODE_TITLE);
		sm_node->children = meta_node;
		meta_node->next = first_node;
	}
	cyberiada_encode_meta(doc->meta_info,
						  &(meta_node->comment_data->body),
						  &(meta_node->comment_data->body_len));
	return CYBERIADA_NO_ERROR;
}

/* the architecture after its graphs are read: the connections, the identifiers, the
   geometry as a state machine has it (no layout) and, strict, the EXT-ARCH rules */
static int cyberiada_process_arch_document(CyberiadaDocument* doc, int flags, NamesList** nl)
{
	CyberiadaSM* sm;
	CyberiadaEdge* e;
	int res, declared_geometry;
	int skip_geometry = flags & CYBERIADA_FLAG_SKIP_GEOMETRY;
	const int no_layout = ~(CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY | CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY);

	for (sm = doc->state_machines; sm; sm = sm->next) {
		for (e = sm->edges; e; e = e->next) {
			if (e->type != cybEdgeComment) {
				e->type = cybEdgeConnection;
			}
		}
		if ((res = cyberiada_graphs_reconstruct_node_identifiers(sm->nodes, nl,
																 flags & CYBERIADA_FLAG_SIMPLIFY_IDS)) != CYBERIADA_NO_ERROR) {
			ERROR("error: cannot reconstruct graph nodes' indentifiers\n");
			return res;
		}
	}
	if ((res = cyberiada_graphs_reconstruct_edge_identifiers(doc, nl,
															 flags & CYBERIADA_FLAG_SIMPLIFY_IDS)) != CYBERIADA_NO_ERROR) {
		ERROR("error: cannot reconstruct graph edges' identifier\n");
		return res;
	}

	/* a CGML_META without a body: the empty metainformation */
	if (!doc->meta_info && cyberiada_find_meta_node(doc->state_machines->nodes->children)) {
		if (!(doc->meta_info = cyberiada_arch_new_meta())) {
			return CYBERIADA_MEMORY_ERROR;
		}
	}

	declared_geometry = (cyberiada_document_declared_geometry(doc, &(doc->geometry_format)) == CYBERIADA_NO_ERROR);
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!skip_geometry &&
			((res = cyberiada_check_nodes_geometry(sm->nodes, doc->geometry_format)) != CYBERIADA_NO_ERROR ||
			 (res = cyberiada_check_edges_geometry(sm->edges)) != CYBERIADA_NO_ERROR)) {
			ERROR("error: architecture %s has bad geometry\n", sm->nodes->id);
			return res;
		}
		if ((res = cyberiada_check_node_ids(sm->nodes, sm->nodes)) != CYBERIADA_NO_ERROR) {
			ERROR("error: architecture %s has non unique node ids\n", sm->nodes->id);
			return res;
		}
	}

	if (skip_geometry) {
		cyberiada_clean_document_geometry(doc);
	} else if (cyberiada_document_has_geometry(doc)) {
		if (doc->geometry_format != cybgeomFull) {
			cyberiada_size_loose_document_geometry(doc);
		}
		if ((res = cyberiada_import_document_geometry(doc, flags & no_layout, cybxmlCyberiada10)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (!declared_geometry) {
			doc->geometry_format = cybgeomFull;
		}
	} else {
		cyberiada_document_no_geometry(doc);
		doc->geometry_format = cybgeomNone;
	}

	if (flags & CYBERIADA_FLAG_STRICT) {
		return cyberiada_check_arch(doc);
	}
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * GraphML reader interface
 * ----------------------------------------------------------------------------- */
static int cyberiada_process_decode_sm_document(CyberiadaDocument* cyb_doc, xmlDoc* doc, CyberiadaXMLFormat format, int flags)
{
	int res;
	int skip_geometry = 0;
	int declared_geometry;
	xmlNode* root = NULL;
	CyberiadaSM* sm;
	NamesList* nl = NULL;
	int geom_flags;
	CyberiadaRegexps cyberiada_regexps;
	CyberiadaParserContext parser_ctx;

	if (format == cybxmlLapki) {
		format = cybxmlCyberiada10;
	}
	
	if (flags & CYBERIADA_FLAG_ROUND_GEOMETRY) {
		ERROR("Round geometry flag is not supported on import\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	skip_geometry = flags & CYBERIADA_FLAG_SKIP_GEOMETRY;
	if (skip_geometry &&
		(flags & ~CYBERIADA_FLAG_NON_GEOMETRY) != CYBERIADA_FLAG_SKIP_GEOMETRY) {
		ERROR("The skip geometry flag is not compatible with other geometry flags\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if (!skip_geometry) {

		geom_flags = flags & CYBERIADA_FLAG_NODES_GEOMETRY;
		if (!geom_flags) {
			/* set default nodes geometry flag */
			flags |= CYBERIADA_FLAG_NODES_CENTER_LOCAL_GEOMETRY;			
		} else if (geom_flags != CYBERIADA_FLAG_NODES_ABSOLUTE_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_NODES_LEFTTOP_LOCAL_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_NODES_CENTER_LOCAL_GEOMETRY) {
			ERROR("Single nodes geometry flag (abs, left-top, center) can be used at the same time\n");
			return CYBERIADA_BAD_PARAMETER;
		}

		geom_flags = flags & CYBERIADA_FLAG_EDGES_GEOMETRY;
		if (!geom_flags) {
			/* set default edges geometry flag */
			flags |= CYBERIADA_FLAG_EDGES_CENTER_LOCAL_GEOMETRY;			
		} else if (geom_flags != CYBERIADA_FLAG_EDGES_ABSOLUTE_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_EDGES_LEFTTOP_LOCAL_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_EDGES_CENTER_LOCAL_GEOMETRY) {
			ERROR("Single edges geometry flag (abs, left-top, center) can be used at the same time\n");
			return CYBERIADA_BAD_PARAMETER;
		}

		geom_flags = flags & CYBERIADA_FLAG_EDGES_PL_GEOMETRY;
		if (!geom_flags) {
			/* set default edges polylines geometry flag */
			flags |= CYBERIADA_FLAG_EDGES_PL_CENTER_LOCAL_GEOMETRY;			
		} else if (geom_flags != CYBERIADA_FLAG_EDGES_PL_ABSOLUTE_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_EDGES_PL_LEFTTOP_LOCAL_GEOMETRY &&
				   geom_flags != CYBERIADA_FLAG_EDGES_PL_CENTER_LOCAL_GEOMETRY) {
			ERROR("Single edge polylines geometry flag (abs, left-top, center) can be used at the same time\n");
			return CYBERIADA_BAD_PARAMETER;
		}

		geom_flags = flags & CYBERIADA_FLAG_EDGE_TYPE_GEOMETRY;
		if (!geom_flags) {
			/* set default edge geometry flag */
			flags |= CYBERIADA_FLAG_BORDER_EDGE_GEOMETRY;	
		} else if (geom_flags != CYBERIADA_FLAG_CENTER_EDGE_GEOMETRY &&
			  geom_flags != CYBERIADA_FLAG_BORDER_EDGE_GEOMETRY) {
			ERROR("Single geometry edge flag (border, center) can be used at the same time\n");
			return CYBERIADA_BAD_PARAMETER;
		}
	}
	
	cyberiada_init_sm_document(cyb_doc);
	res = cyberiada_init_action_regexps(&cyberiada_regexps, flags & CYBERIADA_FLAG_FLATTENED);
	if (res != CYBERIADA_NO_ERROR) {
		return res;
	}
	parser_ctx.regexps = &cyberiada_regexps;
	parser_ctx.key_map = NULL;
	parser_ctx.cyb_format = 0;
	parser_ctx.strict = flags & CYBERIADA_FLAG_STRICT;
	parser_ctx.data_node = NULL;
	parser_ctx.data_keys = 0;
	parser_ctx.unmarked_regions = NULL;
	parser_ctx.dropped_nodes = NULL;
	parser_ctx.lapki = 0;
	parser_ctx.arch = 0;
	parser_ctx.arch_graphs = NULL;
	
	do {

		/* get the root element node */
		root = xmlDocGetRootElement(doc);

		if (!root || strcmp((const char*)root->name, GRAPHML_GRAPHML_ELEMENT) != 0) {
			ERROR("error: could not find GraphML root node\n");
			res = CYBERIADA_XML_ERROR;
			break;
		}

		/* check whether the xml is graphml */
		if (cyberiada_check_graphml_ns(root, &format)) {
			ERROR("error: no valid graphml namespace\n");
			res = CYBERIADA_XML_ERROR;
			break;
		}

		cyb_doc->state_machines = cyberiada_new_sm();

		if (format == cybxmlCyberiada10 && cyberiada_xml_is_architecture(root)) {
			/* an architecture is read only on request: a state machine reader never
			   takes it for a machine */
			if (!(flags & CYBERIADA_FLAG_ARCHITECTURE)) {
				ERROR("The document is an architecture (%s): read it with CYBERIADA_FLAG_ARCHITECTURE\n",
					  CYBERIADA_ARCH_FORMAT);
				res = CYBERIADA_FORMAT_ERROR;
				break;
			}
			parser_ctx.arch = 1;
			if ((res = cyberiada_decode_arch_xml(root, cyb_doc, &parser_ctx)) == CYBERIADA_NO_ERROR) {
				res = cyberiada_process_arch_document(cyb_doc, flags, &nl);
			}
			break;
		}
		
		/* DEBUG("reading format %d\n", format); */
		if (format == cybxmlYED) {
			res = cyberiada_decode_yed_xml(root, cyb_doc, &parser_ctx);
		} else if (format == cybxmlCyberiada10) {
			res = cyberiada_decode_cyberiada_xml(root, cyb_doc, &parser_ctx);
		} else {
			ERROR("error: unsupported GraphML format of file\n");
			res = CYBERIADA_XML_ERROR;
			break;
		}

		if (res != CYBERIADA_NO_ERROR) {
			break;
		}

		if (format == cybxmlCyberiada10 && !(flags & CYBERIADA_FLAG_STRICT)) {
			cyberiada_lapki_document(cyb_doc, &parser_ctx);
		}
		cyberiada_drop_nodes(cyb_doc, parser_ctx.dropped_nodes);

		for (sm = cyb_doc->state_machines; sm; sm = sm->next) {
			if ((res = cyberiada_graphs_reconstruct_node_identifiers(sm->nodes,
																	 &nl,
																	 flags & CYBERIADA_FLAG_SIMPLIFY_IDS)) != CYBERIADA_NO_ERROR) {
				ERROR("error: cannot reconstruct graph nodes' indentifiers\n");
				break;
			}
		}
		
		if ((res = cyberiada_graphs_reconstruct_edge_identifiers(cyb_doc,
																 &nl,
																 flags & CYBERIADA_FLAG_SIMPLIFY_IDS)) != CYBERIADA_NO_ERROR) {
			ERROR("error: cannot reconstruct graph edges' identifier\n");
			break;
		}

		if (format == cybxmlCyberiada10 && !(flags & CYBERIADA_FLAG_STRICT) &&
			!(flags & CYBERIADA_FLAG_SKIP_GEOMETRY)) {
			/* the non-strict mode reads the geometry of the Arena and Lapki dialects */
			int changed = 0;
			if (cyberiada_regexps.arena_legacy) {
				cyberiada_arena_document_geometry(cyb_doc);
			}
			cyberiada_lapki_document_geometry(cyb_doc, &changed);
			if (changed) {
				parser_ctx.lapki = 1;
			}
		}

		if (cyberiada_regexps.arena_legacy ||
			(!(flags & CYBERIADA_FLAG_STRICT) && (parser_ctx.lapki || cyberiada_lapki_meta(cyb_doc)))) {
			if (cyb_doc->format) {
				free(cyb_doc->format);
			}
			cyberiada_copy_string(&(cyb_doc->format),
								  &(cyb_doc->format_len),
								  cyberiada_regexps.arena_legacy ? CYBERIADA_FORMAT_ARENA : CYBERIADA_FORMAT_LAPKI);
		}

		if (!(flags & CYBERIADA_FLAG_SKIP_GEOMETRY) &&
			(flags & (CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY | CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY))) {
			/* malformed geometry is dropped and rebuilt by the reconstruction */
			for (sm = cyb_doc->state_machines; sm; sm = sm->next) {
				cyberiada_repair_nodes_geometry(sm->nodes);
				cyberiada_repair_edges_geometry(sm->edges);
			}
		}

		/* the declared geometry format sets the strictness of the geometry checks (7.1) */
		declared_geometry = (cyberiada_document_declared_geometry(cyb_doc,
																 &(cyb_doc->geometry_format)) == CYBERIADA_NO_ERROR);

		res = cyberiada_check_graphs(cyb_doc,
									 flags & CYBERIADA_FLAG_SKIP_GEOMETRY,
									 flags & CYBERIADA_FLAG_CHECK_INITIAL,
									 flags & CYBERIADA_FLAG_STRICT_ACTION_ENTRIES,
									 flags & CYBERIADA_FLAG_SKIP_EMPTY_BEHAVIOR,
									 flags & CYBERIADA_FLAG_STRICT);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while checking graphs\n");
			break;
		}

		if (res == CYBERIADA_NO_ERROR) {
			if (flags & CYBERIADA_FLAG_SKIP_GEOMETRY) {
				cyberiada_clean_document_geometry(cyb_doc);
			} else if (cyberiada_document_has_geometry(cyb_doc) ||
					   flags & (CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY | CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY)) {
				if (cyb_doc->geometry_format != cybgeomFull) {
					/* the base format leaves the rect size to the consumer (7.2.2) */
					cyberiada_size_loose_document_geometry(cyb_doc);
				}
				cyberiada_import_document_geometry(cyb_doc, flags, format);
				if (!declared_geometry) {
					cyb_doc->geometry_format = cybgeomFull;
				}
			} else {
				/* document has no geometry */
				cyberiada_document_no_geometry(cyb_doc);
				cyb_doc->geometry_format = cybgeomNone;	
			}
		}

		if (flags & CYBERIADA_FLAG_SKIP_META) {
			/* skip metainformation */
			cyberiada_skip_meta(cyb_doc);
			cyberiada_update_metainfo_comment(cyb_doc);

			/* restore default format name */
			if (!cyb_doc->format || strcmp(cyb_doc->format, CYBERIADA_FORMAT_CYBERIADAML) != 0) {
				if (cyb_doc->format) {
					free(cyb_doc->format);
				}
				cyberiada_copy_string(&(cyb_doc->format),
									  &(cyb_doc->format_len),
									  CYBERIADA_FORMAT_CYBERIADAML);
			}
		}
		
	} while(0);

	cyberiada_free_name_list(&nl);
	cyberiada_parser_free_key_map(&parser_ctx);
	cyberiada_free_action_regexps(&cyberiada_regexps);
	
    return res;	
}

static int cyberiada_detect_flattened_file(const char* filename, int* flattened)
{
	FILE* f;
	
	if (!filename || !flattened) {
		return CYBERIADA_BAD_PARAMETER;
	}

	f = cyberiada_fopen(filename, "rb");
	if (!f) {
		return CYBERIADA_XML_ERROR;
	}

	*flattened = 1;
	
	while (!feof(f)) {
		char buffer[2];
		size_t r;
		r = fread(buffer, 1, 2, f);
		if (r < 2) break;
		if (isspace((unsigned char)(buffer[0])) && isspace((unsigned char)(buffer[1]))) {
			*flattened = 0;
			break;
		}
	}
	
	fclose(f);
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_detect_flattened_buffer(const char* buffer, size_t buffer_size, int* flattened)
{
	size_t i;
	
	if (!buffer || !flattened) {
		return CYBERIADA_BAD_PARAMETER;
	}

	*flattened = 1;
	
	for (i = 0; i + 1 < buffer_size; i += 2) {
		if (isspace((unsigned char)(buffer[i])) && isspace((unsigned char)(buffer[i + 1]))) {
			*flattened = 0;
			break;
		}
	}
	
	return CYBERIADA_NO_ERROR;
}

int cyberiada_read_sm_document(CyberiadaDocument* cyb_doc, const char* filename,
							   CyberiadaXMLFormat format, int flags)
{
	int res;
	xmlDoc* doc = NULL;
	xmlInitParser();

	if (format != cybxmlCyberiada10) {
		int flattened = 0;
		if ((res = cyberiada_detect_flattened_file(filename, &flattened)) != CYBERIADA_NO_ERROR) {
			ERROR("error: could not read file %s\n", filename);
			return res;
		}
		if (flattened) flags |= CYBERIADA_FLAG_FLATTENED;
	}
	
	/* parse the file and get the DOM */
	if ((doc = xmlReadFile(filename, NULL, 0)) == NULL) {
		ERROR("error: could not parse file %s\n", filename);
		return CYBERIADA_XML_ERROR;
	}

	res = cyberiada_process_decode_sm_document(cyb_doc, doc, format, flags);
	
	if (doc) {
		xmlFreeDoc(doc);
	}
	return res;
}

int cyberiada_decode_sm_document(CyberiadaDocument* cyb_doc, const char* buffer, size_t buffer_size,
								 CyberiadaXMLFormat format, int flags)
{
	int res;
	xmlDoc* doc = NULL;
	xmlInitParser();

	if (format != cybxmlCyberiada10) {
		int flattened = 0;
		if ((res = cyberiada_detect_flattened_buffer(buffer, buffer_size, &flattened)) != CYBERIADA_NO_ERROR) {
			ERROR("error: could not read buffer\n");
			return res;
		}
		if (flattened) flags |= CYBERIADA_FLAG_FLATTENED;
	}
	
	/* parse the file and get the DOM */
	if ((doc = xmlReadMemory(buffer, (int)buffer_size, XML_READMEMORY_BASENAME, NULL, 0)) == NULL) {
		ERROR("error: could not read buffer\n");
		return CYBERIADA_XML_ERROR;
	}

	res = cyberiada_process_decode_sm_document(cyb_doc, doc, format, flags);
	
	if (doc) {
		xmlFreeDoc(doc);
	}
	return res;
}

/* -----------------------------------------------------------------------------
 * CyberiadaML format writer
 * ----------------------------------------------------------------------------- */

static int cyberiada_write_action_text(xmlTextWriterPtr writer, CyberiadaAction* action)
{
	int res;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	buffer[buffer_len - 1] = 0;
	
	while (action) {

		if (action->type != cybActionTransition || *(action->trigger) || *(action->behavior) || *(action->guard)) { 
			if (action->type != cybActionTransition) {
				if (action->type == cybActionEntry) {
					XML_WRITE_TEXT(writer, "entry/");
				} else if (action->type == cybActionExit) {
					XML_WRITE_TEXT(writer, "exit/");
				} else if (action->type == cybActionDo) {
					XML_WRITE_TEXT(writer, "do/");
				} else {
					ERROR("Bad action type %d", action->type);
					return CYBERIADA_ASSERT;
				}
			} else {
				/* the trigger, guard and behavior have no length limit */
				const char* prop = cyberiada_propagation_str(action->propagation);
				if (*(action->trigger)) {
					XML_WRITE_TEXT(writer, action->trigger);
				}
				if (*(action->guard)) {
					if (*(action->trigger)) {
						XML_WRITE_TEXT(writer, " ");
					}
					XML_WRITE_TEXT(writer, "[");
					XML_WRITE_TEXT(writer, action->guard);
					XML_WRITE_TEXT(writer, "]");
				}
				if (prop && action->propagation != cybEventPropagationDefer) {
					if (*(action->trigger) || *(action->guard)) {
						XML_WRITE_TEXT(writer, " ");
					}
					XML_WRITE_TEXT(writer, prop);
				}
				XML_WRITE_TEXT(writer, "/");
				if (prop && action->propagation == cybEventPropagationDefer) {
					XML_WRITE_TEXT(writer, " ");
					XML_WRITE_TEXT(writer, prop);
				}
			}
			if (action->next || *(action->behavior)) {
				XML_WRITE_TEXT(writer, "\n");
		
				if (*(action->behavior)) {
					XML_WRITE_TEXT(writer, action->behavior);
					XML_WRITE_TEXT(writer, "\n");
				}
				
				if (action->next) {
					XML_WRITE_TEXT(writer, "\n");
				}
			}
		}

		action = action->next;
	}

	return CYBERIADA_NO_ERROR;
}

/* the Berloga edge action text: trigger / [guard] behavior */
static int cyberiada_write_action_text_legacy(xmlTextWriterPtr writer, CyberiadaAction* action)
{
	int res;

	while (action) {
		if (action->type != cybActionTransition) {
			ERROR("Bad legacy edge action type %d", action->type);
			return CYBERIADA_ASSERT;
		}
		if (*(action->trigger)) {
			XML_WRITE_TEXT(writer, action->trigger);
		}
		XML_WRITE_TEXT(writer, "/");
		if (*(action->guard)) {
			XML_WRITE_TEXT(writer, "[");
			XML_WRITE_TEXT(writer, action->guard);
			XML_WRITE_TEXT(writer, "]");
		}
		if (*(action->behavior)) {
			XML_WRITE_TEXT(writer, " ");
			XML_WRITE_TEXT(writer, action->behavior);
		}
		XML_WRITE_TEXT(writer, "\n");
		action = action->next;
	}

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_geometry_rect_cyberiada(xmlTextWriterPtr writer, CyberiadaRect* rect, int indent)
{
	int res;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	buffer[buffer_len - 1] = 0;

	XML_WRITE_OPEN_E_I(writer, GRAPHML_RECT_ELEMENT, indent);
	snprintf(buffer, buffer_len - 1, "%lf", rect->x);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_X_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->y);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_Y_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->width);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_WIDTH_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->height);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_HEIGHT_ATTRIBUTE, buffer);
	XML_WRITE_CLOSE_E(writer);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_geometry_point_cyberiada(xmlTextWriterPtr writer, CyberiadaPoint* point, int indent)
{
	int res;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	buffer[buffer_len - 1] = 0;

	XML_WRITE_OPEN_E_I(writer, GRAPHML_POINT_ELEMENT, indent);
	snprintf(buffer, buffer_len - 1, "%lf", point->x);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_X_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", point->y);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_Y_ATTRIBUTE, buffer);
	XML_WRITE_CLOSE_E(writer);

	return CYBERIADA_NO_ERROR;
}

/* the records of an architecture element, level or connection: the dData body */
static int cyberiada_write_records_cyberiada(xmlTextWriterPtr writer, const CyberiadaMetaStringList* records,
											 int indent)
{
	int res, written;
	char* text = NULL;

	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_DATA);
	if ((res = cyberiada_arch_encode_records(records, &text)) != CYBERIADA_NO_ERROR) {
		return res;
	}
	written = xmlTextWriterWriteString(writer, (const xmlChar *)(text ? text : ""));
	free(text);
	if (written < 0) {
		ERROR("xml text error %d\n", written);
		return CYBERIADA_XML_ERROR;
	}
	XML_WRITE_CLOSE_E(writer);
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_node_cyberiada(xmlTextWriterPtr writer, CyberiadaNode* node, int indent)
{
	int res, found;
	CyberiadaNode* cur_node;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	size_t i;

	if (node->type == cybNodeRegion) {
		/* the region graph element */
		XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, indent);
		snprintf(buffer, buffer_len - 1, "%s", node->id);
		buffer[buffer_len - 1] = 0;
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, buffer);
		XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);
		/* each of two or more regions starts with the dRegion key (6.5-5) */
		if (node->parent && node->parent->children && node->parent->children->next) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_REGION);
			XML_WRITE_CLOSE_E(writer);
		}

		if (node->geometry_rect) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
			if ((res = cyberiada_write_geometry_rect_cyberiada(writer,
															   node->geometry_rect,
															   indent + 2)) != CYBERIADA_NO_ERROR) {
				ERROR("Cannot write node %s geometry rect\n", node->id);
				return res;
			}
			XML_WRITE_CLOSE_E_I(writer, indent + 1);
		}

		for (cur_node = node->children; cur_node; cur_node = cur_node->next) {
			res = cyberiada_write_node_cyberiada(writer, cur_node, indent + 1);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", cur_node->id);
				return CYBERIADA_XML_ERROR;
			}
		}
		
		XML_WRITE_CLOSE_E_I(writer, indent);

		return CYBERIADA_NO_ERROR;
	}
	
	XML_WRITE_OPEN_E_I(writer, GRAPHML_NODE_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, node->id);

	if (node->type == cybNodeSM) {
		ERROR("Embedded SM node %s not supported\n", node->id);
		return CYBERIADA_BAD_PARAMETER;		
	} else if (node->type == cybNodeComment || node->type == cybNodeFormalComment) {

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COMMENT);
		if (node->type == cybNodeFormalComment) {
			XML_WRITE_TEXT(writer, GRAPHML_CYB_COMMENT_FORMAL);
		} else {
			XML_WRITE_TEXT(writer, GRAPHML_CYB_COMMENT_INFORMAL);
		}
		XML_WRITE_CLOSE_E(writer);
	
	} else if (node->type == cybNodeSubmachineState) {

		if (!node->link || !node->link->ref) {
			ERROR("Submachine state %s has no link\n", node->id);
			return CYBERIADA_BAD_PARAMETER;
		}
		
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_SUBMACHINE);
		XML_WRITE_TEXT(writer, node->link->ref);
		XML_WRITE_CLOSE_E(writer);
		
	} else if (node->type != cybNodeSimpleState && node->type != cybNodeCompositeState) {

		found = 0;
		for (i = 0; i < cyberiada_vertexes_count; i++) {
			if (node->type == cyberiada_vertexes[i].type) {
				XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
				XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_VERTEX);
				XML_WRITE_TEXT(writer, cyberiada_vertexes[i].name);
				XML_WRITE_CLOSE_E(writer);
				found = 1;
				break;
			}
		}
		if (!found) {
			ERROR("Unsupported node type %d\n", node->type);
			return CYBERIADA_BAD_PARAMETER;
		}
	}

	if (node->title) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_NAME);
		XML_WRITE_TEXT(writer, node->title);
		XML_WRITE_CLOSE_E(writer);		
	}

	if (node->formal_title) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_FORMAL_NAME);
		XML_WRITE_TEXT(writer, node->formal_title);
		XML_WRITE_CLOSE_E(writer);		
	}

	if (node->collapsed_flag) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COLLAPSED);
		XML_WRITE_CLOSE_E(writer);		
	}
	
	if ((node->type == cybNodeComment || node->type == cybNodeFormalComment) && node->comment_data) {
		if (node->comment_data->body) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_DATA);
			XML_WRITE_TEXT(writer, node->comment_data->body);
			XML_WRITE_CLOSE_E(writer);
		}
		if (node->comment_data->markup) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_MARKUP);
			XML_WRITE_TEXT(writer, node->comment_data->markup);
			XML_WRITE_CLOSE_E(writer);
		}
	}

	if (node->actions) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_DATA);
		if ((res = cyberiada_write_action_text(writer, node->actions)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		XML_WRITE_CLOSE_E(writer);
	}

	if (node->geometry_rect) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		if ((res = cyberiada_write_geometry_rect_cyberiada(writer,
														   node->geometry_rect,
														   indent + 2)) != CYBERIADA_NO_ERROR) {
			ERROR("Cannot write node %s geometry rect\n", node->id);
			return res;
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (node->geometry_point) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		if ((res = cyberiada_write_geometry_point_cyberiada(writer,
															node->geometry_point,
															indent + 2)) != CYBERIADA_NO_ERROR) {
			ERROR("Cannot write node %s geometry point\n", node->id);
			return res;
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (node->color) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COLOR);
		XML_WRITE_TEXT(writer, node->color);
		XML_WRITE_CLOSE_E(writer);		
	}

	if (node->type == cybNodeCompositeState) {
		/* every region of the composite state is a subgraph (6.5-5) */
		if (!node->children) {
			ERROR("no region subnode of the composite node %s\n", node->id);
			return CYBERIADA_XML_ERROR;
		}
		for (cur_node = node->children; cur_node; cur_node = cur_node->next) {
			res = cyberiada_write_node_cyberiada(writer, cur_node, indent + 1);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", cur_node->id);
				return CYBERIADA_XML_ERROR;
			}
		}
	}

	if (node->type == cybNodeSubmachineState && node->children) {
		/* the entry/exit subgraph (8.1.1): a bare graph without keys */
		snprintf(buffer, buffer_len - 1, "%s:", node->id);
		buffer[buffer_len - 1] = 0;
		XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, buffer);
		XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);
		for (cur_node = node->children; cur_node; cur_node = cur_node->next) {
			res = cyberiada_write_node_cyberiada(writer, cur_node, indent + 2);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", cur_node->id);
				return CYBERIADA_XML_ERROR;
			}
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	XML_WRITE_CLOSE_E_I(writer, indent);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_edge_cyberiada(xmlTextWriterPtr writer, CyberiadaEdge* edge, int indent, int lapki)
{
	int res;
/*	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer) - 1;*/
	CyberiadaPolyline* pl;

	if (!edge->id) {
		ERROR("SM edge %s -> %s w/o id\n", edge->source_id, edge->target_id);
		return CYBERIADA_BAD_PARAMETER;				
	}
	
	XML_WRITE_OPEN_E_I(writer, GRAPHML_EDGE_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, edge->id);
	XML_WRITE_ATTR(writer, GRAPHML_SOURCE_ATTRIBUTE, edge->source_id);
	XML_WRITE_ATTR(writer, GRAPHML_TARGET_ATTRIBUTE, edge->target_id);

	if (edge->records) {
		if ((res = cyberiada_write_records_cyberiada(writer, edge->records, indent + 1)) != CYBERIADA_NO_ERROR) {
			return res;
		}
	} else if (edge->action) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_DATA);
		if (lapki && edge->source && edge->source->type == cybNodeInitial && !edge->action->next &&
			!*(edge->action->trigger) && !*(edge->action->guard)) {
			/* Lapki writes the behavior of the initial transition alone */
			if (*(edge->action->behavior)) {
				XML_WRITE_TEXT(writer, edge->action->behavior);
				XML_WRITE_TEXT(writer, "\n");
			}
		} else if ((res = cyberiada_write_action_text(writer, edge->action)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		XML_WRITE_CLOSE_E(writer);
	}

	if (edge->type == cybEdgeComment && edge->comment_subject) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COMMENT_SUBJECT);
		if (edge->comment_subject->type == cybCommentSubjectNameFragment) {
			XML_WRITE_TEXT(writer, GRAPHML_CYB_KEY_NAME);
		} else if (edge->comment_subject->type == cybCommentSubjectDataFragment) {
			XML_WRITE_TEXT(writer, GRAPHML_CYB_KEY_DATA);
		}
		XML_WRITE_CLOSE_E(writer);
		
		if (edge->comment_subject->fragment) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COMMENT_CHUNK);
			XML_WRITE_TEXT(writer, edge->comment_subject->fragment);
			XML_WRITE_CLOSE_E(writer);
		}
	}
	
	/* XML_WRITE_OPEN_E_I(writer, GRAPHML_YED_PATHNODE, indent + 3); */
	/* if (edge->geometry_source_point && edge->geometry_target_point) {	 */
	/* 	snprintf(buffer, buffer_len, "%lf", edge->geometry_source_point->x); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE, buffer); */
	/* 	snprintf(buffer, buffer_len, "%lf", edge->geometry_source_point->y); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE, buffer); */
	/* 	snprintf(buffer, buffer_len, "%lf", edge->geometry_target_point->x); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE, buffer); */
	/* 	snprintf(buffer, buffer_len, "%lf", edge->geometry_target_point->y); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE, buffer); */
	/* } else { */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE, "0"); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE, "0"); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE, "0"); */
	/* 	XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE, "0"); */
	/* } */

	if (edge->geometry_polyline) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		pl = edge->geometry_polyline;
		do {
			cyberiada_write_geometry_point_cyberiada(writer, &(pl->point), indent + 2);
			pl = pl->next;
		} while (pl);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}
	
	if (edge->geometry_source_point) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_SOURCE_POINT);
		cyberiada_write_geometry_point_cyberiada(writer, edge->geometry_source_point, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (edge->geometry_target_point) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_TARGET_POINT);
		cyberiada_write_geometry_point_cyberiada(writer, edge->geometry_target_point, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (edge->geometry_label_point) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_LABEL_GEOMETRY);
		cyberiada_write_geometry_point_cyberiada(writer, edge->geometry_label_point, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (edge->geometry_label_rect) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_LABEL_GEOMETRY);
		cyberiada_write_geometry_rect_cyberiada(writer, edge->geometry_label_rect, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	if (edge->color) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_COLOR);
		XML_WRITE_TEXT(writer, edge->color);
		XML_WRITE_CLOSE_E(writer);
	}
	
	XML_WRITE_CLOSE_E_I(writer, indent);
	
	return CYBERIADA_NO_ERROR;	
}

static int cyberiada_write_sm_cyberiada(CyberiadaSM* sm, xmlTextWriterPtr writer, int lapki)
{
	int res;
	CyberiadaNode* cur_node;
	CyberiadaEdge* cur_edge;

	if (!sm->nodes) {
		ERROR("SM node is required\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	if (!sm->nodes->id) {
		ERROR("SM node id is required\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	/* the root graph element */
	XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, 1);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, sm->nodes->id);
	XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);

	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_STATE_MACHINE);
	XML_WRITE_CLOSE_E(writer);

	/* the SM name is optional in the standard */
	if (sm->nodes->title) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_NAME);
		XML_WRITE_TEXT(writer, sm->nodes->title);
		XML_WRITE_CLOSE_E(writer);
	}

	if (sm->nodes->formal_title) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_FORMAL_NAME);
		XML_WRITE_TEXT(writer, sm->nodes->formal_title);
		XML_WRITE_CLOSE_E(writer);
	}

	if (sm->nodes->geometry_rect) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		if ((res = cyberiada_write_geometry_rect_cyberiada(writer,
														   sm->nodes->geometry_rect,
														   3)) != CYBERIADA_NO_ERROR) {
			ERROR("Cannot write SM %s geometry rect\n", sm->nodes->id);
			return CYBERIADA_XML_ERROR;
		}
		XML_WRITE_CLOSE_E_I(writer, 2);
	}
	
	/* write nodes */
	for (cur_node = sm->nodes->children; cur_node; cur_node = cur_node->next) {
		res = cyberiada_write_node_cyberiada(writer, cur_node, 2);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while writing node %s\n", cur_node->id);
			return CYBERIADA_XML_ERROR;
		}
	}
		
	/* write edges */
	for (cur_edge = sm->edges; cur_edge; cur_edge = cur_edge->next) {
		res = cyberiada_write_edge_cyberiada(writer, cur_edge, 2, lapki);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while writing edge %s\n", cur_edge->id);
			return CYBERIADA_XML_ERROR;
		}
	}

	XML_WRITE_CLOSE_E_I(writer, 1);
	
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * The architecture writer (EXT-ARCH)
 * ----------------------------------------------------------------------------- */

static int cyberiada_write_data_text(xmlTextWriterPtr writer, const char* key, const char* text, int indent)
{
	int res;
	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, key);
	if (text) {
		XML_WRITE_TEXT(writer, text);
	}
	XML_WRITE_CLOSE_E(writer);
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_arch_node_cyberiada(xmlTextWriterPtr writer, CyberiadaNode* node, int indent)
{
	int res = CYBERIADA_NO_ERROR;
	size_t i;
	CyberiadaNode* child;
	const char* vertex = NULL;
	char buffer[MAX_STR_LEN];

	XML_WRITE_OPEN_E_I(writer, GRAPHML_NODE_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, node->id);
	/* a libxml2 write that flushes returns the bytes it wrote, not an error */
	res = CYBERIADA_NO_ERROR;

	if (node->type == cybNodeComment || node->type == cybNodeFormalComment) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_COMMENT,
										node->type == cybNodeFormalComment ?
										GRAPHML_CYB_COMMENT_FORMAL : GRAPHML_CYB_COMMENT_INFORMAL, indent + 1);
	} else if (node->type == cybNodePort) {
		vertex = GRAPHML_CYB_GRAPH_VERTEX_PORT;
	} else if (node->type == cybNodeJunction) {
		vertex = GRAPHML_CYB_GRAPH_VERTEX_JUNCTION;
	} else if (node->type != cybNodeElement && node->type != cybNodeLevel) {
		/* a pseudostate of a draft */
		for (i = 0; i < cyberiada_vertexes_count; i++) {
			if (node->type == cyberiada_vertexes[i].type) {
				vertex = cyberiada_vertexes[i].name;
				break;
			}
		}
		if (!vertex) {
			ERROR("Unsupported architecture node type %d\n", node->type);
			return CYBERIADA_BAD_PARAMETER;
		}
	}
	if (res == CYBERIADA_NO_ERROR && vertex) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_VERTEX, vertex, indent + 1);
	}
	if (res == CYBERIADA_NO_ERROR && node->title) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_NAME, node->title, indent + 1);
	}
	/* the state machine keys of a draft, as it was read */
	if (res == CYBERIADA_NO_ERROR && node->formal_title) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_FORMAL_NAME, node->formal_title, indent + 1);
	}
	if (res == CYBERIADA_NO_ERROR && node->collapsed_flag) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_COLLAPSED, NULL, indent + 1);
	}
	if (res == CYBERIADA_NO_ERROR && node->link && node->link->ref) {
		res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_SUBMACHINE, node->link->ref, indent + 1);
	}
	if (res == CYBERIADA_NO_ERROR && (node->type == cybNodeComment || node->type == cybNodeFormalComment)) {
		if (node->comment_data && node->comment_data->body) {
			res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_DATA, node->comment_data->body, indent + 1);
		}
		if (res == CYBERIADA_NO_ERROR && node->comment_data && node->comment_data->markup) {
			res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_MARKUP, node->comment_data->markup, indent + 1);
		}
	} else if (res == CYBERIADA_NO_ERROR && node->records) {
		res = cyberiada_write_records_cyberiada(writer, node->records, indent + 1);
	}
	if (res != CYBERIADA_NO_ERROR) {
		return res;
	}

	if (node->geometry_rect) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		if ((res = cyberiada_write_geometry_rect_cyberiada(writer, node->geometry_rect, indent + 2)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}
	if (node->geometry_point) {
		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
		if ((res = cyberiada_write_geometry_point_cyberiada(writer, node->geometry_point, indent + 2)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}
	if (node->color && (res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_COLOR, node->color, indent + 1)) != CYBERIADA_NO_ERROR) {
		return res;
	}

	if (node->children) {
		/* the nested graph of an element (its ports) or a level: a bare graph without keys */
		snprintf(buffer, sizeof(buffer), "%s:", node->id);
		XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, buffer);
		XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);
		for (child = node->children; child; child = child->next) {
			if ((res = cyberiada_write_arch_node_cyberiada(writer, child, indent + 2)) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", child->id);
				return res;
			}
		}
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
	}

	XML_WRITE_CLOSE_E_I(writer, indent);
	return CYBERIADA_NO_ERROR;
}

/* the state machine keys a draft uses */
static unsigned int cyberiada_arch_draft_keys(const CyberiadaNode* nodes)
{
	unsigned int used = 0;
	for (; nodes; nodes = nodes->next) {
		if (nodes->formal_title) used |= CYBERIADA_ARCH_DRAFT_FORMAL_NAME;
		if (nodes->collapsed_flag) used |= CYBERIADA_ARCH_DRAFT_COLLAPSED;
		if (nodes->link) used |= CYBERIADA_ARCH_DRAFT_LINK;
		used |= cyberiada_arch_draft_keys(nodes->children);
	}
	return used;
}

/* the metainformation node goes first, its body from the metainformation */
static int cyberiada_arch_update_meta_node(CyberiadaDocument* doc)
{
	CyberiadaNode *root = doc->state_machines->nodes, *meta, *prev = NULL;

	if (!doc->meta_info) {
		return CYBERIADA_NO_ERROR;
	}
	for (meta = root->children; meta && !cyberiada_graph_node_is_meta(meta); meta = meta->next) {
		prev = meta;
	}
	if (meta) {
		if (prev) {
			prev->next = meta->next;
			meta->next = root->children;
			root->children = meta;
		}
		if (!meta->comment_data) {
			meta->comment_data = cyberiada_new_comment_data();
		} else if (meta->comment_data->body) {
			free(meta->comment_data->body);
			meta->comment_data->body = NULL;
			meta->comment_data->body_len = 0;
		}
	} else {
		meta = cyberiada_new_node(CYBERIADA_META_NODE_DEFAULT_ID);
		if (!meta) {
			return CYBERIADA_MEMORY_ERROR;
		}
		meta->type = cybNodeFormalComment;
		meta->parent = root;
		meta->comment_data = cyberiada_new_comment_data();
		cyberiada_copy_string(&(meta->title), &(meta->title_len), CYBERIADA_META_NODE_TITLE);
		meta->next = root->children;
		root->children = meta;
	}
	if (!meta->comment_data) {
		return CYBERIADA_MEMORY_ERROR;
	}
	return cyberiada_encode_meta(doc->meta_info, &(meta->comment_data->body), &(meta->comment_data->body_len));
}

static int cyberiada_write_arch_document_cyberiada(CyberiadaDocument* doc, xmlTextWriterPtr writer)
{
	int res;
	size_t i;
	unsigned int used = 0;
	const GraphMLKey* key;
	const CyberiadaArchForeignKey* foreign;
	CyberiadaSM* sm;
	CyberiadaNode* node;
	CyberiadaEdge* edge;

	for (sm = doc->state_machines; sm; sm = sm->next) {
		used |= cyberiada_arch_draft_keys(sm->nodes);
	}

	XML_WRITE_OPEN_E(writer, GRAPHML_GRAPHML_ELEMENT);
	XML_WRITE_ATTR(writer, "xmlns", GRAPHML_NAMESPACE_URI);
	if ((res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_FORMAT, CYBERIADA_ARCH_FORMAT, 1)) != CYBERIADA_NO_ERROR) {
		return res;
	}

	/* the keys of the dialect, and those of the state machines a draft uses */
	for (i = 0; i < cyberiada_graphml_keys_count; i++) {
		key = cyberiada_graphml_keys + i;
		foreign = cyberiada_arch_foreign_key(key->attr_name);
		if (!key->standard || (foreign && !(foreign->draft & used))) {
			continue;
		}
		XML_WRITE_OPEN_E_I(writer, GRAPHML_KEY_ELEMENT, 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, key->attr_id);
		XML_WRITE_ATTR(writer, GRAPHML_FOR_ATTRIBUTE, key->attr_for);
		XML_WRITE_ATTR(writer, GRAPHML_ATTR_NAME_ATTRIBUTE, key->attr_name);
		if (key->attr_type) {
			XML_WRITE_ATTR(writer, GRAPHML_ATTR_TYPE_ATTRIBUTE, key->attr_type);
		}
		XML_WRITE_CLOSE_E(writer);
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!sm->nodes || !sm->nodes->id) {
			ERROR("The architecture root is required\n");
			return CYBERIADA_BAD_PARAMETER;
		}
		XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, sm->nodes->id);
		XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);
		if (sm->nodes->title &&
			(res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_NAME, sm->nodes->title, 2)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (sm->nodes->formal_title &&
			(res = cyberiada_write_data_text(writer, GRAPHML_CYB_KEY_FORMAL_NAME, sm->nodes->formal_title, 2)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		if (sm->nodes->geometry_rect) {
			XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
			XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_GEOMETRY);
			if ((res = cyberiada_write_geometry_rect_cyberiada(writer, sm->nodes->geometry_rect, 3)) != CYBERIADA_NO_ERROR) {
				return res;
			}
			XML_WRITE_CLOSE_E_I(writer, 2);
		}
		for (node = sm->nodes->children; node; node = node->next) {
			if ((res = cyberiada_write_arch_node_cyberiada(writer, node, 2)) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", node->id);
				return res;
			}
		}
		/* every edge in the root graph, after the nodes (3.2-2, 3.2-3) */
		for (edge = sm->edges; edge; edge = edge->next) {
			if ((res = cyberiada_write_edge_cyberiada(writer, edge, 2, 0)) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing edge %s\n", edge->id);
				return res;
			}
		}
		XML_WRITE_CLOSE_E_I(writer, 1);
	}

	XML_WRITE_CLOSE_E_I(writer, 0);
	return CYBERIADA_NO_ERROR;
}

/* the Lapki IDE dialect read by cyberiadaml-js 1.x (lapki-client) and cyberiadaml-py 1.x
   (lapki-compiler): components named CGML_COMPONENT with the id/ parameter, label and
   comment points, the meta node in every machine */
static int cyberiada_lapki_export_nodes(CyberiadaNode* nodes)
{
	CyberiadaNode* n;
	size_t len = strlen(CYBERIADA_COMPONENT_NODE_TITLE);

	for (n = nodes; n; n = n->next) {
		if (n->type == cybNodeFormalComment && !cyberiada_graph_node_is_meta(n)) {
			const char* id;
			char *body, *title;
			if (!cyberiada_graph_node_is_component(n)) {
				ERROR("The Lapki format has no formal comment %s\n", n->title ? n->title : n->id);
				return CYBERIADA_FORMAT_ERROR;
			}
			for (id = n->title + len; *id == ' '; id++);
			if (*id) {
				const char* old_body = n->comment_data && n->comment_data->body ? n->comment_data->body : "";
				body = (char*)malloc(strlen(CYBERIADA_COMPONENT_ID_PARAM) + strlen(id) + strlen(old_body) + 4);
				title = (char*)malloc(len + 1);
				if (!body || !title) {
					free(body);
					free(title);
					return CYBERIADA_MEMORY_ERROR;
				}
				sprintf(body, "%s %s\n\n%s", CYBERIADA_COMPONENT_ID_PARAM, id, old_body);
				strcpy(title, CYBERIADA_COMPONENT_NODE_TITLE);
				if (!n->comment_data) n->comment_data = cyberiada_new_comment_data();
				free(n->comment_data->body);
				n->comment_data->body = body;
				n->comment_data->body_len = strlen(body);
				free(n->title);
				n->title = title;
				n->title_len = len;
			}
		} else if (n->type == cybNodeComment && n->geometry_rect) {
			CyberiadaPoint* p = htree_new_point();
			if (!p) return CYBERIADA_MEMORY_ERROR;
			p->x = n->geometry_rect->x;
			p->y = n->geometry_rect->y;
			htree_destroy_rect(n->geometry_rect);
			n->geometry_rect = NULL;
			n->geometry_point = p;
		}
		if (n->children) {
			int res = cyberiada_lapki_export_nodes(n->children);
			if (res != CYBERIADA_NO_ERROR) return res;
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_lapki_export(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;
	CyberiadaNode *meta = NULL, *n;
	CyberiadaEdge* e;
	CyberiadaAction* a;
	int res;

	if (!doc->meta_info || !cyberiada_find_meta_string(doc->meta_info, CYBERIADA_META_PLATFORM)) {
		ERROR("The Lapki format requires the %s meta parameter\n", CYBERIADA_META_PLATFORM);
		return CYBERIADA_FORMAT_ERROR;
	}
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (!sm->nodes) continue;
		for (n = sm->nodes->children; n; n = n->next) {
			if (cyberiada_graph_node_is_meta(n)) {
				if (!meta) meta = n;
				break;
			}
		}
		if (!n && meta) {
			/* lapki-client takes the platform of a machine from its own meta node */
			CyberiadaNode* copy = cyberiada_new_node(meta->id);
			if (!copy) return CYBERIADA_MEMORY_ERROR;
			copy->type = cybNodeFormalComment;
			cyberiada_copy_string(&(copy->title), &(copy->title_len), meta->title);
			copy->comment_data = cyberiada_new_comment_data();
			cyberiada_copy_string(&(copy->comment_data->body), &(copy->comment_data->body_len),
								  meta->comment_data ? meta->comment_data->body : "");
			copy->parent = sm->nodes;
			copy->next = sm->nodes->children;
			sm->nodes->children = copy;
		}
		if ((res = cyberiada_lapki_export_nodes(sm->nodes->children)) != CYBERIADA_NO_ERROR) {
			return res;
		}
		for (e = sm->edges; e; e = e->next) {
			if (e->geometry_label_rect) {
				CyberiadaPoint* p = htree_new_point();
				if (!p) return CYBERIADA_MEMORY_ERROR;
				p->x = e->geometry_label_rect->x;
				p->y = e->geometry_label_rect->y;
				htree_destroy_rect(e->geometry_label_rect);
				e->geometry_label_rect = NULL;
				e->geometry_label_point = p;
			}
			if (e->type == cybEdgeComment || (e->source && e->source->type == cybNodeInitial)) {
				continue;
			}
			for (a = e->action; a; a = a->next) {
				if (a->type == cybActionTransition && !*(a->trigger) && !*(a->guard) &&
					(*(a->behavior) || a->propagation != cybEventPropagationNone)) {
					ERROR("The Lapki format has no transition without a trigger: %s\n", e->id);
					return CYBERIADA_FORMAT_ERROR;
				}
			}
		}
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_sm_document_cyberiada(CyberiadaDocument* doc, xmlTextWriterPtr writer, int lapki)
{
	int res;
	size_t i;
	const GraphMLKey* key;
	CyberiadaSM* sm;
	if (!doc->format) {
		cyberiada_copy_string(&(doc->format),
							  &(doc->format_len),
							  CYBERIADA_FORMAT_CYBERIADAML);	
	}
	res = cyberiada_update_metainfo_comment(doc);
	if (res != CYBERIADA_NO_ERROR) {
		return res;
	}
	if (lapki && (res = cyberiada_lapki_export(doc)) != CYBERIADA_NO_ERROR) {
		return res;
	}

	XML_WRITE_OPEN_E(writer, GRAPHML_GRAPHML_ELEMENT);
	XML_WRITE_ATTR(writer, "xmlns", GRAPHML_NAMESPACE_URI);

	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 1);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_FORMAT);
	XML_WRITE_TEXT(writer, CYBERIADA_FORMAT_CYBERIADAML);	
	XML_WRITE_CLOSE_E(writer);
	
	/* write graphml keys */
	for (i = 0; i < cyberiada_graphml_keys_count; i++) {
		key = cyberiada_graphml_keys + i;
		if (!key->standard) {
			continue;
		}
		XML_WRITE_OPEN_E_I(writer, GRAPHML_KEY_ELEMENT, 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, key->attr_id);
		XML_WRITE_ATTR(writer, GRAPHML_FOR_ATTRIBUTE, key->attr_for);
		XML_WRITE_ATTR(writer, GRAPHML_ATTR_NAME_ATTRIBUTE, key->attr_name);
		if (key->attr_type) {
			XML_WRITE_ATTR(writer, GRAPHML_ATTR_TYPE_ATTRIBUTE, key->attr_type);
		}
		XML_WRITE_CLOSE_E(writer);
	}

	for (sm = doc->state_machines; sm; sm = sm->next) {
		if ((res = cyberiada_write_sm_cyberiada(sm, writer, lapki)) != CYBERIADA_NO_ERROR) {
			ERROR("Error while writing SM: %d\n", res);
			return res;
		}
	}
	
	XML_WRITE_CLOSE_E_I(writer, 0);
	
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * Legacy YED format writer
 * ----------------------------------------------------------------------------- */

#define GRAPHML_YED_NS                  "y"
#define GRAPHML_YED_ROOT_GRAPH_ID       "G"

static const char* yed_graphml_attributes[] = {
	"xmlns", "http://graphml.graphdrawing.org/xmlns",
	"xmlns:java", "http://www.yworks.com/xml/yfiles-common/1.0/java",
	"xmlns:sys", "http://www.yworks.com/xml/yfiles-common/markup/primitives/2.0",
	"xmlns:x", "http://www.yworks.com/xml/yfiles-common/markup/2.0",
	"xmlns:xsi", "http://www.w3.org/2001/XMLSchema-instance",
	"xmlns:y", "http://www.yworks.com/xml/graphml",
	"xmlns:yed", "http://www.yworks.com/xml/yed/3"
};
#define GRAPHML_YED_SCHEMA_LOCATION_ATTR "yed:schemaLocation"
#define GRAPHML_XSI_SCHEMA_LOCATION_ATTR "xsi:schemaLocation"
#define GRAPHML_YED_SCHEMA_LOCATION      "http://graphml.graphdrawing.org/xmlns http://www.yworks.com/xml/schema/graphml/1.1/ygraphml.xsd"
const size_t yed_graphml_attributes_count = (sizeof(yed_graphml_attributes) / sizeof(const char*));

static int cyberiada_write_node_style_yed(xmlTextWriterPtr writer, CyberiadaNodeType type, int indent)
{
	int res;

	const char* border = "#000000";

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_FILLNODE, GRAPHML_YED_NS, indent);
	if (type == cybNodeSimpleState) {
		XML_WRITE_ATTR(writer, "color", "#E8EEF7");
		XML_WRITE_ATTR(writer, "color2", "#B7C9E3");
	} else if (type == cybNodeCompositeState) {
		XML_WRITE_ATTR(writer, "color", "#F5F5F5");
	} else if (type == cybNodeInitial || type == cybNodeFinal) {
		XML_WRITE_ATTR(writer, "color", "#333333");
		XML_WRITE_ATTR(writer, "color2", "#000000");
	} else if (type == cybNodeChoice) {
		XML_WRITE_ATTR(writer, "color", "#FFFFFFE6");
		XML_WRITE_ATTR(writer, "color2", "#D4D4D4CC");
		border = "#E38B00";
	} else if (type == cybNodeComment) {
		XML_WRITE_ATTR(writer, "color", "#FFCC00");
	}
	XML_WRITE_ATTR(writer, "transparent", "false");
	XML_WRITE_CLOSE_E(writer);
	
	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_BORDERSTYLENODE, GRAPHML_YED_NS, indent);
	XML_WRITE_ATTR(writer, "color", border);
	XML_WRITE_ATTR(writer, "type", "line");
	XML_WRITE_ATTR(writer, "width", "1.0");
	XML_WRITE_CLOSE_E(writer);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_node_title_yed(xmlTextWriterPtr writer, const char* title, int indent)
{
	int res;
	
	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_LABELNODE, GRAPHML_YED_NS, indent);

	if (*title) {
		XML_WRITE_ATTR(writer, "alignment", "center");
		XML_WRITE_ATTR(writer, "backgroundColor", "#EBEBEB");
		XML_WRITE_ATTR(writer, "fontSize", "15");
		XML_WRITE_ATTR(writer, "fontStyle", "bold");
		XML_WRITE_ATTR(writer, "textColor", "#000000");
		XML_WRITE_ATTR(writer, "xml:space", "preserve");
		XML_WRITE_ATTR(writer, "hasLineColor", "false");
		XML_WRITE_ATTR(writer, "visible", "true");
		XML_WRITE_ATTR(writer, "horizontalTextPosition", "center");
		XML_WRITE_ATTR(writer, "verticalTextPosition", "top");
		XML_WRITE_ATTR(writer, "autoSizePolicy", "node_width");
		XML_WRITE_ATTR(writer, "y", "0");
		XML_WRITE_ATTR(writer, "height", "20");
		XML_WRITE_ATTR(writer, "configuration", "com.yworks.entityRelationship.label.name");
		XML_WRITE_ATTR(writer, "modelName", "internal");
		XML_WRITE_ATTR(writer, "modelPosition", "t");
		XML_WRITE_TEXT(writer, title);
	}
	XML_WRITE_CLOSE_E(writer);
	
	return CYBERIADA_NO_ERROR;	
}

static int cyberiada_write_comment_body_yed(xmlTextWriterPtr writer, const char* body, int indent)
{
	int res;

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_LABELNODE, GRAPHML_YED_NS, indent);
	XML_WRITE_ATTR(writer, "alignment", "left");
	XML_WRITE_ATTR(writer, "fontSize", "12");
	XML_WRITE_ATTR(writer, "fontStyle", "plain");
	XML_WRITE_ATTR(writer, "textColor", "#000000");
	XML_WRITE_ATTR(writer, "xml:space", "preserve");
	XML_WRITE_ATTR(writer, "hasBackgroundColor", "false");
	XML_WRITE_ATTR(writer, "hasLineColor", "false");
	XML_WRITE_ATTR(writer, "visible", "true");
	XML_WRITE_ATTR(writer, "horizontalTextPosition", "center");
	XML_WRITE_ATTR(writer, "verticalTextPosition", "bottom");
	XML_WRITE_ATTR(writer, "autoSizePolicy", "content");
	XML_WRITE_ATTR(writer, "modelName", "internal");
	XML_WRITE_ATTR(writer, "modelPosition", "tl");
	XML_WRITE_TEXT(writer, body);
	XML_WRITE_CLOSE_E(writer);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_node_action_yed(xmlTextWriterPtr writer, CyberiadaAction* action, int indent,
										   CyberiadaXMLFormat format)
{
	int res;

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_LABELNODE, GRAPHML_YED_NS, indent);
	XML_WRITE_ATTR(writer, "alignment", "left");
	XML_WRITE_ATTR(writer, "hasBackgroundColor", "false");
	XML_WRITE_ATTR(writer, "fontSize", "12");
	XML_WRITE_ATTR(writer, "fontStyle", "plain");
	XML_WRITE_ATTR(writer, "textColor", "#000000");
	XML_WRITE_ATTR(writer, "xml:space", "preserve");
	XML_WRITE_ATTR(writer, "hasLineColor", "false");
	XML_WRITE_ATTR(writer, "visible", "true");
	XML_WRITE_ATTR(writer, "horizontalTextPosition", "center");
	XML_WRITE_ATTR(writer, "verticalTextPosition", "bottom");
	XML_WRITE_ATTR(writer, "autoSizePolicy", "node_size");
	if (format != cybxmlYEDBerloga16) {
		XML_WRITE_ATTR(writer, "configuration", "com.yworks.entityRelationship.label.attributes");
		XML_WRITE_ATTR(writer, "modelName", "internal");
		XML_WRITE_ATTR(writer, "modelPosition", "tl");
	} else {
		XML_WRITE_ATTR(writer, "modelName", "custom");
	}
	XML_WRITE_TEXT(writer, "\n");
	XML_WRITE_TEXT(writer, "\n");

	if (cyberiada_write_action_text(writer, action) != CYBERIADA_NO_ERROR) {
		ERROR("error while writing node bevavior text\n");
		return CYBERIADA_XML_ERROR;
	}
	
	XML_WRITE_CLOSE_E(writer);
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_edge_action_yed(xmlTextWriterPtr writer, CyberiadaEdge* edge, int indent,
										   CyberiadaXMLFormat format)
{
	int res;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	CyberiadaAction* action = edge->action;
	buffer[buffer_len - 1] = 0;

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_EDGELABEL, GRAPHML_YED_NS, indent);
	XML_WRITE_ATTR(writer, "alignment", "center");
	XML_WRITE_ATTR(writer, "fontSize", "12");
	XML_WRITE_ATTR(writer, "fontStyle", "plain");
	XML_WRITE_ATTR(writer, "textColor", "#000000");
	XML_WRITE_ATTR(writer, "backgroundColor", "#F5F5F5");
	XML_WRITE_ATTR(writer, "configuration", "AutoFlippingLabel");
	XML_WRITE_ATTR(writer, "distance", "2.0");
	XML_WRITE_ATTR(writer, "hasLineColor", "false");
	XML_WRITE_ATTR(writer, "visible", "true");
	XML_WRITE_ATTR(writer, "xml:space", "preserve");
	XML_WRITE_ATTR(writer, "modelName", "centered");
	XML_WRITE_ATTR(writer, "modelPosition", "center");
	XML_WRITE_ATTR(writer, "preferredPlacement", "center_on_edge");
	if (edge->geometry_label_point) {
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_label_point->x);
		XML_WRITE_ATTR(writer, GRAPHML_GEOM_X_ATTRIBUTE, buffer);
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_label_point->y);
		XML_WRITE_ATTR(writer, GRAPHML_GEOM_Y_ATTRIBUTE, buffer);
	}
	
	if (format == cybxmlYEDBerloga16) {
		res = cyberiada_write_action_text_legacy(writer, action);
	} else {
		res = cyberiada_write_action_text(writer, action);
	}
	if (res != CYBERIADA_NO_ERROR) {
		ERROR("error while writing edge behavior text\n");
		return CYBERIADA_XML_ERROR;
	}

	/*	<y:PreferredPlacementDescriptor angle="0.0" angleOffsetOnRightSide="0" angleReference="absolute" angleRotationOnRightSide="co" distance="-1.0" placement="center" side="on_edge" sideReference="relative_to_edge_flow" /></y:EdgeLabel>
*/
	
	XML_WRITE_CLOSE_E(writer);
	
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_geometry_yed(xmlTextWriterPtr writer, CyberiadaRect* rect, int indent)
{
	int res;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	buffer[buffer_len - 1] = 0;

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_GEOMETRYNODE, GRAPHML_YED_NS, indent);
	snprintf(buffer, buffer_len - 1, "%lf", rect->x);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_X_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->y);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_Y_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->width);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_WIDTH_ATTRIBUTE, buffer);
	snprintf(buffer, buffer_len - 1, "%lf", rect->height);
	XML_WRITE_ATTR(writer, GRAPHML_GEOM_HEIGHT_ATTRIBUTE, buffer);
	XML_WRITE_CLOSE_E(writer);

	return CYBERIADA_NO_ERROR;
}

/* the yEd BPMN event/gateway style properties identifying the vertex kind */
static int cyberiada_write_node_properties_yed(xmlTextWriterPtr writer, CyberiadaNodeType type, int indent)
{
	int res;

	if (type != cybNodeInitial && type != cybNodeFinal && type != cybNodeChoice) {
		return CYBERIADA_NO_ERROR;
	}

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_STYLEPROPNODE, GRAPHML_YED_NS, indent);
	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_PROPNODE, GRAPHML_YED_NS, indent + 1);
	if (type == cybNodeChoice) {
		XML_WRITE_ATTR(writer, "class", GRAPHML_YED_PROP_CLASS_TYPE);
		XML_WRITE_ATTR(writer, "name", GRAPHML_YED_PROP_NAME_TYPE);
		XML_WRITE_ATTR(writer, GRAPHML_YED_PROP_VALUE_ATTRIBUTE, GRAPHML_YED_PROP_VALUE_GATEWAY);
	} else {
		XML_WRITE_ATTR(writer, "class", GRAPHML_YED_PROP_CLASS_EVENT);
		XML_WRITE_ATTR(writer, "name", GRAPHML_YED_PROP_NAME_EVENT);
		if (type == cybNodeFinal) {
			XML_WRITE_ATTR(writer, GRAPHML_YED_PROP_VALUE_ATTRIBUTE, GRAPHML_YED_PROP_VALUE_END);
		} else {
			XML_WRITE_ATTR(writer, GRAPHML_YED_PROP_VALUE_ATTRIBUTE, GRAPHML_YED_PROP_VALUE_START);
		}
	}
	XML_WRITE_CLOSE_E(writer);
	XML_WRITE_CLOSE_E_I(writer, indent);

	return CYBERIADA_NO_ERROR;
}

/* the vertexes are stored as points, while yEd requires a rect */
static int cyberiada_write_vertex_geometry_yed(xmlTextWriterPtr writer, CyberiadaNode* node, int indent)
{
	CyberiadaRect rect;

	if (!node->geometry_point) {
		return CYBERIADA_NO_ERROR;
	}
	rect.x = node->geometry_point->x - PSEUDO_NODE_SIZE / 2.0;
	rect.y = node->geometry_point->y - PSEUDO_NODE_SIZE / 2.0;
	rect.width = PSEUDO_NODE_SIZE;
	rect.height = PSEUDO_NODE_SIZE;

	return cyberiada_write_geometry_yed(writer, &rect, indent);
}

static int cyberiada_write_node_yed(xmlTextWriterPtr writer, CyberiadaNode* node, int indent,
									CyberiadaXMLFormat format)
{
	int res;
	CyberiadaNode* cur_node;
	const char* text;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);

	if (node->type == cybNodeSM) {
		
		for (cur_node = node->children; cur_node; cur_node = cur_node->next) {
			res = cyberiada_write_node_yed(writer, cur_node, indent, format);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("error while writing root node %s\n", cur_node->id);
				return res;
			}
		}

		return CYBERIADA_NO_ERROR;
	}

	if (node->type == cybNodeFormalComment) {
		/* the metainformation is carried by the format itself: the Berloga 1.6
		   core meta node, the Ostranna state machine title */
		if (cyberiada_graph_node_is_meta(node)) {
			return CYBERIADA_NO_ERROR;
		}
		/* yEd has a single kind of comments, so the formal ones are informal there */
	}

	XML_WRITE_OPEN_E_I(writer, GRAPHML_NODE_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, node->id);
		
	if (node->type == cybNodeInitial || node->type == cybNodeFinal || node->type == cybNodeChoice) {

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_NODE_GRAPHICS);

		XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_GENERICNODE, GRAPHML_YED_NS, indent + 2);
		if (node->type == cybNodeChoice) {
			XML_WRITE_ATTR(writer, GRAPHML_YED_NODE_CONFIG_ATTRIBUTE, GRAPHML_YED_NODE_CONFIG_CHOICE2);
		} else {
			XML_WRITE_ATTR(writer, GRAPHML_YED_NODE_CONFIG_ATTRIBUTE, GRAPHML_YED_NODE_CONFIG_START2);
		}

		if (node->type == cybNodeChoice) {
			if (node->geometry_rect) {
				if (cyberiada_write_geometry_yed(writer, node->geometry_rect, indent + 3) != CYBERIADA_NO_ERROR) {
					ERROR("error while writing choice node geometry\n");
					return CYBERIADA_XML_ERROR;
				}
			}
		} else if (cyberiada_write_vertex_geometry_yed(writer, node, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing vertex node geometry\n");
			return CYBERIADA_XML_ERROR;
		}

		if (cyberiada_write_node_style_yed(writer, node->type, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing vertex node style\n");
			return CYBERIADA_XML_ERROR;
		}

		if (node->title) {
			if (cyberiada_write_node_title_yed(writer, node->title, indent + 3) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing vertex node label\n");
				return CYBERIADA_XML_ERROR;
			}
		}

		if (cyberiada_write_node_properties_yed(writer, node->type, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing vertex node properties\n");
			return CYBERIADA_XML_ERROR;
		}
			
		XML_WRITE_CLOSE_E_I(writer, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);

	} else if (node->type == cybNodeComment || node->type == cybNodeFormalComment) {

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_NODE_GRAPHICS);
		XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_COMMENTNODE, GRAPHML_YED_NS, indent + 2);

		if (node->geometry_rect) {
			if (cyberiada_write_geometry_yed(writer, node->geometry_rect, indent + 3) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing comment node geometry\n");
				return CYBERIADA_XML_ERROR;
			}
		}
		if (cyberiada_write_node_style_yed(writer, cybNodeComment, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing comment node style\n");
			return CYBERIADA_XML_ERROR;
		}

		text = "";
		if (node->comment_data && node->comment_data->body) {
			text = node->comment_data->body;
		}
		if (cyberiada_write_comment_body_yed(writer, text, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing comment node body\n");
			return CYBERIADA_XML_ERROR;
		}

		XML_WRITE_CLOSE_E_I(writer, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);

	} else if (node->type == cybNodeSimpleState) {

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_NODE_GRAPHICS);
		XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_GENERICNODE, GRAPHML_YED_NS, indent + 2);
		if (format != cybxmlYEDBerloga16) {
			XML_WRITE_ATTR(writer, GRAPHML_YED_NODE_CONFIG_ATTRIBUTE, GRAPHML_YED_NODE_CONFIG_STATE);
		}

		if (node->geometry_rect) {
			if (cyberiada_write_geometry_yed(writer, node->geometry_rect, indent + 3) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing simple node geometry\n");
				return CYBERIADA_XML_ERROR;
			}
		}
		if (cyberiada_write_node_style_yed(writer, node->type, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing simple node style\n");
			return CYBERIADA_XML_ERROR;
		}

		text = node->title;
		if (!text) text = "";
		if (cyberiada_write_node_title_yed(writer, text, indent + 3) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing simple node label\n");
			return CYBERIADA_XML_ERROR;
		}

		if (cyberiada_write_node_action_yed(writer, node->actions, indent + 3, format) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing simple node action\n");
			return CYBERIADA_XML_ERROR;
		}

		XML_WRITE_CLOSE_E_I(writer, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);
			
	} else if (node->type == cybNodeCompositeState) {
		XML_WRITE_ATTR(writer, "yfiles.foldertype", "group");

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_NODE_DESCR);
		XML_WRITE_ATTR(writer, "xml:space", "preserve");
		XML_WRITE_CLOSE_E(writer);

		XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
		XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_NODE_GRAPHICS);
		XML_WRITE_OPEN_E_NS_I(writer, "ProxyAutoBoundsNode", GRAPHML_YED_NS, indent + 2);
		XML_WRITE_OPEN_E_NS_I(writer, "Realizers", GRAPHML_YED_NS, indent + 3);
		XML_WRITE_ATTR(writer, "active", "0");
		XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_GROUPNODE, GRAPHML_YED_NS, indent + 4);

		if (node->geometry_rect) {
			if (cyberiada_write_geometry_yed(writer, node->geometry_rect, indent + 5) != CYBERIADA_NO_ERROR) {
				ERROR("error while writing composite node geometry\n");
				return CYBERIADA_XML_ERROR;
			}
		}
		if (cyberiada_write_node_style_yed(writer, node->type, indent + 5) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing composite node style\n");
			return CYBERIADA_XML_ERROR;
		}

		text = node->title;
		if (!text) text = "";
		if (cyberiada_write_node_title_yed(writer, text, indent + 5) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing composite node label\n");
			return CYBERIADA_XML_ERROR;
		}

		if (cyberiada_write_node_action_yed(writer, node->actions, indent + 5, format) != CYBERIADA_NO_ERROR) {
			ERROR("error while writing composite node action\n");
			return CYBERIADA_XML_ERROR;
		}

		XML_WRITE_OPEN_E_NS_I(writer, "Shape", GRAPHML_YED_NS, indent + 5);
		XML_WRITE_ATTR(writer, "type", "roundrectangle");
		XML_WRITE_CLOSE_E(writer);
			
		XML_WRITE_CLOSE_E_I(writer, indent + 4);
		XML_WRITE_CLOSE_E_I(writer, indent + 3);
		XML_WRITE_CLOSE_E_I(writer, indent + 2);
		XML_WRITE_CLOSE_E_I(writer, indent + 1);

		if (!node->children || node->children->next) {
			ERROR("no single region subnode of the composite node %s\n", node->id);
			return CYBERIADA_XML_ERROR;
		}

		/* the region graph element */
		XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, indent + 1);
		snprintf(buffer, buffer_len - 1, "%s", node->children->id);
		buffer[buffer_len - 1] = 0;
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, buffer);
		XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);

		for (cur_node = node->children->children; cur_node; cur_node = cur_node->next) {
			res = cyberiada_write_node_yed(writer, cur_node, indent + 2, format);
			if (res != CYBERIADA_NO_ERROR) {
				ERROR("error while writing node %s\n", cur_node->id);
				return res;
			}
		}

		XML_WRITE_CLOSE_E_I(writer, indent + 1);

	} else {

		ERROR("the node %s of type %d cannot be written in the yEd format\n",
			  node->id, node->type);
		return CYBERIADA_BAD_PARAMETER;
	}

	XML_WRITE_CLOSE_E_I(writer, indent);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_edge_yed(xmlTextWriterPtr writer, CyberiadaEdge* edge, int indent,
									CyberiadaXMLFormat format)
{
	int res;
	CyberiadaPolyline* pl;
	char buffer[MAX_STR_LEN];
	size_t buffer_len = sizeof(buffer);
	buffer[buffer_len - 1] = 0;	
	
	XML_WRITE_OPEN_E_I(writer, GRAPHML_EDGE_ELEMENT, indent);
	if (edge->id && *(edge->id)) {
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, edge->id);
	}
	XML_WRITE_ATTR(writer, GRAPHML_SOURCE_ATTRIBUTE, edge->source_id);
	XML_WRITE_ATTR(writer, GRAPHML_TARGET_ATTRIBUTE, edge->target_id);

	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_EDGE_GRAPHICS);

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_POLYLINEEDGE, GRAPHML_YED_NS, indent + 2);

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_PATHNODE, GRAPHML_YED_NS, indent + 3);
	if (edge->geometry_source_point && edge->geometry_target_point) {	
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_source_point->x);
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE, buffer);
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_source_point->y);
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE, buffer);
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_target_point->x);
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE, buffer);
		snprintf(buffer, buffer_len - 1, "%lf", edge->geometry_target_point->y);
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE, buffer);
	} else {
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_X_ATTRIBUTE, "0");
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_SOURCE_Y_ATTRIBUTE, "0");
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_X_ATTRIBUTE, "0");
		XML_WRITE_ATTR(writer, GRAPHML_YED_GEOM_TARGET_Y_ATTRIBUTE, "0");
	}
	for (pl = edge->geometry_polyline; pl; pl = pl->next) {
		XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_POINTNODE, GRAPHML_YED_NS, indent + 4);
		snprintf(buffer, buffer_len - 1, "%lf", pl->point.x);
		XML_WRITE_ATTR(writer, GRAPHML_GEOM_X_ATTRIBUTE, buffer);
		snprintf(buffer, buffer_len - 1, "%lf", pl->point.y);
		XML_WRITE_ATTR(writer, GRAPHML_GEOM_Y_ATTRIBUTE, buffer);
		XML_WRITE_CLOSE_E(writer);
	}
	if (edge->geometry_polyline) {
		XML_WRITE_CLOSE_E_I(writer, indent + 3);
	} else {
		XML_WRITE_CLOSE_E(writer);
	}

	XML_WRITE_OPEN_E_NS_I(writer, GRAPHML_YED_LINESTYLENODE, GRAPHML_YED_NS, indent + 3);
	XML_WRITE_ATTR(writer, "color", "#000000");
	XML_WRITE_ATTR(writer, "type", "line");
	XML_WRITE_ATTR(writer, "width", "1.0");
	XML_WRITE_CLOSE_E(writer);

	XML_WRITE_OPEN_E_NS_I(writer, "Arrows", GRAPHML_YED_NS, indent + 3);
	XML_WRITE_ATTR(writer, "source", "none");
	XML_WRITE_ATTR(writer, "target", "standard");
	XML_WRITE_CLOSE_E(writer);

	if (cyberiada_write_edge_action_yed(writer, edge, indent + 3, format) != CYBERIADA_NO_ERROR) {
		ERROR("error while writing edge action\n");
		return CYBERIADA_XML_ERROR;
	}
	    			 
	XML_WRITE_CLOSE_E_I(writer, indent + 2);
	XML_WRITE_CLOSE_E_I(writer, indent + 1);
	XML_WRITE_CLOSE_E_I(writer, indent);
	
	return CYBERIADA_NO_ERROR;	
}

/* the Berloga 1.6 metainformation node; the standard version is added by the
   reader itself, so it is not written back */
static int cyberiada_write_core_meta_yed(xmlTextWriterPtr writer, CyberiadaDocument* doc, int indent)
{
	int res;
	char* meta_body = NULL;
	const char* body;
	size_t skip;

	if (!doc->meta_info) {
		return CYBERIADA_NO_ERROR;
	}
	if (cyberiada_encode_meta(doc->meta_info, &meta_body, NULL) != CYBERIADA_NO_ERROR || !meta_body) {
		ERROR("cannot encode the metainformation\n");
		return CYBERIADA_ASSERT;
	}
	body = meta_body;
	skip = strlen(CYBERIADA_META_STANDARD_VERSION);
	if (strncmp(body, CYBERIADA_META_STANDARD_VERSION, skip) == 0) {
		const char* next = strstr(body, "\n\n");
		if (next) {
			body = next + 2;
		}
	}

	XML_WRITE_OPEN_E_I(writer, GRAPHML_NODE_ELEMENT, indent);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, YED_CORE_META);
	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, indent + 1);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_CYB_KEY_DATA);
	XML_WRITE_TEXT(writer, body);
	XML_WRITE_CLOSE_E(writer);
	XML_WRITE_CLOSE_E_I(writer, indent);

	free(meta_body);

	return CYBERIADA_NO_ERROR;
}

static int cyberiada_write_sm_document_yed(CyberiadaDocument* doc, xmlTextWriterPtr writer,
										  CyberiadaXMLFormat format)
{
	size_t i;
	int res;
	const GraphMLKey* key;
	CyberiadaNode* cur_node;
	CyberiadaEdge* cur_edge;
	CyberiadaSM* sm = doc->state_machines;
	const char* name = NULL;
	
	XML_WRITE_OPEN_E(writer, GRAPHML_GRAPHML_ELEMENT);

	/* add YED graphml attributes */
	for (i = 0; i < yed_graphml_attributes_count; i += 2) {
		XML_WRITE_ATTR(writer, yed_graphml_attributes[i], yed_graphml_attributes[i + 1]);		
	}
	/* the schema location is the only attribute the dialects spell differently */
	if (format == cybxmlYEDBerloga16) {
		XML_WRITE_ATTR(writer, GRAPHML_YED_SCHEMA_LOCATION_ATTR, GRAPHML_YED_SCHEMA_LOCATION);
	} else {
		XML_WRITE_ATTR(writer, GRAPHML_XSI_SCHEMA_LOCATION_ATTR, GRAPHML_YED_SCHEMA_LOCATION);
	}

	/* the Berloga dialect keeps the state machine name in the scheme attribute,
	   the Ostranna one in the title of the top composite state */
	if (doc->meta_info) {
		name = cyberiada_find_meta_string(doc->meta_info, CYBERIADA_META_NAME);
	}
	if (name && format == cybxmlYEDBerloga16) {
		XML_WRITE_ATTR(writer, GRAPHML_BERLOGA_SCHEMENAME_ATTR, name);
	}

	/* write graphml keys */
	for (i = 0; i < yed_graphml_keys_count; i++) {
		key = yed_graphml_keys + i;
		XML_WRITE_OPEN_E_I(writer, GRAPHML_KEY_ELEMENT, 1);
		XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, key->attr_id);
		XML_WRITE_ATTR(writer, GRAPHML_FOR_ATTRIBUTE, key->attr_for);
		if (key->attr_name && key->attr_type) {
			XML_WRITE_ATTR(writer, GRAPHML_ATTR_NAME_ATTRIBUTE, key->attr_name);
			XML_WRITE_ATTR(writer, GRAPHML_ATTR_TYPE_ATTRIBUTE, key->attr_type);
		}
		if (key->extra) {
			XML_WRITE_ATTR(writer, GRAPHML_YED_YFILES_TYPE_ATTR, key->extra);
		}
		XML_WRITE_CLOSE_E(writer);
	}
	
	/* the root graph element */
	XML_WRITE_OPEN_E_I(writer, GRAPHML_GRAPH_ELEMENT, 1);
	XML_WRITE_ATTR(writer, GRAPHML_ID_ATTRIBUTE, GRAPHML_YED_ROOT_GRAPH_ID);
	XML_WRITE_ATTR(writer, GRAPHML_EDGEDEFAULT_ATTRIBUTE, GRAPHML_EDGEDEFAULT_ATTRIBUTE_VALUE);

	/* the Berloga 1.6 dialect keeps the metainformation in its own node */
	if (format == cybxmlYEDBerloga16) {
		res = cyberiada_write_core_meta_yed(writer, doc, 2);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while writing the core meta node\n");
			return res;
		}
	}

	XML_WRITE_OPEN_E_I(writer, GRAPHML_DATA_ELEMENT, 2);
	XML_WRITE_ATTR(writer, GRAPHML_KEY_ATTRIBUTE, GRAPHML_YED_KEY_GRAPH_DESCR);
	XML_WRITE_ATTR(writer, "xml:space", "preserve");
	XML_WRITE_CLOSE_E(writer);

	/* write nodes */
	for (cur_node = sm->nodes; cur_node; cur_node = cur_node->next) {
		res = cyberiada_write_node_yed(writer, cur_node, 2, format);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while writing node %s\n", cur_node->id);
			return res;
		}
	}
		
	/* write edges */
	for (cur_edge = sm->edges; cur_edge; cur_edge = cur_edge->next) {
		res = cyberiada_write_edge_yed(writer, cur_edge, 2, format);
		if (res != CYBERIADA_NO_ERROR) {
			ERROR("error while writing edge %s\n", cur_edge->id);
			return res;
		}
	}

	XML_WRITE_CLOSE_E_I(writer, 1);
	XML_WRITE_CLOSE_E_I(writer, 0);
	
	return CYBERIADA_NO_ERROR;
}

/* -----------------------------------------------------------------------------
 * GraphML writer interface
 * ----------------------------------------------------------------------------- */

/* a displayed element of the Lapki tools without geometry (the components and
   the meta node have none there) */
static int cyberiada_lapki_nodes_need_layout(CyberiadaNode* nodes)
{
	CyberiadaNode* n;
	for (n = nodes; n; n = n->next) {
		if (n->type != cybNodeFormalComment && n->type != cybNodeRegion &&
			!n->geometry_rect && !n->geometry_point) {
			return 1;
		}
		if (n->children && cyberiada_lapki_nodes_need_layout(n->children)) {
			return 1;
		}
	}
	return 0;
}

static int cyberiada_lapki_needs_layout(CyberiadaDocument* doc)
{
	CyberiadaSM* sm;
	for (sm = doc->state_machines; sm; sm = sm->next) {
		if (sm->nodes && cyberiada_lapki_nodes_need_layout(sm->nodes->children)) {
			return 1;
		}
	}
	return 0;
}

/* an architecture goes in its own dialect only: no yEd, no Lapki */
static int cyberiada_process_encode_arch_document(CyberiadaDocument* doc, xmlTextWriterPtr writer,
												  CyberiadaXMLFormat format, int flags)
{
	CyberiadaDocument* copy_doc;
	int res;

	if (format != cybxmlCyberiada10) {
		ERROR("An architecture is written only in the Cyberiada-GraphML format\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	if (!doc->state_machines || !doc->state_machines->nodes) {
		ERROR("The architecture root is required\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	if ((flags & CYBERIADA_FLAG_STRICT) && (res = cyberiada_check_arch(doc)) != CYBERIADA_NO_ERROR) {
		return res;
	}
	if (xmlTextWriterStartDocument(writer, NULL, GRAPHML_XML_ENCODING, NULL) < 0) {
		ERROR("error writing xml start document\n");
		return CYBERIADA_XML_ERROR;
	}
	copy_doc = cyberiada_copy_sm_document(doc);
	if (!copy_doc) {
		return CYBERIADA_MEMORY_ERROR;
	}
	if (flags & CYBERIADA_FLAG_SKIP_GEOMETRY) {
		cyberiada_clean_document_geometry(copy_doc);
	} else {
		cyberiada_export_document_geometry(copy_doc, flags, cybxmlCyberiada10);
	}
	res = cyberiada_arch_update_meta_node(copy_doc);
	if (res == CYBERIADA_NO_ERROR) {
		res = cyberiada_write_arch_document_cyberiada(copy_doc, writer);
	}
	cyberiada_destroy_sm_document(copy_doc);
	if (res != CYBERIADA_NO_ERROR) {
		ERROR("error writing xml %d\n", res);
		return res;
	}
	if (xmlTextWriterEndDocument(writer) < 0) {
		ERROR("error writing xml end document\n");
		return CYBERIADA_XML_ERROR;
	}
	return CYBERIADA_NO_ERROR;
}

static int cyberiada_process_encode_sm_document(CyberiadaDocument* doc, xmlTextWriterPtr writer,
												CyberiadaXMLFormat format, int flags)
{
	CyberiadaDocument* copy_doc = NULL;
	int res;

	if (flags & (CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY | CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY)) {
		ERROR("Geometry reconstructioin flag is not supported on export\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if (flags & CYBERIADA_FLAG_SKIP_GEOMETRY) {
		if (flags != CYBERIADA_FLAG_SKIP_GEOMETRY) {
			ERROR("The skip geometry flag is not compatible with other flags\n");
			return CYBERIADA_BAD_PARAMETER;
		}
		if (CYBERIADA_FORMAT_IS_YED(format)) {
			ERROR("Skip geometry flag is not allowed for YED export\n");
			return CYBERIADA_BAD_PARAMETER;
		}
	}
	
	if (flags & CYBERIADA_FLAG_ANY_GEOMETRY) {
		ERROR("Geometry flags (abs, left-top, center) & edge geometry flags are not allowed for export\n");
		return CYBERIADA_BAD_PARAMETER;
	}
	
	if (format != cybxmlCyberiada10 && format != cybxmlLapki && !CYBERIADA_FORMAT_IS_YED(format)) {
		ERROR("unsupported SM format for write: %d\n", format);
		return CYBERIADA_BAD_PARAMETER;
	}

	if (!doc) {
		ERROR("empty SM document to write\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	if (cyberiada_document_is_architecture(doc)) {
		return cyberiada_process_encode_arch_document(doc, writer, format, flags);
	}

	if (CYBERIADA_FORMAT_IS_YED(format) && (!doc->state_machines || doc->state_machines->next)) {
		ERROR("YED format supports only single SM documents\n");
		return CYBERIADA_BAD_PARAMETER;
	}

	res = cyberiada_check_graphs(doc,
								 flags & CYBERIADA_FLAG_SKIP_GEOMETRY,
								 flags & CYBERIADA_FLAG_CHECK_INITIAL,
								 flags & CYBERIADA_FLAG_STRICT_ACTION_ENTRIES,
								 flags & CYBERIADA_FLAG_SKIP_EMPTY_BEHAVIOR,
								 flags & CYBERIADA_FLAG_STRICT);
	if (res != CYBERIADA_NO_ERROR) {
		ERROR("error while checking graphs\n");
		return res;
	}

	do {
		res = xmlTextWriterStartDocument(writer, NULL, GRAPHML_XML_ENCODING, NULL);
		if (res < 0) {
			ERROR("error writing xml start document: %d\n", res);
			res = CYBERIADA_XML_ERROR;
			break;
		}

		copy_doc = cyberiada_copy_sm_document(doc);

		if (flags & CYBERIADA_FLAG_SKIP_GEOMETRY) {
			cyberiada_clean_document_geometry(copy_doc);
		} else {
			if (format == cybxmlLapki && cyberiada_lapki_needs_layout(copy_doc)) {
				/* the Lapki tools place every element: the absent geometry is laid out */
				cyberiada_update_document_geometry(copy_doc, 0);
			}
			cyberiada_export_document_geometry(copy_doc, flags,
											   format == cybxmlLapki ? cybxmlCyberiada10 : format);
		}
		
		if (CYBERIADA_FORMAT_IS_YED(format)) {
			res = cyberiada_write_sm_document_yed(copy_doc, writer, format);
		} else if (format == cybxmlCyberiada10 || format == cybxmlLapki) {
			res = cyberiada_write_sm_document_cyberiada(copy_doc, writer, format == cybxmlLapki);
		} else {
			ERROR("unsupported SM format for write: %d\n", format);
			res = CYBERIADA_BAD_PARAMETER;
		}
		cyberiada_destroy_sm_document(copy_doc);

		if (res != CYBERIADA_NO_ERROR) {
			/* keep the writer error: the document may be inexpressible in the format */
			ERROR("error writing xml %d\n", res);
			break;
		}

		res = xmlTextWriterEndDocument(writer);
		if (res < 0) {
			ERROR("error writing xml end document: %d\n", res);
			res = CYBERIADA_XML_ERROR;
			break;
		}

		res = CYBERIADA_NO_ERROR;
	} while (0);

	return res;
}

int cyberiada_write_sm_document(CyberiadaDocument* doc, const char* filename,
								CyberiadaXMLFormat format, int flags)
{
	int res;
	xmlTextWriterPtr writer = NULL;	
	xmlInitParser();
	writer = xmlNewTextWriterFilename(filename, 0);
	if (!writer) {
		ERROR("cannot open xml writter for file %s\n", filename);
		return CYBERIADA_XML_ERROR;
	}

	res = cyberiada_process_encode_sm_document(doc, writer, format, flags);
	
	xmlFreeTextWriter(writer);

	return res;
}

int cyberiada_encode_sm_document(CyberiadaDocument* doc, char** buffer, size_t* buffer_size,
								 CyberiadaXMLFormat format, int flags)
{
	int res;
	xmlBufferPtr xml_buffer;
	xmlTextWriterPtr writer = NULL;	

	xmlInitParser();
	xml_buffer = xmlBufferCreate();
	if (!xml_buffer) {
		ERROR("cannot create xml buffer\n");
		return CYBERIADA_XML_ERROR;
	}
	writer = xmlNewTextWriterMemory(xml_buffer, 0);
	if (!writer) {
		ERROR("cannot create buffer writter\n");
		xmlBufferFree(xml_buffer);
		return CYBERIADA_XML_ERROR;
	}

 	res = cyberiada_process_encode_sm_document(doc, writer, format, flags);

	if (res == CYBERIADA_NO_ERROR) {
		size_t size = xmlBufferLength(xml_buffer);
		*buffer = (char*)malloc(size + 1);
		if (*buffer) {
			memcpy(*buffer, xmlBufferContent(xml_buffer), size);
			(*buffer)[size] = 0;
			*buffer_size = size;
		} else {
			res = CYBERIADA_MEMORY_ERROR;
		}
	} else {
		*buffer = NULL;
		*buffer_size = 0;
	}
	
	xmlFreeTextWriter(writer);
	xmlBufferFree(xml_buffer);

	return res;
}

int cyberiada_cleanup_library(void)
{
	xmlCleanupParser();
	return CYBERIADA_NO_ERROR;
}

const char* cyberiada_error_str(int error_code)
{
	switch (error_code) {
	case CYBERIADA_NO_ERROR:              return "No Error";
	case CYBERIADA_XML_ERROR:             return "XML Error";
	case CYBERIADA_FORMAT_ERROR:          return "Cyberiada Format Error";
	case CYBERIADA_ACTION_FORMAT_ERROR:   return "Cyberiada Actions Format Error";
	case CYBERIADA_METADATA_FORMAT_ERROR: return "Cyberiada Metadata Format Error";
	case CYBERIADA_NOT_FOUND:             return "Not Found";
	case CYBERIADA_BAD_PARAMETER:         return "Bad Parameters";
	case CYBERIADA_ASSERT:                return "Assertion Fault";
	case CYBERIADA_NOT_IMPLEMENTED:       return "Not Implemented";
	case CYBERIADA_MEMORY_ERROR:          return "Insufficient Memory";
	case CYBERIADA_FA_ERROR:              return "Cyberiada Finite Automaton Error";
	case CYBERIADA_ARCH_ERROR:            return "Cyberiada Architecture Error";
	case CYBERIADA_CONSTRAINT_ERROR:      return "Cyberiada Constraint Error";
	case CYBERIADA_AMBIGUOUS_ERROR:       return "Ambiguous Reference";
	default:                              return "Unknown error code";
	}
}
