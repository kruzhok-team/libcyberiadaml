/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library implemention
 *
 * The C library header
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

#ifndef __CYBERIADA_ML_H
#define __CYBERIADA_ML_H

#include <cyberiada/htgeom.h>

/* The version of the Cyberiada-GraphML standard supported by the library */

#define CYBERIADA_STANDARD_VERSION_MAJOR 1
#define CYBERIADA_STANDARD_VERSION_MINOR 0

/* The version of the library itself */

#define CYBERIADA_LIB_VERSION_MAJOR 1
#define CYBERIADA_LIB_VERSION_MINOR 3
#define CYBERIADA_LIB_VERSION_PATCH 0

#ifdef __cplusplus
extern "C" {
#endif

/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML format library types
 * ----------------------------------------------------------------------------- */

/* SM node types: */    
typedef enum {
    cybNodeSM =              0,     /* state machine */
    cybNodeSimpleState =     1,     /* simple state */
    cybNodeCompositeState =  2,     /* composite state */
    cybNodeRegion =          4,     /* region */
    cybNodeSubmachineState = 8,     /* submachine state */
    cybNodeComment =         16,    /* comment node */
    cybNodeFormalComment =   32,    /* machine-readable comment node */
    cybNodeInitial =         64,    /* initial pseudostate */
    cybNodeFinal =           128,   /* final state */
    cybNodeChoice =          256,   /* choice pseudostate */
	cybNodeTerminate =       512,   /* terminate pseudostate */
	cybNodeEntryPoint =      1024,  /* entry point pseudostate */
	cybNodeExitPoint =       2048,  /* exit point pseudostate */
	cybNodeShallowHistory =  4096,  /* shallow history pseudostate */
	cybNodeDeepHistory =     8192,  /* deep history pseudostate */
	cybNodeFork =            16384, /* fork pseudostate */
	cybNodeJoin =            32768, /* join pseudostate */
	/* the architecture documents (EXT-ARCH) */
	cybNodeArchitecture =    65536,   /* the implicit root of an architecture */
	cybNodeElement =         131072,  /* an element: dName = the id of the instance, the records */
	cybNodePort =            262144,  /* a port of an element */
	cybNodeJunction =        524288,  /* a junction of the connections */
	cybNodeLevel =           1048576, /* a level holding elements and junctions */
} CyberiadaNodeType;

typedef unsigned int CyberiadaNodeTypeMask;
	
/* SM edge types: */
typedef enum {
    cybEdgeLocalTransition = 0,
	cybEdgeExternalTransition = 1,
    cybEdgeComment = 2,
	cybEdgeConnection = 3,              /* a connection of an architecture */
} CyberiadaEdgeType;

/* SM action types: */    
typedef enum {
    cybActionTransition = 0x1,
    cybActionEntry =      0x2,
    cybActionExit =       0x4,
    cybActionDo =         0x8
} CyberiadaActionType;

/* SM event handling parameters (the keywords of the event description) */
typedef enum {
	cybEventPropagationNone =      0,   /* not set */
	cybEventPropagationBlock =     1,   /* block the event */
	cybEventPropagationPropagate = 2,   /* propagate the event */
	cybEventPropagationDefer =     3    /* defer the event */
} CyberiadaEventPropagation;

/* SM behavior */
typedef struct _CyberiadaAction {
    CyberiadaActionType         type;
    char*                       trigger;
    size_t                      trigger_len;
    char*                       guard;
    size_t                      guard_len;
    char*                       behavior;
    size_t                      behavior_len;
	CyberiadaEventPropagation   propagation;  /* for transition actions */
    struct _CyberiadaAction*    next;
} CyberiadaAction;

/* SM comment content */
typedef struct _CyberiadaCommentData {
	char*                       body;
	size_t                      body_len;
	char*                       markup;
	size_t                      markup_len;
} CyberiadaCommentData;

/* SM link (e.g. to a SM definition) */
typedef struct _CyberiadaLink {
	char*                       ref;
	size_t                      ref_len;
} CyberiadaLink;

/* SM node (state)
 *
 * Comment on the node geometry. There are three geometry coordinates formats
 * (see the libhtgeom for details):
 * - Cyberiada-GraphML 1.0 geometry (hierarhical, relative to the top-left corner);
 * - Legacy YED geometry (absolute);
 * - Qt QGraphicsView geometry (hierarchical, relative to the parent node center). 
 *
 * Qt QGraphicsView geometry details:
 *
 * - rectangles and points store the node center (x, y) as well as the node width/length; 
 * - if the top-level node (state machine) has geometry, it can be interpreted as
 *   absolute coordinates (x: left-to-right, y: top-to-bottom);
 * - if the state machine has no geometry, the first level nodes (comporite states, initial
 *   vertexes, etc.) are calculated in absolute coordinates;
 * - the SM / the first level nodes geometry is calculated relatively to the _center_ of the
 *   bounding rect; 
 * - the child nodes are calculated in local coordinates relative to the _center_ of the
 *   parent node. 
 *
 * NOTE: this geomerty is different from the Cyberiada GraphML 1.0 / YED formats geometry
 * and can be converted during the document import/export.
 */

typedef HTreePoint    CyberiadaPoint;
typedef HTreeRect     CyberiadaRect;
typedef HTreePolyline CyberiadaPolyline;
	
typedef struct _CyberiadaNode {
    CyberiadaNodeType           type;                   /* node type (see above) */
    char*                       id;                     /* unique node id */
    size_t                      id_len;
    char*                       title;                  /* node name */
    size_t                      title_len;
    char*                       formal_title;           /* node formal name (optional) */
    size_t                      formal_title_len;
	CyberiadaAction*            actions;                /* for simple & composite state nodes */
	CyberiadaCommentData*       comment_data;           /* for comments */
	CyberiadaLink*              link;                   /* for submachine states */
	/* base geometry */
	CyberiadaPoint*             geometry_point;         /* for some pseudostates & final state */
	CyberiadaRect*              geometry_rect;          /* for sm, states, and choice pseudostate */
	/* additional parameters */
	char                        collapsed_flag;         /* 1 if node content is visually collapsed, 0 otherwise */
    char*                       color;                  /* for nodes with geometry */
    size_t                      color_len;
	/* nodes hierarchy */
    struct _CyberiadaNode*      parent;
    struct _CyberiadaNode*      children;
	/* siblings */
    struct _CyberiadaNode*      next;
	/* the body of an architecture element or level: name/ value records in their order */
	struct _CyberiadaMetaStringList* records;
} CyberiadaNode;

typedef enum {
	cybCommentSubjectNode = 0,
	cybCommentSubjectNameFragment = 1,
	cybCommentSubjectDataFragment = 2,
} CyberiadaCommentSubjectType;
	
typedef struct _CyberiadaCommentSubject {
	CyberiadaCommentSubjectType type;
	char*                       fragment;
	size_t                      fragment_len;
} CyberiadaCommentSubject;
	
/* SM edge (transition) 
 *
 * Comment on the edge geometry:
 *
 * there are two types of edge source/target coordinates (see htgeom.h) 
 * 
 * The default format uses center-oriented coordinates:
 * - the source and target points are calculated in local coordinates relative
 *   to the center of the corresponding source/target node;
 * - the label point is calculated in local coordinates relative to the geometrical
 *   center of the edge (based on the bounding rectangle);
 * - the polyline points are calculated in local coordinated relative to the center of
 *   the source node.
 *
 * NOTE: this geomerty is different from the Cyberiada GraphML 1.0 / YED formats geometry
 * and can be converted during the document import/export.
 */
typedef struct _CyberiadaEdge {
    CyberiadaEdgeType            type;                  /* edge type (see above) */
    char*                        id;                    /* unique edge id */
    size_t                       id_len;
    char*                        source_id;             /* the source node id */
    size_t                       source_id_len;
    char*                        target_id;             /* the target node id */
    size_t                       target_id_len;
    CyberiadaNode*               source;                /* link to the source node */
    CyberiadaNode*               target;                /* link to the target node */
    struct _CyberiadaEdge*       target_edge;           /* link to the commented transition (8.5) */
	CyberiadaAction*             action;                /* for transition */
	CyberiadaCommentSubject*     comment_subject;       /* for comment subject */
    /* base edge geometry */
    CyberiadaPoint*              geometry_label_point;  /* NULL if the label rect is available */
	CyberiadaRect*               geometry_label_rect;   /* NULL if the label point is available */
	/* extended edge geometry */
    CyberiadaPolyline*           geometry_polyline;     /* if NULL than edge is a straight line */
    CyberiadaPoint*              geometry_source_point; /* if NULL than s.p. should be reconstructed */
    CyberiadaPoint*              geometry_target_point; /* if NULL than t.p. should be reconstructed */
	/* additional parameters */
    char*                        color;                 /* for nodes with geometry */
    size_t                       color_len;
	/* list of edges */
    struct _CyberiadaEdge*       next;                  /* the next edge in the SM */
	/* the records of an architecture connection (label/) */
	struct _CyberiadaMetaStringList* records;
} CyberiadaEdge;
	
/* SM graph (state machine) */
typedef struct _CyberiadaSM {
    CyberiadaNode*               nodes;                 /* the tree of nodes (starting from the SM roots) */
    CyberiadaEdge*               edges;                 /* the list of edges */
    struct _CyberiadaSM*         next;                  /* the next SM in the document */
} CyberiadaSM;

/* SM mandatory metainformation constants */
#define CYBERIADA_META_STANDARD_VERSION          "standardVersion"
#define CYBERIADA_META_NAME                      "name"
#define CYBERIADA_META_PLATFORM                  "platform"
#define CYBERIADA_META_TRANSITION_ORDER          "transitionOrder"
#define CYBERIADA_META_AO_ACTION                 "actionFirst"
#define CYBERIADA_META_AO_EXIT                   "exitFirst"
#define CYBERIADA_META_AO_TRANSITION             "transitionFirst" /* the legacy name of actionFirst, read only */
#define CYBERIADA_META_EVENT_PROPAGATION         "eventPropagation"
#define CYBERIADA_META_EP_PROPAGATE              "propagate"
#define CYBERIADA_META_EP_BLOCK                  "block"
#define CYBERIADA_META_GEOMETRY                  "geometry"
#define CYBERIADA_META_GEOM_NONE                 "none"
#define CYBERIADA_META_GEOM_SHORT                "short"
#define CYBERIADA_META_GEOM_FULL                 "full"
/* the region rects of the document are the frames of their nested elements
   as drawn (PNST 1044 7.2.1): set by a producer whose regions are the ones it
   draws - an editor that stores its regions, a tool after the layout; a
   document without it may come from an editor that computed its regions and
   never stored them */
#define CYBERIADA_META_REGION_GEOMETRY           "regionGeometry"
#define CYBERIADA_META_REGION_GEOMETRY_STORED    "stored"
#define CYBERIADA_META_NODE_DEFAULT_ID           "nMeta"
#define CYBERIADA_META_NODE_TITLE                "CGML_META"
#define CYBERIADA_COMPONENT_NODE_TITLE           "CGML_COMPONENT"
#define CYBERIADA_COMPONENT_TYPE                 "type"
#define CYBERIADA_STANDARD_VERSION_CYBERIADAML   "1.0"

/* The EXT-FA extension: a deterministic finite automaton document (ПРИМС:КА) */
#define CYBERIADA_META_TYPE                      "type"
#define CYBERIADA_META_TYPE_FA                   "fa"
#define CYBERIADA_FA_INPUT_TITLE                 "FA_INPUT"
#define CYBERIADA_FA_INPUT_RE_TITLE              "FA_INPUT_RE"
#define CYBERIADA_FA_OUTPUT_TITLE                "FA_OUTPUT"
#define CYBERIADA_FA_OUTPUT_RE_TITLE             "FA_OUTPUT_RE"
#define CYBERIADA_FA_EOF                         "EOF"

/* The EXT-ARCH extension: an architecture document (Cyberiada-GraphML-Architecture-1.0) */
#define CYBERIADA_ARCH_FORMAT                    "Cyberiada-GraphML-Architecture-1.0"
#define CYBERIADA_ARCH_RECORD_TYPE               "type"
#define CYBERIADA_ARCH_RECORD_NAME               "name"
#define CYBERIADA_ARCH_RECORD_DESCRIPTION        "description"
#define CYBERIADA_ARCH_RECORD_RUN                "run"
#define CYBERIADA_ARCH_RECORD_ARCHITECTURE       "architecture"
#define CYBERIADA_ARCH_RECORD_LEVEL              "level"
#define CYBERIADA_ARCH_RECORD_TIME               "time"
#define CYBERIADA_ARCH_RECORD_LABEL              "label"

/* An EXT-ARCH violation of an architecture document */
typedef struct _CyberiadaArchFinding {
	char*                         requirement; /* the testing spec row, "CGML-ARCH-5.1-1" */
	char*                         rule;        /* the dialect rule, "ARCH-5" */
	char*                         element_id;  /* the node or edge, NULL for the document */
	char*                         message;
	struct _CyberiadaArchFinding* next;
} CyberiadaArchFinding;

/* A broken constraint of the PRIMS standard (PNST 984), the document being valid */
typedef struct _CyberiadaSMFinding {
	char*                       clause;        /* the clause of PNST 984, "7.10.5" */
	char*                       element_id;    /* the node or edge */
	char*                       message;
	struct _CyberiadaSMFinding* next;
} CyberiadaSMFinding;

/* An EXT-FA violation of a finite automaton document */
typedef struct _CyberiadaFAFinding {
	char*                       requirement;   /* the testing spec row, "CGML-FA-3.4-1" */
	char*                       element_id;    /* the node or edge, NULL for the document */
	char*                       message;
	int                         foreign;       /* a construct outside the FA element set, not a draft fault */
	struct _CyberiadaFAFinding* next;
} CyberiadaFAFinding;
	
typedef struct _CyberiadaMetaStringList {
	char*                            name;
	size_t                           name_len;
	char*                            value;
	size_t                           value_len;
	struct _CyberiadaMetaStringList* next; 
} CyberiadaMetaStringList;

/* SM metainformation */
typedef struct {
    char*                        standard_version;       /* HSM standard version (required parameter) */
	size_t                       standard_version_len;
    char                         transition_order_flag;  /* transition order flag (0 = not set, 1 = transition first, 2 = exit first) */
    char                         event_propagation_flag; /* event propagation flag (0 = not set, 1 = block events, 2 = propagate events) */
	CyberiadaMetaStringList*     strings;
} CyberiadaMetainformation;

/* SM document node coordinates format */
typedef HTCoordFormat CyberiadaGeometryCoordFormat;

/* SM document edges source/target point placement & coordinates format */
typedef HTEdgeFormat CyberiadaGeometryEdgeFormat;

/* SM document transition routes: htRoutingPolyline (the default) or
   htRoutingOrthogonal (the runs along and across the flow) */
typedef HTRouting CyberiadaLayoutRouting;

/* the options of the geometry reconstruction, update and arrange */
typedef struct {
	CyberiadaLayoutRouting           routing;              /* the shape of the transition routes */
} CyberiadaLayoutOptions;

/* Cyberiada GraphML document geometry format */
typedef enum {
    cybgeomNone = 0,                                       /* No geometry */
    cybgeomShort = 1,                                      /* Base (short) geometry */
    cybgeomFull = 2                                        /* Full (extend) geometry */
} CyberiadaGeometryFormat;
	
/* SM document */
typedef struct {
    char*                            format;               /* SM document format string (additional info) */
    size_t                           format_len;           /* SM document format string length */
    CyberiadaMetainformation*        meta_info;            /* SM document metainformation */
	CyberiadaGeometryFormat          geometry_format;      /* SM document geometry format */ 
	CyberiadaGeometryCoordFormat     node_coord_format;    /* SM document node geometry coordinates format */
	CyberiadaGeometryCoordFormat     edge_coord_format;    /* SM document edge (source/target points) geometry coordinates format */
	CyberiadaGeometryCoordFormat     edge_pl_coord_format; /* SM document edge (polylines) geometry coordinates format */
	CyberiadaGeometryEdgeFormat      edge_geom_format;     /* SM document edges geometry format */ 
	CyberiadaRect*                   bounding_rect;        /* SM document bounding rect */
    CyberiadaSM*                     state_machines;       /* State machines */
} CyberiadaDocument;

/* Cyberiada GraphML Library supported formats */
typedef enum {
    cybxmlCyberiada10 = 0,                                 /* Cyberiada 1.0 format */
    cybxmlYED = 1,                                         /* Old YED-based Berloga/Ostranna format:
															  the dialect is detected while reading,
															  the Ostranna one is written */
    cybxmlYEDOstranna = 2,                                 /* Write the yEd Ostranna dialect */
    cybxmlYEDBerloga16 = 3,                                /* Write the yEd Berloga 1.6 dialect */
    cybxmlLapki = 4,                                       /* Write the Lapki IDE dialect of Cyberiada 1.0
															  (cyberiadaml-js/py 1.x), read as Cyberiada 1.0 */
    cybxmlUnknown = 99                                     /* Format is not specified */
} CyberiadaXMLFormat;

/* Check if the format is one of the yEd dialects */
#define CYBERIADA_FORMAT_IS_YED(f)                        ((f) == cybxmlYED || \
														   (f) == cybxmlYEDOstranna || \
														   (f) == cybxmlYEDBerloga16)
	
