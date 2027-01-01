//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "SpecializationMatcher.hpp"
#include "../NameNode.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Metadata/Symbol.hpp>
#include <mrdocs/detail/Corpus/TagfileEntry.hpp>
#include <algorithm>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mrdocs::detail {

namespace {

/*  Return the entry of one specialization for the set of its class template.

    @param member The specialization.
    @param t The template signature of the specialization.
    @param set The set, which already has the primary template.
    @param hooks The functions that look up the names in the arguments.
*/
template <class Node>
SpecializationEntry<Node>
specializationEntry(
    Node const member,
    TemplateSignature const& t,
    SpecializationSet<Node> const& set,
    SpecializationHooks<Node> const& hooks)
{
    bool const hasPrimary = set.primary != Node{};
    SpecializationEntry<Node> entry;
    entry.node = member;
    entry.params = t.params;
    std::vector<Polymorphic<TArg>> args(t.args.begin(), t.args.end());
    entry.pattern = hooks.followAliases(
        hasPrimary ? withDefaults(set.primaryParams, std::move(args))
                   : std::move(args),
        t.params);
    std::span<Polymorphic<TParam> const> const primaryParams =
        set.primaryParams;
    entry.constrained = t.constrained || namesOnlyItsParameters(
        t.params, entry.pattern, hasPrimary ? &primaryParams : nullptr);
    if (!t.params.empty())
    {
        entry.loose = NonDeducedArgs(t.params, hooks.isRecord)(
            entry.pattern);
        entry.anyLoose = std::ranges::any_of(
            entry.loose, [](bool b) { return b; });
    }
    return entry;
}

} // (anon)

template <class Node>
SpecializationSet<Node>
buildSpecializationSet(
    NodeReader<Node> const& lookup,
    std::span<Node const> const siblings,
    SpecializationHooks<Node> const& hooks)
{
    SpecializationSet<Node> set;

    // The primary template is the one named without an argument list
    for (Node const member: siblings)
    {
        TemplateSignature const t = lookup.templ(member);
        if (t.args.empty() && !t.primary && !t.implicit)
        {
            set.primary = member;
            set.primaryParams = t.params;
            set.primaryListsDefaults = symbolOf(member) != nullptr;
            break;
        }
    }
    bool const hasPrimary = set.primary != Node{};
    // The arguments and the number of parameters of each partial
    // specialization in the set. The corpus and a tagfile can both have it, and
    // the first one is kept
    std::set<std::pair<std::string, std::size_t>> partialsInSet;
    for (Node const member: siblings)
    {
        if (hasPrimary && member == set.primary)
        {
            continue;
        }
        TemplateSignature const t = lookup.templ(member);
        if (t.implicit)
        {
            continue;
        }
        // The primary template listed again, by a tagfile after the corpus,
        // is no specialization
        if (hasPrimary && t.args.empty() && !t.primary)
        {
            continue;
        }
        SpecializationEntry<Node> entry =
            specializationEntry(member, t, set, hooks);
        if (t.params.empty())
        {
            std::string pattern = argumentsKey(entry.pattern);
            set.explicitSpecializations[std::move(pattern)].push_back(
                std::move(entry));
        }
        else if (!partialsInSet.emplace(
            argumentsKey(entry.pattern), t.params.size()).second)
        {
            continue;
        }
        else if (entry.constrained)
        {
            set.constrained.push_back(std::move(entry));
        }
        else
        {
            set.partials.push_back(std::move(entry));
        }
    }
    return set;
}

