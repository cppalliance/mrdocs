# The tagfile MrDocs writes for an inline namespace, read back

`refs.cpp` refers to the library of `config/output-tagfile/output-tagfile-inline.cpp`: `lib::v1`, `lib::v2`, and the inline `lib::v3` with a nested inline namespace.

The library is not in the corpus, so the tagfile is the only source of names, and it does not record which setting of `inline-namespace-members` wrote it. Each setting has a test: `refs.yml` for `move`, `refs-keep.yml` for `keep`, `refs-copy.yml` for `copy`. Update the `output-tagfile` fixtures first.

Which names each tagfile answers, and the page each links to:

| Name | `move` | `keep` | `copy` |
|---|---|---|---|
| `lib::v1`, `lib::v1::widget`, `lib::v2`, `lib::v2::widget` | yes | yes | yes |
| `lib::widget`, `lib::x` | `lib/widget.html`, `lib/x.html` | `lib/v3/widget.html`, `lib/v3/nested/x.html` | same as `keep` |
| `lib::v3`, `lib::v3::widget`, `lib::v3::nested`, `lib::v3::nested::x` | no | `lib/v3.html`, `lib/v3/widget.html`, `lib/v3/nested.html`, `lib/v3/nested/x.html` | same as `keep` |
| `lib::nested`, `lib::v3::x` | no | `lib/v3/nested.html`, `lib/v3/nested/x.html` | same as `keep` |

`keep` and `copy` answer the same names. Under `move` the names its tagfile does not write stay plain text and warn.