/* Cyberiada GraphML Library import/export flags */
#define CYBERIADA_FLAG_NO                                 0

#define CYBERIADA_FLAG_NODES_ABSOLUTE_GEOMETRY            0x1    /* convert imported nodes geometry to absolute coordinates */ 
#define CYBERIADA_FLAG_NODES_LEFTTOP_LOCAL_GEOMETRY       0x2    /* convert imported nodes geometry to left-top-oriented local coordinates */
#define CYBERIADA_FLAG_NODES_CENTER_LOCAL_GEOMETRY        0x4    /* convert imported nodes geometry to center-oriented local coordinates */
#define CYBERIADA_FLAG_NODES_GEOMETRY                     (CYBERIADA_FLAG_NODES_ABSOLUTE_GEOMETRY | \
														   CYBERIADA_FLAG_NODES_LEFTTOP_LOCAL_GEOMETRY | \
														   CYBERIADA_FLAG_NODES_CENTER_LOCAL_GEOMETRY)

#define CYBERIADA_FLAG_EDGES_ABSOLUTE_GEOMETRY            0x8    /* convert imported edges geometry to absolute coordinates */ 
#define CYBERIADA_FLAG_EDGES_LEFTTOP_LOCAL_GEOMETRY       0x10   /* convert imported edges geometry to left-top-oriented local coordinates */
#define CYBERIADA_FLAG_EDGES_CENTER_LOCAL_GEOMETRY        0x20   /* convert imported edges geometry to center-oriented local coordinates */
#define CYBERIADA_FLAG_EDGES_GEOMETRY                     (CYBERIADA_FLAG_EDGES_ABSOLUTE_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_LEFTTOP_LOCAL_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_CENTER_LOCAL_GEOMETRY)
	
