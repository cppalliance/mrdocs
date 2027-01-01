# include/mrdocs/Support/

Small, library-like utilities, organized into themed subdirectories (each like
a tiny Boost library) rather than one flat grab-bag. The grab-bag is what
incentivized over-long single-purpose headers; a theme can spread a concern
across as many files as it needs.

## Themes
- `Container/` — `Algorithm`, `RangeFor`.
- `TypeTraits/` — `TypeTraits`, `Concepts`, `Visitor`, `AnyCallable`.
- `String/` — `String`, `StringList`, `SplitLines`, `Parse`.
- `Error/` — `Error`, `Expected`, `Assert`.
- `Describe/`: descriptions of types, in the style of Boost.Describe.
  `Describe` has the macros and includes `Queries`, `TypeTraits`, `Concepts`,
  `ForEach` and `Enum`. `Compare` and `Merge` work on described types.
- `Concurrency/` — `ThreadPool`, `ExecutorGroup`, `UnlockGuard`.
- `Filesystem/` — `Path`, `Glob`.
- (root) `Report`, `ScopeExit`, `source_location` — cross-cutting bits that
  don't belong to one theme.

## Not here
Engines (JavaScript, Lua, Handlebars) are NOT Support utilities; they live in
`mrdocs/Engines/`. Support holds only tiny-library-like helpers.
