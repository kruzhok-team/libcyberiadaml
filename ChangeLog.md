# libcyberiadaml project changelog

## Version 1.3.1 (unreleased)

Added:
- the text notation CyberiadaML-Text, experimental: `cyberiada_encode_text`,
  `cyberiada_find_text_reference`, `cyberiada_get_text_reference`, `cybparser text`.

## Version 1.3.0

Added:
- the check of the PNST 984 constraints `cyberiada_check_sm_document` and the command
  `cybparser check`.

Fixed:
- the strict mode refuses the equal names and formal names of the siblings, the equal
  formal names of the state machines, an identifier longer than 256 characters, the
  misplaced `key`, `data` and `edge` tags, a `rect` or a `point` without an attribute;
- several `do/` activities of a state are joined into one, as `entry/` and `exit/`;
- the revision diff pairs the regions of a state with several regions.

## Version 1.2.1

Added:
- cybparser: `listing` prints a diagram an element per line without the geometry, the
  textconv driver of `git diff` (the listing of `hsm-git textconv`).
- the architecture documents (`Cyberiada-GraphML-Architecture-1.0`, EXT-ARCH), read
  the ARCH-extension with the `CYBERIADA_FLAG_ARCHITECTURE` flag.

Fixed:
- Windows: a document with a non-ASCII file name is read with the format
  detection (`cybxmlUnknown`).
- Windows: cybparser takes non-ASCII file names from its command line in UTF-8,
  `listing` opens them so.

## Version 1.2.0

Added:
- the revision diff of two revisions of a document (`cyberiadaml_diff.h`).

Changed:
- cybparser: `diff` prints the revision diff of the two documents, 
  the former report of the isomorphism check is `isomorph`.

Fixed:
- the isomorphism check was corrected;
- resolve crash with the action comparison.

## Version 1.1.0

Added:
- the geometry arrange `cyberiada_arrange_document_geometry`;
- the layout options `CyberiadaLayoutOptions` (`cyberiada_default_layout_options`)
  and the calls `cyberiada_{reconstruct,update,arrange}_document_geometry_with`;
- the meta parameter `regionGeometry/ stored` (`CYBERIADA_META_REGION_GEOMETRY`);
- the bands of a composite as the editor draws it;
- the EXT-FA rules on a deterministic finite automaton;
- the geometry reconstruction and update give the comment links their ends
  (libhtgeom 1.3).

Changed:
- an FA output symbol is one line of any characters, as the escapes of FA 4
  allow (`.-`, `/`).

Fixed:
- the target point of a comment link to a transition is relative to the
  transition's source node, not to its target node.
- the strict mode refuses a comment link targeting a state machine or a region
  graph and a `dName` link to a transition.

## Version 1.0.8

Added:
- the geometry update `cyberiada_update_document_geometry` (libhtgeom 1.2): the
  existing geometry is kept, the geometry-less elements are laid out around it;
- the strict mode checks of the node identifiers unique in the whole document and
  of the component identifiers unique in their state machine;
- the non-strict mode reads the Arena node points as rects (centre, y up);
- the non-strict Lapki dialect (Lapki IDE, cyberiadaml-js/py 1.x), the `cybxmlLapki`
  format: writes the Lapki dialect read by lapki-client and lapki-compiler (`cybparser -t lapki`).
- the non-strict mode reads a rect on a pseudostate as its centre point.

Fixed:
- the geometry update gave a drawn transition without a label rect the
  estimated label size at the origin, written as its label rect.

## Version 1.0.7

Added:
- the full geometry reconstruction uses the libhtgeom 1.1 layered layout
  (the node roles, the sizes estimated from the state and transition texts,
  the adaptive direction: left-to-right at the machine level);
- the strict mode checks of the final CyberiadaML-GraphML 1.0 text

Fixed:
- minor bugs with the standard compatibility

## Version 1.0.6

The CyberiadaML-GraphML 1.0 (PNST_1044-2025) compatible version of the library.

Added:
- the strict mode (`CYBERIADA_FLAG_STRICT`) checking the requirements of the
  CyberiadaML-GraphML 1.0 standard;
- the yEd Ostranna / Berloga 1.6 export support;
- geometry reconstruction of the documents without geometry;
- new isomorphism API (`cyberiadaml_iso.h`);
- `cyberiada_error_str` and `cyberiada_cleanup_library` in the public interface;
- the ctest-based test suite, the architecture and the API documentation.

Fixed:
- geometry reconstruction update;
- submachine state subgraphs support;
- full CyberiadaML-GraphML 1.0 standard compatibility;
- the CMake package configuration is installed into its own directory.

## Version 1.0

Stable version of the library implementing the 1.0 version of
CyberiadaML-GrapML standard as well as the legacy yED HSM formats.

Known issues:
- document's geometry format was partially supported;
- geometry reconstruction was partially implemented;
- no transitions keywords support.