#define CYBERIADA_FLAG_EDGES_PL_ABSOLUTE_GEOMETRY         0x40   /* convert imported edge polylines geometry to absolute coordinates */ 
#define CYBERIADA_FLAG_EDGES_PL_LEFTTOP_LOCAL_GEOMETRY    0x80  /* convert imported edge polylines geometry to left-top-oriented local coordinates */
#define CYBERIADA_FLAG_EDGES_PL_CENTER_LOCAL_GEOMETRY     0x100  /* convert imported edge polylines geometry to center-oriented local coordinates */
#define CYBERIADA_FLAG_EDGES_PL_GEOMETRY                  (CYBERIADA_FLAG_EDGES_PL_ABSOLUTE_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_PL_LEFTTOP_LOCAL_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_PL_CENTER_LOCAL_GEOMETRY)

#define CYBERIADA_FLAG_CENTER_EDGE_GEOMETRY               0x200  /* convert imported geometry to center edge coordinates */
#define CYBERIADA_FLAG_BORDER_EDGE_GEOMETRY               0x400 /* convert imported geometry to border edge coordinates (left-top) */
#define CYBERIADA_FLAG_EDGE_TYPE_GEOMETRY                 (CYBERIADA_FLAG_CENTER_EDGE_GEOMETRY | \
														   CYBERIADA_FLAG_BORDER_EDGE_GEOMETRY)

