# include/mrdocs/Metadata/

The extracted-symbol model, the core domain of MrDocs. These types describe the
C++ entities pulled out of the AST and are what generators render.

## Submodules
- `Symbol/` the symbol kinds (records, functions, variables, ...).
- `Name/` qualified-name representation.
- `Type/` the type model.
- `TParam/`, `TArg/` template parameters and arguments.
- `Specifiers/` access, storage, and other declaration specifiers.
- `DocComment/` the parsed documentation-comment model.

## Polymorphic families
`Symbol`, `Type`, `Name`, `TArg`, `TParam`, `Attribute`, `doc::Block` and `doc::Inline` share one pattern: a base with a `Kind` tag, a list of `final` derived classes, and `visit` to reach them. The concept `tagged_hierarchy` in `<mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>` explains it, and a `static_assert` checks each family.
