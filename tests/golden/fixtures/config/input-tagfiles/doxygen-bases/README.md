# Doxygen sources of the library tagfiles

`lib.tag.xml` and `derived.tag.xml` are real Doxygen 1.18.0 output. A tagfile is the XML file a documentation tool writes to list its symbols and the page of each, so another project can link to them.

`lib.hpp` holds the classes, templates, aliases and namespaces the tests refer to. `derived.hpp` holds `lib2::derived`, which derives from `lib::QWidget`, and an alias template of `lib::wr`. Doxygen reads `lib.tag.xml` through `TAGFILES` while it writes `derived.tag.xml`, so the second names its base and lists nothing of the first.

The tests leave both headers out of the corpus (the symbols MrDocs extracts), as a split project does. A reference finds a member of `lib.hpp` only in a tagfile.

| Test | Refers to |
|---|---|
| `bases.cpp` | Inherited members of classes that derive from specializations, or alias them. |
| `forward-declared.cpp` | Members of classes the file only forward-declares. |
| `chain.cpp` | Members of a class that two tagfiles document. |

Regenerate with Doxygen 1.18.0, in this order, then update the golden outputs:

```
doxygen lib.Doxyfile
doxygen derived.Doxyfile
```
