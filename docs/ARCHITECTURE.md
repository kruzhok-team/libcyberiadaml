# The Cyberiada GraphML Library Architecture

This document describes the internal structure of `libcyberiadaml`, the base C
library for reading and writing CyberiadaML GraphML files with Hierarchical
State Machine (HSM) diagrams and the architecture documents of the
`Cyberiada-GraphML-Architecture-1.0` dialect (`API.md`, EXT-ARCH).

## Components

```
                        +--------------------------------------+
                        |            client program            |
                        |    (cybparser, libcyberiadamlpp)     |
                        +------------------+-------------------+
                                           | public API calls
                                           v
 +------------------+     +--------------------------------------+
 |     libxml2      |<----|            cyberiadaml.c             |
 | (DOM, xmlWriter) | XML |  read / write / decode / encode      |
 +------------------+     |  dialect detection, GraphML keys,    |
                          |  processor-state tables              |
                          +--+------+------+------+------+------+
                             |      |      |      |      |
              action text    | meta |  XML walk   |      |  rename ids
                    v        |  v   |   state     |      |      v
          +--------------+   | +----------+       |      | +----------------+
          | cyb_actions  |   | | cyb_meta |       |      | | cyb_graph_recon|
          | (regexps per |   | +----------+       |      | +----------------+
          |  dialect)    |   |      +-------------+---+  |
          +------+-------+   |      | cyb_node_stack   |  |  geometry
                 |           |      +------------------+  |  import/export
                 v           |  lifecycle, print          |      v
          +--------------+   |      v                     | +-------------+     +-----------+
          | cyb_regexps  |   | +-----------+              | | geometry.c  |---->| libhtgeom |
          +--------------+   | | cyb_types |              | | convert,    |     | (coords   |
                             | +-----------+              | | clean,      |     |  math)    |
   leaf utilities:           |      +----------------+    | | reconstruct |     +-----------+
   cyb_string, cyb_structs,  |      | cyb_graph      |    | +-------------+
   utf8enc, cyb_file,        |      | (find/add)     |    |
   cyb_error.h               |      +----------------+    |
                             |                            |

 +---------------------+  independent of cyberiadaml.c, work on CyberiadaSM:
 |     isomorph.c      |  the isomorphism check: the structural similarity
 +---------------------+  of two diagrams
 |       diff.c        |  the revision diff: two revisions of one document,
 +---------------------+  paired by the ids
 |     cyb_text.c      |  CyberiadaML-Text: the names instead of the ids
 +---------------------+
```

The call direction is strictly downward: `cyberiadaml.c` is the only module
that touches XML and the only caller of `cyb_meta` (decode path),
`cyb_graph_recon` and `geometry.c`. Nothing calls back up. `isomorph.c`,
`diff.c`, `cyb_text.c` and `geometry.c` do not depend on the parser and can be used on
documents constructed programmatically.

## Modules

