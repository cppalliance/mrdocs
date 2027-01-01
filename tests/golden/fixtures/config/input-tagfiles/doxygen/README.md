# Doxygen sources of the input tagfiles

The tagfiles `geomlib.tag.xml`, `clib.tag.xml` and `inlinelib.tag.xml` in the parent directory are real Doxygen output, written by Doxygen 1.18.0 from the headers and Doxyfiles in this directory. The input-tagfiles test in the same fixture directory reads the first two, the locations tests (`locations.cpp` and `locations-single.cpp`) read `geomlib.tag.xml` and the inline-namespace test reads `inlinelib.tag.xml`. Its classes live in the inline namespace `inlinelib::v2`.

The tagfile reader therefore sees what Doxygen writes, not only tagfiles written by hand or by MrDocs.

Regenerate them from this directory, with Doxygen 1.18.0 on the path:

```
doxygen geomlib.Doxyfile
doxygen clib.Doxyfile
doxygen inlinelib.Doxyfile
```

Each Doxyfile sets `GENERATE_TAGFILE` to a path in the parent directory, so the command overwrites the committed tagfile and writes nothing else. The tagfiles hold no absolute paths. `clib.Doxyfile` also sets `OPTIMIZE_OUTPUT_FOR_C = YES`, as a C project would.

After regenerating, update the golden outputs of these fixtures with the golden test runner's update action and review the diff.
