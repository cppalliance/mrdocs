# tests/integration/doxygen/

Doxygen reads the tagfile that MrDocs writes. `CMakeLists.txt` registers the test only when `find_package(Doxygen 1.15)` finds Doxygen.

`mrdocs-doxygen-reads-mrdocs-tagfile`: MrDocs documents `library/lib.hpp` and writes its tagfile, and Doxygen documents `consumer/consumer.hpp` with it. It fails when Doxygen warns, or when a reference does not link to the MrDocs page that documents it.

The consumer refers to classes, members, overloads, specializations, enumerations, aliases, names that using-declarations introduce and names in an inline namespace. `CheckMrdocsToDoxygen.cmake` lists the page it expects for each reference, and a failure names the reference.