| Module | Role |
|---|---|
| `cyberiadaml.h` | The public header: the core types, flags, error codes and prototypes. Installed to `include/cyberiada/`. |
| `cyberiadaml_iso.h` | The public isomorphism check header (result structure, flags, prototypes); installed next to `cyberiadaml.h` and included by it. |
| `cyberiadaml_diff.h` | The public revision diff header (options, result structures, flags, prototypes); installed next to `cyberiadaml.h` and included by it. |
| `cyberiadaml.c` | GraphML reader and writer: key tables, dialect detection, the DOM-walk processor, both format writers, the `read`/`write`/`decode`/`encode` entry points. |
| `cyb_types.c/.h` | Lifecycle of the core structures: `new_*`, deep `copy_*`, `destroy_*`, `print_*` for document / SM / node / edge / action / link / comment. |
| `cyb_graph.c/.h` | Graph primitives: find node by id/type, find edge, add node/edge with type-aware placement. |
| `cyb_graph_recon.c/.h` | Node and edge identifier reconstruction and simplification (`CYBERIADA_FLAG_SIMPLIFY_IDS`), backed by a rename list. |
| `cyb_meta.c/.h` | Metainformation lifecycle, encode/decode of the metadata comment body, `standardVersion` validation. |
| `cyb_actions.c` | Regex-driven parsing of state/transition action text into `CyberiadaAction` lists (`trigger [guard] / behavior`); legacy yEd block splitting; action comparison for the diff. |
| `cyb_regexps.c` | Compilation and release of the action regexps; carries per-parse dialect flags (`berloga_legacy`, `arena_legacy`, `flattened_regexps`). |
| `cyb_regex.h` | Platform wrapper selecting the regex backend: POSIX `<regex.h>` on Linux, `pcre2posix` elsewhere (`CYBERIADA_PCRE2_REGEXPS`). |
| `cyb_string.c/.h` | String copy/append/trim helpers; `MAX_STR_LEN` bounds only the attribute buffers. |
| `cyb_structs.c/.h` | One generic `{key, data, next}` node reused as stack, list and queue. |
| `cyb_node_stack.c/.h` | Typed stack tracking (current XML element, current node) during the DOM walk. |
| `geometry.c/.h` | Bridge to libhtgeom: Cyberiada graph -> `HTDocument` -> convert / reconstruct -> back. Clean, round and validation helpers. |
| `isomorph.c` | Graph isomorphism check: the structural similarity of two state machines (prototypes in `cyberiadaml_iso.h`). |
| `cyb_arch.c/.h` | The EXT-ARCH rules of an architecture document (the strict read/write and `cyberiada_check_arch_document`), the records parser and encoder, the record helpers, the architecture constructors. |
| `cyb_constraints.c` | The ПНСТ 984 constraints a valid document may break (`cyberiada_check_sm_document`). |
| `cyb_text.c` | CyberiadaML-Text: the writer and the search of an element by its reference. |
| `diff.c` | Revision diff: the pairs of the elements of two revisions by their verified ids, with their differences (prototypes in `cyberiadaml_diff.h`). |
| `utf8enc.c/.h` | Escape/unescape of non-ASCII bytes around action text. |
| `cyb_file.c/.h` | `cyberiada_fopen()`: a UTF-8 file name, opened as wide on Windows where the narrow `fopen` takes the ANSI code page. |
| `cyb_error.h` | `DEBUG()` / `ERROR()` reporting macros. |
| `parser/parser.c` | `cybparser`, the reference command line tool: `print`, `convert`, `isomorph` (the isomorphism check report), `diff` (the revision diff, a line per changed element, exit 1 when the documents differ), `listing` (the elements one per line, the textconv driver of git), `check` (the broken ПНСТ 984 constraints, exit 1 when found). On Windows the arguments come from the wide command line in UTF-8, the file names of the library. |

## The reading pipeline

```
 file/buffer
     |
     v
 flattened-file probe ──────────────► flattened_regexps flag
     |
     v
 libxml2 DOM parse
     |
     v
 namespace check ── yWorks ns? ──► yEd family ── SchemeName? ──► Berloga (<1.6 / 1.6)
     |                                    └────────────────────► Ostranna / Orbita
     ├─ gFormat Cyberiada-GraphML-Architecture-1.0 ── no CYBERIADA_FLAG_ARCHITECTURE? ──► FORMAT_ERROR
     │                                             └── the architecture table
     └─ otherwise ──► Cyberiada-GraphML-1.0 ── referenceGraphID key? ──► Arena dialect
                                           └── non-strict repairs? ──────► Lapki dialect
     |
     v
 recursive DOM walk + pushdown automaton
   (GraphProcessorState, one transition table per family,
    cyb_node_stack holds the current XML element/node)
     |
     +──► action text ──► cyb_actions (dialect regexps) ──► CyberiadaAction list
     +──► meta comment ──► cyb_meta decode ──► CyberiadaMetainformation
     |
     v
 post-processing: edge source/target resolution, id simplification (flag),
 geometry import (geometry.c): fix source coord format by dialect,
 convert to the caller-requested formats, optional reconstruction
     |
     +──► graph checks (pseudostates, geometry, ids; the strict rows with the flag)
     +──► EXT-FA checks (cyb_fa.c) when the metadata says type/ fa, in any mode
     +──► EXT-ARCH checks (cyb_arch.c) of an architecture, in any mode
     |
     v
 CyberiadaDocument
```

The parser is a table-driven pushdown automaton: the `GraphProcessorState`
enum enumerates the processing states, and two transition tables (one for the
Cyberiada format, one for the yEd family) map (state, XML element) to a
handler function. The architecture gets a third table: the root graph without
`dStateMachine`, the element and level nodes with their records, the nested
graphs of the ports and of the levels, the `port` and `junction` vertices, the
connections and the comment links; the implicit root node is made at the root
graph. The records follow the line grammar of the compat-tests validator (a
header `name/ value`, continuation lines, the blank lines between the chunks),
not the chunk splitting of the metadata. The automaton is dispatched over a recursive DOM traversal.