#define CYBERIADA_FLAG_ANY_GEOMETRY                       (CYBERIADA_FLAG_NODES_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_GEOMETRY | \
														   CYBERIADA_FLAG_EDGES_PL_GEOMETRY | \
														   CYBERIADA_FLAG_EDGE_TYPE_GEOMETRY)

#define CYBERIADA_FLAG_RECONSTRUCT_GEOMETRY               0x800 /* reconstruct absent node/edge geometry on import */
#define CYBERIADA_FLAG_RECONSTRUCT_SM_GEOMETRY            0x1000 /* reconstruct absent SM geometry on import */
#define CYBERIADA_FLAG_RECONSTRUCT_FULL_GEOMETRY          0x2000 /* reconstruct full geometry on import */
#define CYBERIADA_FLAG_SKIP_GEOMETRY                      0x4000 /* skip geometry node/edge during import/export */
#define CYBERIADA_FLAG_SHRINK_GEOMETRY                    0x8000 /* shrink geometry node/edge during import/export */
#define CYBERIADA_FLAG_ROUND_GEOMETRY                     0x10000 /* export geometry with round coordinates to 0.001 */
#define CYBERIADA_FLAG_EXPORT_GEOMETRY                    (CYBERIADA_FLAG_SKIP_GEOMETRY | \
														   CYBERIADA_FLAG_SHRINK_GEOMETRY | \
														   CYBERIADA_FLAG_ROUND_GEOMETRY)