template <class Node>
Node
pickFromSet(
    NodeReader<Node> const& lookup,
    Node const scope,
    SpecializationSet<Node> const& set,
    std::vector<Polymorphic<TArg>> const& arguments,
    Node const found,
    bool const fallBackToPrimary)
{
    using Entry = SpecializationEntry<Node>;
    SpecializationMatcher<Node> matcher(lookup, scope);
    // An explicit specialization is the one with the arguments
    {
        std::span<Polymorphic<TParam> const> const none;
        auto const sameText =
            set.explicitSpecializations.find(argumentsKey(arguments));
        if (sameText != set.explicitSpecializations.end())
        {
            for (Entry const& entry: sameText->second)
            {
                if (matcher.matches(none, entry.pattern, arguments))
                {
                    return entry.node;
                }
            }
        }
    }

    // The specializations that something besides the arguments selects, or
    // with arguments that hide a template parameter, may or may not apply, and
    // MrDocs cannot tell
    auto const mayApply = [&](Entry const& entry)
    {
        return matcher.matches(entry.params, entry.pattern, arguments) ||
            (entry.anyLoose && matcher.matches(
                entry.params, entry.pattern, arguments, &entry.loose));
    };
    std::vector<Entry const*> uncertain;
    for (Entry const& entry: set.constrained)
    {
        if (mayApply(entry))
        {
            uncertain.push_back(&entry);
        }
    }

    std::vector<Entry const*> matching;
    for (Entry const& entry: set.partials)
    {
        if (matcher.matches(entry.params, entry.pattern, arguments))
        {
            matching.push_back(&entry);
        }
        else if (entry.anyLoose && mayApply(entry))
        {
            uncertain.push_back(&entry);
        }
    }

    // Return whether the first specialization is more specialized than the
    // second: the second one matches the arguments of the first one, and the
    // first one does not match those of the second
    auto const moreSpecialized = [&](Entry const& a, Entry const& b)
    {
        return matcher.matches(b.params, b.pattern, a.pattern,
                   b.anyLoose ? &b.loose : nullptr) &&
            !matcher.matches(a.params, a.pattern, b.pattern,
                   a.anyLoose ? &a.loose : nullptr);
    };

    // The most specialized partial specialization is the one that every
    // other one matches
    Node best{};
    Entry const* bestEntry = nullptr;
    for (auto const* a: matching)
    {
        bool most = true;
        for (auto const* b: matching)
        {
            most = a == b || moreSpecialized(*a, *b);
            if (!most)
            {
                break;
            }
        }
        if (most)
        {
            best = a->node;
            bestEntry = a;
            break;
        }
    }

    // One that may apply stands in the way unless the best specialization
    // is more specialized than it, which C++ prefers whatever the
    // constraint says
    for (auto const* entry: uncertain)
    {
        if (!bestEntry || !moreSpecialized(*bestEntry, *entry))
        {
            return fallBackToPrimary ? set.primary : Node{};
        }
    }
    if (best != Node{})
    {
        return best;
    }

    // The documentation may have dropped the default arguments, as a
    // tagfile of Doxygen does. A specialization with fewer arguments than
    // the parameters, or written arguments that are fewer, then match on
    // what they share. A default can be any type, so this is a guess, and
    // it is only made when one specialization is the guess. A primary
    // template with parameters that keep their defaults, as in the corpus,
    // takes no guess: fewer arguments than it needs name nothing.
    if (set.primary != Node{} && !set.primaryListsDefaults)
    {
        std::span<Polymorphic<TParam> const> const params = set.primaryParams;
        bool const listsDefaults = std::ranges::any_of(
            params, [](Polymorphic<TParam> const& p)
            {
                return p->Default.has_value();
            });
        auto const prefixCandidate = [&](Entry const& entry)
        {
            std::size_t const first =
                std::min(entry.pattern.size(), arguments.size());
            std::size_t const last =
                std::max(entry.pattern.size(), arguments.size());
            // With no argument in common, nothing tells the specializations
            // apart
            if (listsDefaults || first == 0 || first == last ||
                last > params.size() ||
                std::ranges::any_of(entry.pattern, [](auto const& a)
                {
                    return a->IsPackExpansion ||
                        (a->isType() && a->asType().Type->IsPackExpansion);
                }))
            {
                return false;
            }
            for (std::size_t i = first; i < last; ++i)
            {
                if (params[i]->IsParameterPack)
                {
                    return false;
                }
            }
            return matcher.matches(
                entry.params, entry.pattern, arguments, nullptr, true);
        };
        std::vector<Entry const*> guesses;
        for (auto const& [key, entries]: set.explicitSpecializations)
        {
            for (Entry const& entry: entries)
            {
                if (prefixCandidate(entry))
                {
                    guesses.push_back(&entry);
                }
            }
        }
        for (auto const* list: {&set.partials, &set.constrained})
        {
            for (Entry const& entry: *list)
            {
                if (prefixCandidate(entry))
                {
                    guesses.push_back(&entry);
                }
            }
        }
        if (guesses.size() == 1 && !guesses.front()->constrained &&
            !guesses.front()->anyLoose)
        {
            return guesses.front()->node;
        }
        if (!guesses.empty())
        {
            return fallBackToPrimary ? set.primary : Node{};
        }
    }

    // The primary template, which a tagfile may not list when it lists a
    // specialization: the specialization is not the one the arguments name
    if (set.primary != Node{})
    {
        return set.primary;
    }
    return lookup.templ(found).primary ? Node{} : found;
}