All mutable parsing state travels in a per-document parser context (the
action regexps with their dialect flags and the key map binding non-default
GraphML key ids to the standard attributes); the key catalog itself is
constant, so concurrent document decoding is safe.

### Input dialects

The public format enum has two values plus auto-detection; internally six
dialects are distinguished and reported via `CyberiadaDocument.format`:

| `doc->format` string | Family | Detection |
|---|---|---|
| `Cyberiada-GraphML-1.0` | Cyberiada | default (no yWorks namespace) |
| `Cyberiada-GraphML-Architecture-1.0` | Architecture | the `gFormat` value; read only with `CYBERIADA_FLAG_ARCHITECTURE` |
| `Cyberiada-GraphML-Arena` | Cyberiada | non-standard `referenceGraphID` key; relaxed edge-id parsing; non-strict: node points (centre, y up) read as rects, label points dropped |
| `Cyberiada-GraphML-Lapki` | Cyberiada | non-strict only: `lapkiVisual` meta or a repair applied — region graph id = node id renamed `<id>::region`, point on a rect node read as a loose rect, `-1 x -1` rect read as a point, repeated `CGML_META` dropped (its parameters too), the first of repeated meta parameters kept and `undefined` ones dropped, `gFormat` without the version, `dLapki*` data skipped, `CGML_COMPONENT` + `id/` renamed `CGML_COMPONENT <id>`, meta edges dropped, repeated edge ids `<id>#N`, a nameless machine named by its graph id, the initial transition text without `/` read as its behavior |
| `yEd Berloga` | yEd | `SchemeName` attribute, Berloga AD < 1.6 action syntax |
| `yEd Berloga-1.6` | yEd | `SchemeName` attribute, Berloga AD 1.6 action syntax |
| `yEd Ostranna` | yEd | yWorks namespace default (also the Orbita Simulator) |

A separate "flattened" heuristic (no two consecutive whitespace characters in
the whole document) selects an alternative action-regexp set before parsing.

## The writing pipeline

Two writers built on libxml2 `xmlTextWriter`:

* `cybxmlCyberiada10` — emits `Cyberiada-GraphML-1.0` documents (the standard
  key set, metainformation comment first, edges in one block);
* `cybxmlYED` — emits the legacy yEd format; restricted to single-SM
  documents;
* `cybxmlLapki` — the Cyberiada writer over a copy turned into the Lapki IDE
  dialect read by cyberiadaml-js/py 1.x (lapki-client, lapki-compiler):

```
 copy ─► layout of the absent geometry (states, choices, pseudostates, comments)
      ─► CGML_META in every machine (the platform is per machine there)
      ─► CGML_COMPONENT + id/ parameter, label and comment points
      ─► the initial transition behavior without a slash
      ─► refused: no platform, other formal comments, completion transitions
```

An architecture document goes through `cybxmlCyberiada10` alone:
`gFormat` `Cyberiada-GraphML-Architecture-1.0`, the keys of the dialect (no
`dStateMachine`, `dRegion`, `dSubmachineState`, `dCollapsed`, `dFormalName`),
the root graph under the id of the root node, `CGML_META` first, the other
nodes in their order, the records as `name/ value` chunks, the edges in one
block. A draft declares the state machine keys its nodes use. The yEd and
Lapki writers return `CYBERIADA_BAD_PARAMETER`.

Geometry conversion flags are rejected on export: the target format dictates
the output geometry. Export-only flags (skip / shrink / round) are applied by
`geometry.c` before serialization.

## Geometry

There are three node coordinate systems (see libhtgeom for the math):

1. Cyberiada-GraphML 1.0 — hierarchical, relative to the parent's top-left
   corner;
2. legacy yEd — absolute;
3. Qt QGraphicsView — hierarchical, relative to the parent node center
   (the in-memory default).

