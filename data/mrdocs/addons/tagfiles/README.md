# Bundled tagfiles

`cppreference-doxygen-web.tag.xml` is a Doxygen tagfile for the C++ pages of cppreference. It has no `c/` pages. MrDocs reads it as an input tagfile, with the base URL `https://en.cppreference.com/`. File names in it have no extension and are relative to that URL.

For example, this input:

```
/** Stores items in a @ref std::vector. */
```

links to `https://en.cppreference.com/cpp/container/vector`.

## Source

- Project: `PeterFeicht/cppreference-doc` on GitHub, commit `4f773b7`, the head of `master` on 2025-12-08. Its Makefile says `VERSION=20251201`, but upstream has no tag or release by that name. The newest tag is `v20250209`.
- Changes: none (byte-identical to the `v20250209` release file).

## License

The file is third-party data under CC BY-SA 3.0 or the GNU FDL 1.3, not under the MrDocs license. `LICENSE.txt` in this directory has the notice and both license links.

## Update

With Python 3 and `lxml`, no site download needed:

```
git clone https://github.com/PeterFeicht/cppreference-doc
cd cppreference-doc
python3 index2doxygen-tag.py web index-functions-cpp.xml index-chapters-cpp.xml cppreference-doxygen-web.tag.xml
```

`make source && make doc_doxygen` also works, but `make source` mirrors the whole site with `wget`, and this file does not read it.

Copy the file here and update the Source list.
