# Every form of reference against a Doxygen tagfile

`forms.tag.xml` is real Doxygen 1.18.0 output, written from `forms.hpp` with `forms.Doxyfile`. The header holds one symbol for each form a reference can take:

- overloads by parameters and qualifiers
- class and function template specializations
- operators and conversions
- enumerators
- members through aliases and bases
- an inline namespace

The tests read the tagfile and leave the header out of the corpus (the symbols MrDocs extracts), as a split project does.

- `forms.cpp` refers to every form that resolves, and fails the run on any that does not.
- `forms-unresolved.cpp` refers to names no lookup finds, which stay plain text.
- `forms-shared.cpp` declares overloads of `lib::f` in the corpus, one the tagfile documents and one it does not.
- `forms-mrdocs.cpp` repeats `forms.cpp` against the tagfile that `../../output-tagfile/output-tagfile-forms.cpp` writes, and `forms-mrdocs-templates.cpp` reads it for constrained templates. Update that test first. Three references that spell out the inline namespace stay plain text.

To regenerate it, run `doxygen forms.Doxyfile` here with Doxygen 1.18.0, then update the golden outputs.