All conversion, cleaning, rounding and reconstruction is delegated to
libhtgeom through `geometry.c`: the document is translated to an `HTDocument`
tree, transformed, and written back. On import the *source* format is fixed by
the detected dialect; the target formats come from the import flags (default:
center-local nodes/edges/polylines, border edge points). Missing geometry can
be reconstructed with the `CYBERIADA_FLAG_RECONSTRUCT_*` flags (the
preserving fill-in of the missing geometry) or rebuilt from the structure
by the standalone `cyberiada_reconstruct_document_geometry()`, or completed
around the existing geometry by `cyberiada_update_document_geometry()`, or laid
out anew as the existing geometry is arranged - its bands, order, directions and
minimum sizes - by `cyberiada_arrange_document_geometry()`; the `_with` calls
take the layout options (the orthogonal routes); the bridge
passes the node roles (`HTNodeRole`) and the text-size estimates of the
states, the comments and the transition labels to the libhtgeom layered
layout (10 px per character, 20 px per line, 8 px margins: a state at least
300x200; a composite's title, entry and internal actions as its header and
its exit block as the footer band at the bottom, as the editor draws it, the
region between them; a comment's body wrapped at 40 characters plus its name
line, at least 200x100 - the editor's default box). The meta node and the component
comments (`CGML_COMPONENT`, hidden in the editors) without geometry take no
part in the layout.

An architecture converts as a state machine: the elements and the
levels as states, the ports as the entry and exit points (a point relative to
its element), the junctions as points relative to their root or level, the
connections as transitions. It has no layout yet: the `RECONSTRUCT` flags are
ignored on it, and the reconstruct, update and arrange calls return
`CYBERIADA_NOT_IMPLEMENTED`; a port without a point is placed by the editor
from the definition of its element.

## Isomorphism check and revision diff

Two algorithms answer two questions about a pair of state machines:

```
 isomorph.c                                  diff.c
+------------------------------------+      +------------------------------------+
| the isomorphism check              |      | the revision diff                  |
| two diagrams, maybe two authors:   |      | two revisions of one document:     |
| ids mean nothing, the structure    |      | ids mean identity, checked by the  |
| and the texts pair the nodes       |      | contents; unpaired: added, removed |
+------------------------------------+      +------------------------------------+
  verdict + the differing pairs               every pair + its flags, the meta,
  cyberiada_check_sm_isomorphism()            the state machines
                                              cyberiada_diff_documents(), _sms()
  cybparser isomorph                          cybparser diff, libcyberiadamlpp
```

They share only `cyberiada_compare_node_actions()` (cyb_actions.c).

`cyberiada_check_sm_isomorphism()` compares two `CyberiadaSM` graphs:

1. enumerate vertexes with their in/out degrees;
2. build a candidate-match matrix (every pair of compatible types) and the
   proximity matrices over nodes and edges;
3. search permutation matrices in descending proximity order.

The verdict is a flag word — `identical` / `equal` / `isomorphic` /
different states / different initial / different edges — plus arrays of
changed node and edge pairs (with per-pair difference flags), added elements
and missing elements — gathered in the `CyberiadaIsomorphismResult` structure
and released with `cyberiada_cleanup_isomorphism_result()`. Action-level
comparison distinguishes different behavior, behavior order and behavior
arguments.

`cyberiada_diff_documents()` pairs the state machines (id, title, order) and
the metainformation (by name), then `cyberiada_diff_sms()` pairs the elements of
each pair of state machines:

```
 sm1, sm2
    |
    v
 the nodes, parents before children        an id index of sm2 (sorted)
    same id + compatible type  ----------> the evidence:
    + the evidence holds                     2  equal title, actions, comment text
    repeated while new pairs appear          1  paired parents, the same place,
    |                                           the only one of its type,
    |                                           a paired neighbour by its trigger
    v                                        a pair at 2
 the edges: the id with paired ends; the paired ends + the trigger; the paired ends
    |
    v
 every pair compared -> CYBERIADA_DIFF_FLAG_*; unpaired -> ADDED / REMOVED
```

The diff takes an architecture as well: the elements, ports,
junctions, levels and connections pair by their ids and the same kind, the
evidence being the equal records; a changed, added, removed or moved record is
a change of its element, level or connection (a new
`CYBERIADA_DIFF_FLAG_RECORDS`, `0x100000`). The isomorphism check returns
`CYBERIADA_NOT_IMPLEMENTED` for an architecture.

No pass pairs the leftovers by their structure: an element whose id changed is
removed and added, and the isomorphism check is the tool for the diagrams
renumbered or drawn anew. The geometry is compared as stored, so both documents
come in the same coordinate format, the left-top one being the meaningful
basis.

### The listing

`cybparser listing <graph>` prints a document as the text a person reads in `git diff`:
the revision diff of an empty document and the document, every element added, written a
line per element and indented by its nesting.

```
 <graph> (any format print reads)    an empty document
        \                              /
         cyberiada_diff_documents(empty, doc)    the pairs in the order of the diff
                        |
                        v
 state machine <name>                        one per state machine
   <word> <name>[ (<id>)][ -> <reference>]   a node; the id only when the word and the
     entry: <behavior>                       name repeat; the states holding it first
     exit: <behavior>
     <trigger>[ [<guard>]]: <behavior>
     text: <body>
     color: <color>
   transition <source> -> <target>[ [<trigger>]]
     guard: <guard>   do: <behavior>   propagation: <value>   color: <color>
   link <comment> -> <subject>[: <fragment>]
 meta
   <name>: <value>                           not the editor's view state, regionGeometry
```

* The words are those of the editor: `state`, `submachine`, `comment`, `formal comment`,
  `initial`, `final`, `choice`, `terminate`, `shallow history`, `deep history`, `entry
  point`, `exit point`.
* An architecture (`cybparser` reads with `CYBERIADA_FLAG_ARCHITECTURE`) lists in the
  document order as `architecture <name>`, then `element <id>: <type>` with its other
  records as `<name>: <value>` and its ports as `port <name>`, `level <name>: <kind>`,
  `junction <id>`, `comment <id>` with its `text:`, `connection <end> -> <end>[ [<label>]]`
  (a port end as `<element>.<port>`), the links and the meta.
* A text of several lines continues under its first line, indented to its value.
* The geometry, the ids and the view state are left out, so a moved state is no change in
  `git diff`.
* An empty file prints nothing. A file the library cannot read is printed as it is, the
  reason on stderr, and the exit code is 0, so `git diff` still shows it.
* The output is the one of `hsm-git textconv` of the retired CyberiadaPro git plugin, so a
  repository configured for it keeps its diffs: the order of the binding — the links grouped
  by their comments, the comments in the order of the tree — and its view of a submachine
  state, which has no actions. A document the binding refuses, a state of several regions
  among them, is listed too, the nodes of every region under their state.

## The text notation

`cybparser text <graph>` prints a document in CyberiadaML-Text.

```
 CyberiadaDocument
        |  the metadata node and a single unnamed region are left out
        v
 TextIndex, one per state machine          the items in the document order
   TextItem: node, kind, parent, label     the label is the step of a path: Idle,
        |                                  "Doors open", #final2, Idle#2
        +------------------------+
        v                        v
 cyberiada_encode_text    cyberiada_find_text_reference, get_text_reference
        |                        |
        +--> text_resolve <------+         section 6 of the notation: the own level, the
                                           outer levels, the whole machine
```

* The writer takes the shortest tail of the path that `text_resolve` reads back as the same
  element, first without the regions, then with them, then from the top (`::`): a written
  reference is always read correctly.
* A name is written without the quotes when its letters are known ones (`text_letters`); any
  other name is quoted, which means the same.
* Several actions of a transition are written as several transitions.
* `defer` with a behavior, an error of the strict mode, keeps the behavior after the word.

The reader is planned as the GraphML one: a table `{state, symbol, handler}`, where the state is
the open element, the symbol is the kind of the line, and the stack follows the indent. The
references are resolved after the last line, as they may lead forward.

## Memory ownership

* Every structure has `new` / `copy` / `destroy` functions in `cyb_types.c`;
  the document owns its state machines, which own their nodes and edges.
* Every string field is paired with an explicit `_len` and must be set via
  `cyberiada_copy_string()`; the content strings have no length limit.
* `cyberiada_cleanup_sm_document()` frees the content but not the structure
  (for stack allocation); `cyberiada_destroy_sm_document()` frees both.
* The isomorphism result arrays are allocated by the check and released with
  `cyberiada_cleanup_isomorphism_result()`; the nodes/edges they point to
  belong to the compared documents.
* The diff results are allocated by the diff and released with
  `cyberiada_cleanup_document_diff()` / `cyberiada_cleanup_sm_diff()`; their
  element pointers belong to the compared documents, their meta strings to the
  result.

---

Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>.
This document is distributed under the GNU Free Documentation License
(version 1.3).
