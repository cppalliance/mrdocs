# tests/integration/doxygen/

MrDocs and Doxygen read the tagfiles each other writes. `CMakeLists.txt` registers the tests only when `find_package(Doxygen 1.15)` finds Doxygen.

* `mrdocs-doxygen-reads-mrdocs-tagfile`: MrDocs documents `library/lib.hpp` and writes its tagfile, and Doxygen documents `consumer/consumer.hpp` with it. It fails when Doxygen warns, or when a reference does not link to the MrDocs page that documents it.
* `mrdocs-reads-doxygen-tagfile`: Doxygen documents the library and writes its tagfile, and MrDocs documents the consumer with `input-tagfiles`. It fails when MrDocs cannot resolve a reference, or when one does not link to the Doxygen page that documents it.

The consumer refers to the same names in both: classes, members, overloads, specializations, enumerations, aliases, names that using-declarations introduce and names in an inline namespace. Each direction lists the page it expects for each reference, and a failure names the reference.

The pages and anchors (the `#` part of a link, which points at one member inside a page) are Doxygen's. The tests pass with Doxygen 1.15.0 and 1.18.0 and fail with 1.9.8, which lists the names a using-declaration brings in only under the original scope.