template <class Node>
std::optional<Node>
pickSpecializationAmong(
    NodeReader<Node> const& lookup,
    Node const scope,
    std::span<Node const> const candidates,
    ParsedRefComponent const& component,
    SpecializationHooks<Node> const& hooks,
    bool const fallBackToPrimary)
{
    Node found{};
    std::vector<Node> siblings;
    for (Node const member: candidates)
    {
        TemplateSignature const t = lookup.templ(member);
        // An implicit instantiation is no specialization to pick
        if (!t.present || t.implicit || lookup.function(member).isFunction ||
            lookup.name(member) != component.Name)
        {
            continue;
        }
        if (found == Node{})
        {
            found = member;
        }
        if (lookup.kind(member) == lookup.kind(found))
        {
            siblings.push_back(member);
        }
    }
    if (found == Node{})
    {
        // A function template has no partial specializations, and the
        // arguments that no explicit specialization lists name the template
        // itself, when it is the only one with that name
        Node primary{};
        std::size_t count = 0;
        for (Node const member: candidates)
        {
            TemplateSignature const t = lookup.templ(member);
            if (t.present && lookup.function(member).isFunction &&
                t.args.empty() && !t.primary &&
                lookup.name(member) == component.Name)
            {
                primary = member;
                ++count;
            }
        }
        if (count == 1)
        {
            return primary;
        }
        return std::nullopt;
    }
    // The names of the arguments of a specialization are written in the
    // scope that declares it
    Node const declaredIn = lookup.parent(found);
    SpecializationSet<Node> const set = buildSpecializationSet(
        lookup, std::span<Node const>(siblings), hooks);
    std::vector<Polymorphic<TArg>> written =
        component.TemplateArguments;
    written = hooks.followAliases(
        set.primary != Node{}
            ? withDefaults(set.primaryParams, std::move(written))
            : std::move(written),
        {});
    return pickFromSet(
        lookup, declaredIn == Node{} ? scope : declaredIn, set, written, found,
        fallBackToPrimary);
}

// The node types of the three sources: the corpus, the tagfiles, and the two
// together
#define MRDOCS_SPECIALIZATION_MATCHER_INSTANTIATE(Node)                       \
    template SpecializationSet<Node> buildSpecializationSet<Node>(            \
        NodeReader<Node> const&, std::span<Node const>,                       \
        SpecializationHooks<Node> const&);                                    \
    template Node pickFromSet<Node>(                                          \
        NodeReader<Node> const&, Node, SpecializationSet<Node> const&,        \
        std::vector<Polymorphic<TArg>> const&, Node, bool);                   \
    template std::optional<Node> pickSpecializationAmong<Node>(               \
        NodeReader<Node> const&, Node, std::span<Node const>,                 \
        ParsedRefComponent const&, SpecializationHooks<Node> const&, bool);

MRDOCS_SPECIALIZATION_MATCHER_INSTANTIATE(Symbol const*)
MRDOCS_SPECIALIZATION_MATCHER_INSTANTIATE(Optional<tagfile::EntryIndex>)
MRDOCS_SPECIALIZATION_MATCHER_INSTANTIATE(NameNode)

#undef MRDOCS_SPECIALIZATION_MATCHER_INSTANTIATE

} // mrdocs::detail
