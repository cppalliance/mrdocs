//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "InlineNamespaces.hpp"
#include <algorithm>
#include <map>

namespace mrdocs::detail::tagfile {

// The tagfile gives no inline marker, so the inference reads two facts
// from the shape Doxygen writes. Take
//
//     namespace lib { inline namespace v2 { class widget; } }
//
// Doxygen writes a namespace compound `lib` that lists `lib::widget` and
// `lib::v2`, a namespace compound `lib::v2` that lists `lib::v2::widget`,
// and a class compound `lib::v2::widget`. No compound is named
// `lib::widget`.
//
// 1. `lib` lists every class and namespace `lib::v2` holds, under the
//    name `lib::` plus the same last part.
// 2. Some of those listed names, here `lib::widget`, have no compound of
//    their own, so they are not separate symbols declared in `lib`: they
//    are the ones `lib::v2` holds.
//
// A class declared twice, once in `lib` and once in `lib::v2`, fails the
// second fact: Doxygen writes a compound for each, `lib::widget` and
// `lib::v2::widget`. A listed name that is a namespace may have a
// compound, since other headers can open `lib::detail` directly, so such
// a name is tolerated but is never the evidence on its own.
std::set<std::string, std::less<>>
inferInlineNamespaces(
    std::vector<TagfileCompound> const& namespaces,
    std::unordered_map<std::string, SymbolKind> const& others)
{
    std::map<std::string, TagfileCompound const*, std::less<>> byName;
    for (TagfileCompound const& compound: namespaces)
    {
        byName.emplace(compound.name, &compound);
    }
    // Whether a compound of any kind has the name
    struct Names
    {
        std::map<std::string, TagfileCompound const*, std::less<>> const& namespaces;
        std::unordered_map<std::string, SymbolKind> const& others;

        bool
        contains(std::string const& name) const
        {
            return namespaces.contains(name) || others.contains(name);
        }
    } const names{byName, others};
    std::set<std::string, std::less<>> result;
    for (TagfileCompound const& parent: namespaces)
    {
        // `parent` is `P`, such as `lib`, and `listed` is every class and
        // namespace it lists, such as `lib::widget` and `lib::v2`
        std::string const prefix = parent.name + "::";
        std::set<std::string, std::less<>> listed(
            parent.classes.begin(), parent.classes.end());
        listed.insert(parent.namespaces.begin(), parent.namespaces.end());

        // What each namespace nested in `P` shows, such as `lib::v2`
        struct Child
        {
            std::string name;

            // The names `P` lists, with no compound of their own, that
            // this namespace holds under its own name: `lib::widget` for
            // `lib::v2`, which holds `lib::v2::widget`.
            std::set<std::string, std::less<>> supplied;

            // Whether `P` lists every class and namespace this namespace
            // holds, as it does for an inline one (fact 1).
            bool listedAll = false;

            // Whether it also passes fact 2: every name it holds is listed
            // in `P` with no compound of its own, or as a namespace, and
            // at least one has no compound at all.
            bool candidate = false;
        };
        std::vector<Child> children;
        for (std::string const& childName: parent.namespaces)
        {
            auto const it = byName.find(childName);
            if (!childName.starts_with(prefix) || it == byName.end())
            {
                continue;
            }
            std::string const childPrefix = childName + "::";
            Child child{childName, {}, true, true};
            bool holdsAny = false;

            // Whether some name it holds is listed in `P` and has no
            // compound, the sign of an inline namespace (fact 2)
            bool evidence = false;

            // `name` is what the child holds, such as `lib::v2::widget`,
            // and `hoisted` the name `P` would list for it if the child
            // were inline, such as `lib::widget`
            auto const check = [&](std::string const& name)
            {
                if (!name.starts_with(childPrefix))
                {
                    return;
                }
                holdsAny = true;
                std::string const hoisted =
                    prefix + name.substr(childPrefix.size());
                bool const isListed = listed.contains(hoisted);
                bool const hasCompound = names.contains(hoisted);
                if (isListed && !hasCompound)
                {
                    child.supplied.insert(hoisted);
                }
                child.listedAll = child.listedAll && isListed;
                // A compound of another kind under the hoisted name is a
                // symbol declared in `P` itself, which an inline namespace
                // could not hold beside its own
                child.candidate = child.candidate && isListed &&
                    (!hasCompound || byName.contains(hoisted));
                evidence = evidence || (isListed && !hasCompound);
            };
            std::ranges::for_each(it->second->classes, check);
            std::ranges::for_each(it->second->namespaces, check);
            child.listedAll = child.listedAll && holdsAny;
            child.candidate = child.candidate && holdsAny && evidence;
            children.push_back(std::move(child));
        }

        // A candidate is inline when it alone supplies some listed name.
        // Two siblings that hold the same names, such as `lib::v1` and
        // `lib::v2` both holding a `widget`, leave the listed
        // `lib::widget` unexplained, and neither is taken: a missing link
        // is better than a link to the wrong page. A sibling that `P`
        // lists everything of still competes when a clash keeps it from
        // being a candidate.
        for (Child const& child: children)
        {
            bool const supplies = child.candidate &&
                std::ranges::any_of(child.supplied,
                    [&](std::string const& name)
                    {
                        return std::ranges::none_of(children,
                            [&](Child const& other)
                            {
                                return &other != &child &&
                                    other.listedAll &&
                                    other.supplied.contains(name);
                            });
                    });
            if (supplies)
            {
                result.insert(child.name);
            }
        }
    }
    return result;
}

} // mrdocs::detail::tagfile
