//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_CONFIG_PATHMAP_HPP
#define MRDOCS_API_CONFIG_PATHMAP_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <string>
#include <vector>

namespace mrdocs {

/** One entry of a map from file paths to strings.

    With the argument `--input-tagfiles=./a.tag=https://a.example/`, the
    `path` is `./a.tag`, the `value` is `https://a.example/`, and
    `fromCommandLine` is true. `fromCommandLine` is not a described
    member because it matters only while the configuration is parsed.
*/
struct MRDOCS_VISIBLE PathMapEntry
{
    /** The path of the file this entry maps, made absolute and POSIX
        style when the configuration is normalized.

        A relative path resolves against the directory of the
        configuration file, so `b.tag` written in `/proj/mrdocs.yml`
        becomes `/proj/b.tag`, and the backslashes of a path such as
        `C:\tags\b.tag` become forward slashes. That is what
        `normalizeStringPath` does before `normalizePathMap` compares the
        paths.

        Read as the tagfile to load by `loadTagfiles`, compared
        with the other entries by `normalizePathMap` to find the entries
        that name the same file, and matched against an argument by the
        option parser when it looks for the entry an override replaces.

        Resolving every path to one absolute form is what makes a later
        entry that names an earlier file recognizable, in whatever way it
        was spelled, and it lets the tagfile be found from a directory
        other than the one the configuration was written in. An entry built
        before normalization still holds the path as written, so the
        command line `--input-tagfiles=a.tag=https://a.example/docs/` gives
        the path `a.tag`.
    */
    std::string path;

    /** The string this entry's path maps to, kept exactly as written.

        For `input-tagfiles` it is the base URL of the documentation set
        that the tagfile describes: the argument
        `--input-tagfiles=a.tag=https://a.example/docs/` gives the value
        `https://a.example/docs/`. The command-line form splits the
        argument at its first `=`, so a URL keeps any `=` of its own, as in
        `https://b.example/?v=1`. Normalization resolves the path of an
        entry and leaves its value alone.

        Read as the base URL by `loadTagfiles`, which resolves each
        symbol's relative reference against it. Without it a reference to a
        symbol of another documentation set would have nowhere to point, so
        MrDocs would render the name without a link.
    */
    std::string value;

    /** Whether the command line gave this entry, false for an entry that
        comes from the configuration file.

        The option parser sets it when it appends an entry for an
        `--option=<path>=<value>` argument. An argument that spells the
        path exactly as an entry already in the map adds no entry: it
        replaces that entry's value during parsing and leaves the flag as
        it was.

        Read by `normalizePathMap`. After the paths resolve, an entry with
        this flag that names the file of an entry already kept replaces
        that entry's value and is dropped, rather than being reported as a
        path listed twice with its second value ignored. Both `a.tag`
        written in the configuration file and `./a.tag` given on the
        command line resolve to the same file, so
        `--input-tagfiles=./a.tag=https://new.example/` gives the listed
        `a.tag` entry the value `https://new.example/`. Without the flag,
        the two spellings of one path would be indistinguishable from two
        entries that really do name the same file.
    */
    bool fromCommandLine = false;
};

MRDOCS_DESCRIBE_STRUCT(PathMapEntry, (), (path, value))

/** A map from file paths to strings that keeps the order it was written in.

    The order matters because a consumer may give an earlier entry
    priority over later ones. No two entries name the same file after
    normalization: the first one wins, unless the second comes from the
    command line and replaces its value.

    @code{.yml}
    input-tagfiles:
      b.tag: https://b.example/
      a.tag: https://a.example/
    @endcode

    Here a name that both tagfiles list resolves to the `b.tag` one.
*/
using PathMap = std::vector<PathMapEntry>;

} // mrdocs

#endif // MRDOCS_API_CONFIG_PATHMAP_HPP