#define CYBERIADA_FLAG_FLATTENED                          0x20000 /* the document is flattened  */
#define CYBERIADA_FLAG_CHECK_INITIAL                      0x40000 /* check initial state on the top level  */
#define CYBERIADA_FLAG_STRICT_ACTION_ENTRIES              0x80000 /* check unique entry/exit action entries  */
#define CYBERIADA_FLAG_SKIP_EMPTY_BEHAVIOR                0x100000 /* skip empty behaviour in actions  */
#define CYBERIADA_FLAG_SIMPLIFY_IDS                       0x200000 /* simplify node/edge identifiers  */
#define CYBERIADA_FLAG_SKIP_META                          0x400000 /* skip meta-information and format from graphml */
#define CYBERIADA_FLAG_STRICT                             0x800000 /* check the optional requirements of the standard */
#define CYBERIADA_FLAG_ARCHITECTURE                       0x1000000 /* read an architecture document too (import only) */
#define CYBERIADA_FLAG_NON_GEOMETRY                       (CYBERIADA_FLAG_FLATTENED | \
														   CYBERIADA_FLAG_CHECK_INITIAL | \
														   CYBERIADA_FLAG_STRICT_ACTION_ENTRIES | \
														   CYBERIADA_FLAG_SKIP_EMPTY_BEHAVIOR | \
														   CYBERIADA_FLAG_SIMPLIFY_IDS | \
														   CYBERIADA_FLAG_SKIP_META | \
														   CYBERIADA_FLAG_STRICT | \
														   CYBERIADA_FLAG_ARCHITECTURE)


#include "cyberiadaml_iso.h"
#include "cyberiadaml_diff.h"

/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML error codes
 * ----------------------------------------------------------------------------- */

#define CYBERIADA_NO_ERROR                0
#define CYBERIADA_XML_ERROR               -1
#define CYBERIADA_FORMAT_ERROR            -2
#define CYBERIADA_ACTION_FORMAT_ERROR     -3
#define CYBERIADA_METADATA_FORMAT_ERROR   -4
#define CYBERIADA_NOT_FOUND               -5
#define CYBERIADA_BAD_PARAMETER           -6
#define CYBERIADA_ASSERT                  -7
#define CYBERIADA_NOT_IMPLEMENTED         -8
#define CYBERIADA_MEMORY_ERROR            -9
#define CYBERIADA_FA_ERROR                -10 /* a type/ fa document breaks the EXT-FA rules */
#define CYBERIADA_ARCH_ERROR              -11 /* an architecture document breaks the EXT-ARCH rules */
#define CYBERIADA_CONSTRAINT_ERROR        -12 /* a document breaks the PNST 984 constraints (the check only) */
#define CYBERIADA_AMBIGUOUS_ERROR         -13 /* a text reference fits several elements */

/* -----------------------------------------------------------------------------
 * The Cyberiada GraphML library functions
 * ----------------------------------------------------------------------------- */

    /* Allocate the SM document structure in memory (for heap usage) */
    CyberiadaDocument* cyberiada_new_sm_document(void);

    /* Initialize the SM structure */
	/* Do not use the structure before the initialization! */
    int cyberiada_init_sm_document(CyberiadaDocument* doc);

    /* Deep copy the SM structure */
    CyberiadaDocument* cyberiada_copy_sm_document(CyberiadaDocument* source_doc);
	
    /* Cleanup the content of the SM structure */
	/* Free the allocated memory of the structure content but not the structure itself */
    int cyberiada_cleanup_sm_document(CyberiadaDocument* doc);
		
    /* Free the allocated SM structure with the content (for heap usage) */
    int cyberiada_destroy_sm_document(CyberiadaDocument* doc);

    /* Read an XML file and decode the SM structure */
    /* Allocate the SM document structure first */
    int cyberiada_read_sm_document(CyberiadaDocument* doc, const char* filename, CyberiadaXMLFormat format, int flags);

    /* Encode the SM document structure and write the data to an XML file */
    int cyberiada_write_sm_document(CyberiadaDocument* doc, const char* filename, CyberiadaXMLFormat format, int flags);

    /* Decode the SM structure */
    /* Allocate the SM document structure first */
    int cyberiada_decode_sm_document(CyberiadaDocument* doc, const char* buffer, size_t buffer_size,
									 CyberiadaXMLFormat format, int flags);

    /* Encode the SM document structure */
    int cyberiada_encode_sm_document(CyberiadaDocument* doc, char** buffer, size_t* buffer_size,
									 CyberiadaXMLFormat format, int flags);
	
	/* Encode the document in the text notation CyberiadaML-Text (experimental, the notation is
	   a draft); CYBERIADA_FLAG_SKIP_META leaves out the format line and the metainformation */
	int cyberiada_encode_text(CyberiadaDocument* doc, int flags, char** buffer, size_t* buffer_size);

	/* Find the element by its text notation reference (experimental): a node or a transition,
	   the other pointer is NULL; CYBERIADA_NOT_FOUND, CYBERIADA_AMBIGUOUS_ERROR otherwise */
	int cyberiada_find_text_reference(CyberiadaDocument* doc, const char* reference,
									  CyberiadaNode** node, CyberiadaEdge** edge);

	/* The reference find_text_reference finds the node or the transition by (experimental);
	   the caller frees the string */
	int cyberiada_get_text_reference(CyberiadaDocument* doc, const char* id, char** reference);

    /* Print the SM structure to stdout */
    int cyberiada_print_sm_document(CyberiadaDocument* doc);

	/* Print the node structure to stdout using indent of <level> spaces */
	int cyberiada_print_node(CyberiadaNode* node, int level);

	/* Print the edge structure to stdout */	
	int cyberiada_print_edge(CyberiadaEdge* edge);
	
	/* Allocate and initialize the SM structure in memory */
	CyberiadaSM* cyberiada_new_sm(void);

	/* Get SM graph size (vertexes and edges) */
	int cyberiada_sm_size(CyberiadaSM* sm, size_t* v, size_t* e, int ignore_comments, int ignore_regions);

	/* Free the SM structure */	
	int cyberiada_destroy_sm(CyberiadaSM* sm);
	
	/* Allocate and initialize the SM node structure in memory */
	CyberiadaNode* cyberiada_new_node(const char* id);

	/* Allocate and initialize the SM edge structure in memory */
	CyberiadaEdge* cyberiada_new_edge(const char* id, const char* source, const char* target, int external);

	/* Allocate and initialize the SM comment data structure in memory */
	CyberiadaCommentData* cyberiada_new_comment_data(void);

	/* Allocate and initialize the SM link structure in memory */
	CyberiadaLink* cyberiada_new_link(const char* ref);

	/* Allocate and initialize the SM comment subject structure in memory */
	CyberiadaCommentSubject* cyberiada_new_comment_subject(CyberiadaCommentSubjectType type);

	/* Allocate and initialize the SM action structure in memory */
	CyberiadaAction* cyberiada_new_action(CyberiadaActionType type, const char* trigger, const char* guard, const char* behavior);

	/* Check the presence of the SM document geometry, return 1 if there is any geometry object available */
	int cyberiada_document_has_geometry(CyberiadaDocument* doc);
	
	/* Clean the SM document geometry */
	int cyberiada_clean_document_geometry(CyberiadaDocument* doc);

	/* Reconstruct the SM document geometry from scratch */
	int cyberiada_reconstruct_document_geometry(CyberiadaDocument* doc, int reconstruct_sm);
	/* the geometry update: the layout seeded by the existing geometry, which is kept */
	int cyberiada_update_document_geometry(CyberiadaDocument* doc, int reconstruct_sm);
	/* the geometry arrange: the layout anew, seeded by the existing geometry
	   (its bands, order, directions and minimum sizes), nothing kept */
	int cyberiada_arrange_document_geometry(CyberiadaDocument* doc, int reconstruct_sm);

	/* the default layout options: the polyline routes */
	void cyberiada_default_layout_options(CyberiadaLayoutOptions* options);
	/* the reconstruction, the update and the arrange with the layout options;
	   NULL options are the defaults */
	int cyberiada_reconstruct_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
													 const CyberiadaLayoutOptions* options);
	int cyberiada_update_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
												const CyberiadaLayoutOptions* options);
	int cyberiada_arrange_document_geometry_with(CyberiadaDocument* doc, int reconstruct_sm,
												 const CyberiadaLayoutOptions* options);
	
	/* Change the SM document geometry format and convert the SMs geometry data */
	int cyberiada_convert_document_geometry(CyberiadaDocument* doc,
											CyberiadaGeometryCoordFormat new_node_coord_format,
											CyberiadaGeometryCoordFormat new_edge_coord_format,
											CyberiadaGeometryCoordFormat new_edge_pl_coord_format,
											CyberiadaGeometryEdgeFormat new_edge_format);

    /* Allocate and initialize the SM metainformation structure in memory */
	CyberiadaMetainformation* cyberiada_new_meta(void);
	
	/* Initialize and copy string. Use this function to initialize strings in Cyberiada structures */
	int cyberiada_copy_string(char** target, size_t* size, const char* source);

	/* Encode metainformation to string */
	int cyberiada_encode_meta(CyberiadaMetainformation* meta, char** meta_body, size_t* meta_body_len);

	/* Initialize new metainfo string parameter */
	CyberiadaMetaStringList* cyberiada_new_meta_string(const char* _name, const char* _value);
	
    /* Free metainformation struct */
	int cyberiada_destroy_meta(CyberiadaMetainformation* meta);

	/* List the broken constraints of the PRIMS standard (PNST 984) a reader does not refuse;
	   CYBERIADA_CONSTRAINT_ERROR with the list, CYBERIADA_NO_ERROR and NULL without them */
	int cyberiada_check_sm_document(const CyberiadaDocument* doc, CyberiadaSMFinding** findings);

	/* Free the list of the broken constraints */
	int cyberiada_destroy_sm_findings(CyberiadaSMFinding* findings);

	/* Check the document is a finite automaton diagram (the metainformation parameter type/ fa) */
	int cyberiada_document_is_fa(const CyberiadaDocument* doc);

	/* List every EXT-FA violation of a type/ fa document, whatever the flags it was read with;
	   CYBERIADA_FA_ERROR with the list, CYBERIADA_NO_ERROR and NULL without violations */
	int cyberiada_check_fa_document(const CyberiadaDocument* doc, CyberiadaFAFinding** findings);

	/* Free the list of the EXT-FA violations */
	int cyberiada_destroy_fa_findings(CyberiadaFAFinding* findings);

	/* Allocate / initialize an architecture document: the format, the empty metainformation
	   and the root node with the id of the root graph (NULL: G); free it as an SM document */
	CyberiadaDocument* cyberiada_new_arch_document(const char* root_id);
	int cyberiada_init_arch_document(CyberiadaDocument* doc, const char* root_id);

	/* Check the document is an architecture (its format) */
	int cyberiada_document_is_architecture(const CyberiadaDocument* doc);

	/* The records of an element, a level or a connection: the value of the first record
	   of the name or NULL; set replaces the value in place or appends the record; remove
	   returns CYBERIADA_NOT_FOUND for a missing name */
	const char* cyberiada_record_value(const CyberiadaMetaStringList* records, const char* name);
	int cyberiada_set_record(CyberiadaMetaStringList** records, const char* name, const char* value);
	int cyberiada_remove_record(CyberiadaMetaStringList** records, const char* name);

	/* List every EXT-ARCH violation of an architecture, whatever the flags it was read with;
	   CYBERIADA_ARCH_ERROR with the list, CYBERIADA_NO_ERROR and NULL without violations */
	int cyberiada_check_arch_document(const CyberiadaDocument* doc, CyberiadaArchFinding** findings);

	/* Free the list of the EXT-ARCH violations */
	int cyberiada_destroy_arch_findings(CyberiadaArchFinding* findings);

	/* Free the list of actions */
	int cyberiada_destroy_action(CyberiadaAction* action);
	
	/* Find node by id, return NULL if not found */
	CyberiadaNode* cyberiada_graph_find_node_by_id(CyberiadaNode* root, const char* id);
	
	/* Find first node by type, return NULL if not found */
	CyberiadaNode* cyberiada_graph_find_node_by_type(CyberiadaNode* root, CyberiadaNodeTypeMask mask);

	/* Get the string description of the library error code */
	const char* cyberiada_error_str(int error_code);

	/* Cleanup the global library state */
	/* Optional; call once at the process exit, after all threads finished using the library */
	int cyberiada_cleanup_library(void);

#ifdef __cplusplus
}
#endif
    
#endif
