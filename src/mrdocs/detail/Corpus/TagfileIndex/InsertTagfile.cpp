//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include "TagfileParser.hpp"
#include "DeclarationText.hpp"
#include "InlineNamespaces.hpp"
#include "Names.hpp"
#include "TagfileUrl.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <cctype>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <functional>
#include <set>
#include <unordered_map>
#include <utility>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return true when a name is a plain identifier, or a destructor.

    `push_back` and `~vector` are, `operator==` and `vector<int>` are not.
    Only a name that is not plain is parsed when a member is added.
*/
bool
isPlainName(std::string_view name)
{
    if (name.starts_with('~'))
    {
        name.remove_prefix(1);
    }
    return !name.empty() &&
        !std::isdigit(static_cast<unsigned char>(name.front())) &&
        std::ranges::all_of(name, [](char const c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
        });
}

/*  Return the parameters and qualifiers a tagfile writes for a function, or nothing.

    The list is as written, `= 0` included. The placeholder cppreference
    writes for every function, `(T... args)`, gives nothing, as does a text
    that is no list.
*/
std::string_view
parameterList(std::string_view arglist)
{
    arglist = trim(arglist);
    bool const isList = arglist.starts_with('(') &&
        arglist.find(')') != std::string_view::npos;
    return isList && arglist != "(T... args)" ? arglist : std::string_view();
}

/*  A written name split into its name and its arguments.

    `box<int>` splits into `box` and `int`, and `box<>` into `box` with no
    text and `hasArguments` set. Without the split, a lookup of `box` would
    not find the entry.
*/
struct SplitName
{
    // The name without the argument list: `box` for `lib::box<int>` and
    // for a compound with the `<name>` `lib::box&lt; int &gt;`
    std::string_view name;
    // The text between the brackets, without them: `int` for
    // `lib::box<int>`, and ` int ` for the `<name>` above, which writes
    // the spaces of the XML
    std::string_view args;
    // Whether the written name had an argument list at all: true for
    // `lib::box<int>` and for `lib::box<>`, where `args` is empty, and
    // false for `lib::box`
    bool hasArguments = false;
};

/*  Split the last component of a written name into its parts.

    A component with no `<`, or one that does not end in `>`, has empty
    `args` and `hasArguments` false. The parts are views into `last`.
*/
SplitName
splitArguments(std::string_view last)
{
    last = trim(last);
    std::size_t const open = last.find('<');
    if (open == std::string_view::npos || !last.ends_with('>'))
    {
        return {last, {}, false};
    }
    return {
        trim(last.substr(0, open)),
        last.substr(open + 1, last.size() - open - 2),
        true};
}

/*  Return the anchor file of a member, or the `<filename>` of its compound when the member writes none.

    A tagfile may write the file once, on the compound, and a member with no
    usable file is left out.
*/
std::string const&
anchorFileOf(TagfileCompound const& compound, TagfileMember const& member)
{
    return member.anchorFile.empty() ? compound.fileName : member.anchorFile;
}

} // (anon)

// `TagfileIndex::EnumAnchor`, which `TagfileIndex.hpp` declares and
// documents: `enumerationOf` compares the anchor of an enumerator with it
struct TagfileIndex::EnumAnchor
{
    /*  The entry of the enumeration.

        It is what `enumerationOf` returns for the enumerators that
        belong to it: the entry of `lib::mode` for `slow`.
    */
    EntryIndex entry;
    /*  The anchor file of the enumeration.

        It is "lib.html" for `lib::mode`: only an enumerator of
        that file can belong to it.
    */
    std::string file;
    /*  The anchor of the enumeration on that file.

        It is "e2" for `lib::mode`, which owns an enumerator of the
        same file with an anchor that starts with it, as "e2a1" for
        `slow`.
    */
    std::string anchor;
};

bool
TagfileIndex::
listed(
    EntryIndex const scope,
    SymbolKind const kind,
    StringIndex const name,
    std::string_view const text) const
{
    for (EntryIndex const member: membersNamed(scope, name))
    {
        if (entries_[member].kind != kind)
        {
            continue;
        }
        if (kind != SymbolKind::Function ||
            declaratorText(member) == text)
        {
            return true;
        }
    }
    return false;
}

EntryIndex
TagfileIndex::
insertEntry(
    EntryIndex const parent,
    SymbolKind const kind,
    std::string_view const name,
    EntryFlags const flags)
{
    EntryIndex const id{static_cast<std::uint32_t>(entries_.size())};
    TagfileEntry& e = entries_.emplace_back();
    e.parent = parent;
    e.kind = kind;
    e.flags = flags;
    e.name = strings_.insert(name);
    return id;
}

void
TagfileIndex::
setRelativeReference(
    EntryIndex const id,
    std::string_view const anchorFile,
    std::string_view const anchor,
    std::uint8_t const baseUrlIndex)
{
    if (entries_[id].anchorFile != StringIndex{} ||
        !isUsableAnchorFile(anchorFile))
    {
        return;
    }
    StringIndex const fileId = strings_.insert(trim(anchorFile));
    StringIndex const anchorId = strings_.insert(trim(anchor));
    TagfileEntry& e = entries_[id];
    e.anchorFile = fileId;
    e.anchor = anchorId;
    e.baseUrlIndex = baseUrlIndex;
}

Optional<EntryIndex>
TagfileIndex::
findScope(std::string_view const key) const
{
    if (key.empty())
    {
        return EntryIndex{};
    }
    auto const [scopeKey, last] = splitScope(key);
    Optional<EntryIndex> const parent = findScope(scopeKey);
    if (!parent)
    {
        return std::nullopt;
    }
    // A namespace takes the whole component as its name
    if (Optional<StringIndex> const name = findString(last))
    {
        for (EntryIndex const member: membersNamed(*parent, *name))
        {
            if (entries_[member].kind == SymbolKind::Namespace)
            {
                return member;
            }
        }
    }
    // A record or a concept takes the component without its arguments
    SplitName const split = splitArguments(last);
    Optional<StringIndex> const name = findString(split.name);
    if (!name)
    {
        return std::nullopt;
    }
    // No specialization has arguments that the index does not know. This
    // avoids comparing each new one with all the others
    if (split.hasArguments && !findString(split.args))
    {
        return std::nullopt;
    }
    for (EntryIndex const member: membersNamed(*parent, *name))
    {
        TagfileEntry const& e = entries_[member];
        if ((e.kind != SymbolKind::Record &&
             e.kind != SymbolKind::Concept) ||
            e.has(EntryFlags::specialization) != split.hasArguments)
        {
            continue;
        }
        auto const input = specializationArgumentTexts_.find(member);
        std::string_view const args =
            input == specializationArgumentTexts_.end()
                ? std::string_view() : str(input->second);
        if (!split.hasArguments || args == split.args)
        {
            return member;
        }
    }
    return std::nullopt;
}

EntryIndex
TagfileIndex::
createNamespace(
    std::string_view const key,
    std::unordered_map<std::string, SymbolKind> const& compoundKinds)
{
    auto const [scopeKey, last] = splitScope(key);
    EntryIndex const parent = ensureScope(scopeKey, compoundKinds);
    EntryIndex const id = insertEntry(
        parent, SymbolKind::Namespace, last, EntryFlags::inferredNamespace);
    insert(id);
    return id;
}

EntryIndex
TagfileIndex::
createRecord(
    std::string_view const key,
    SymbolKind const kind,
    std::unordered_map<std::string, SymbolKind> const& compoundKinds)
{
    auto const [scopeKey, last] = splitScope(key);
    EntryIndex const parent = ensureScope(scopeKey, compoundKinds);
    SplitName const split = splitArguments(last);
    EntryIndex const id = insertEntry(parent, kind, split.name,
        split.hasArguments ? EntryFlags::specialization : EntryFlags{});
    if (split.hasArguments)
    {
        specializationArgumentTexts_.insert_or_assign(
            id, strings_.insert(split.args));
    }
    insert(id);
    return id;
}

EntryIndex
TagfileIndex::
ensureScope(
    std::string_view const key,
    std::unordered_map<std::string, SymbolKind> const& compoundKinds)
{
    if (Optional<EntryIndex> const found = findScope(key))
    {
        return *found;
    }
    auto const kind = compoundKinds.find(std::string(key));
    return kind != compoundKinds.end()
        ? createRecord(key, kind->second, compoundKinds)
        : createNamespace(key, compoundKinds);
}

void
TagfileIndex::
nameScope(
    EntryIndex const scope,
    std::string_view const key,
    std::unordered_map<std::string, SymbolKind> const& compoundKinds)
{
    TagfileEntry& e = entries_[scope];
    if (!e.has(EntryFlags::inferredNamespace))
    {
        return;
    }
    e.flags = static_cast<EntryFlags>(
        std::to_underlying(e.flags) &
        ~std::to_underlying(EntryFlags::inferredNamespace));
    auto const kind = compoundKinds.find(std::string(key));
    if (kind == compoundKinds.end() || !e.parent)
    {
        return;
    }
    std::vector<EntryIndex>& list = members_[*e.parent];
    list.erase(std::ranges::find(list, scope));
    auto const [scopeKey, last] = splitScope(key);
    SplitName const split = splitArguments(last);
    e.kind = kind->second;
    e.name = strings_.insert(split.name);
    if (split.hasArguments)
    {
        e.flags |= EntryFlags::specialization;
        specializationArgumentTexts_.insert_or_assign(
            scope, strings_.insert(split.args));
    }
    insert(scope);
}

void
TagfileIndex::
fillRecord(
    EntryIndex const id,
    TagfileCompound const& compound)
{
    TagfileEntry const& e = entries_[id];
    if (e.kind != SymbolKind::Record &&
        e.kind != SymbolKind::Concept)
    {
        return;
    }
    if (e.has(EntryFlags::compoundRead))
    {
        return;
    }
    entries_[id].flags |= EntryFlags::compoundRead;
    if (!compound.bases.empty())
    {
        std::vector<StringIndex>& texts = baseTexts_[id];
        texts.reserve(compound.bases.size());
        for (std::string const& text: compound.bases)
        {
            texts.push_back(strings_.insert(trim(text)));
        }
    }
    if (!compound.templateParameters.empty())
    {
        std::vector<StringIndex>& texts = templateParameterTexts_[id];
        texts.reserve(compound.templateParameters.size());
        for (std::string const& text: compound.templateParameters)
        {
            texts.push_back(strings_.insert(trim(text)));
        }
    }
}

void
TagfileIndex::
insertFunction(
    EntryIndex const scope,
    TagfileMember const& member,
    std::string const& anchorFile,
    std::uint8_t const baseUrlIndex)
{
    std::string_view const raw = trim(member.name);
    EntryFlags flags{};
    StringIndex nameId{};
    std::string signatureText;
    if (isPlainName(raw))
    {
        // A plain name needs no parsing here: the name is interned, and
        // the declarator is kept with its parameters when it has some
        std::string_view const list = parameterList(member.arglist);
        nameId = strings_.insert(raw);
        if (!list.empty())
        {
            signatureText = std::string(raw) + std::string(list);
        }
    }
    else
    {
        // A name such as `operator==`, `operator int` or `swap<T>` is
        // parsed with `parseName`; the entry takes the last component as
        // its name, `EntryFlags::conversion` is set for a conversion
        // function, and the whole declarator with its parameters is kept.
        std::string name(raw);
        std::string text = name;
        std::optional<ParsedRef> ref = parseName(text);
        if (!ref)
        {
            name = std::string(withoutParenthesizedSuffix(name));
            text = name;
            ref = parseName(text);
        }
        std::string withParameters;
        if (ref && !ref->HasFunctionParameters)
        {
            std::string_view const list = parameterList(member.arglist);
            if (!list.empty())
            {
                withParameters = name + std::string(list);
                if (std::optional<ParsedRef> parsed =
                        parseDeclarator(withParameters))
                {
                    ref = std::move(parsed);
                }
            }
        }
        if (!ref || ref->Components.empty())
        {
            nameId = strings_.insert(name);
        }
        else
        {
            ParsedRefComponent const& last = ref->Components.back();
            nameId = strings_.insert(last.isConversion()
                ? std::string_view(name) : last.Name);
            if (last.isConversion())
            {
                flags |= EntryFlags::conversion;
            }
            signatureText = ref->HasFunctionParameters &&
                !withParameters.empty()
                ? std::move(withParameters)
                : std::move(name);
        }
    }
    // The declarator text, which is the name alone when the member writes
    // no parameters. `functionTexts_` keeps it when it is more than the name
    std::string_view const declarator = signatureText.empty()
        ? str(nameId)
        : std::string_view(signatureText);
    if (listed(scope, SymbolKind::Function, nameId, declarator))
    {
        return;
    }
    EntryIndex const id =
        insertEntry(scope, SymbolKind::Function, str(nameId), flags);
    setRelativeReference(id, anchorFile, member.anchor, baseUrlIndex);
    if (!signatureText.empty() && signatureText != str(nameId))
    {
        functionTexts_.emplace(id, strings_.insert(signatureText));
    }
    insert(id);
}

void
TagfileIndex::
insertEnumeration(
    EntryIndex const scope,
    TagfileCompound const& compound,
    TagfileMember const& member,
    std::vector<EnumAnchor>& enums,
    std::uint8_t const baseUrlIndex)
{
    std::string_view const name = trim(member.name);
    std::string const& anchorFile = anchorFileOf(compound, member);
    bool const documented = isUsableAnchorFile(anchorFile) ||
        std::ranges::any_of(member.enumerators, [&](TagfileEnumerator const& e)
        {
            return isUsableAnchorFile(e.file.empty() ? anchorFile : e.file);
        });
    if (!documented ||
        listed(scope, SymbolKind::Enum, strings_.insert(name)))
    {
        return;
    }
    EntryIndex const id = insertEntry(scope, SymbolKind::Enum, name,
        member.enumerators.empty() ? EntryFlags{} : EntryFlags::scopedEnum);
    setRelativeReference(id, anchorFile, member.anchor, baseUrlIndex);
    insert(id);
    enums.push_back({id, anchorFile, member.anchor});
    for (TagfileEnumerator const& enumerator: member.enumerators)
    {
        EntryIndex const constant =
            insertEntry(id, SymbolKind::EnumConstant, enumerator.name);
        setRelativeReference(constant,
            enumerator.file.empty() ? anchorFile : enumerator.file,
            enumerator.anchor, baseUrlIndex);
        insert(constant);
    }
}

EntryIndex
TagfileIndex::
enumerationOf(
    EntryIndex const scope,
    TagfileCompound const& compound,
    TagfileMember const& member,
    std::vector<EnumAnchor> const& enums)
{
    std::string const& anchorFile = anchorFileOf(compound, member);
    EnumAnchor const* best = nullptr;
    for (EnumAnchor const& candidate: enums)
    {
        if (candidate.file == anchorFile &&
            (candidate.anchor.empty()
                ? member.anchor.empty()
                : member.anchor.starts_with(candidate.anchor)) &&
            (!best || candidate.anchor.size() > best->anchor.size()))
        {
            best = &candidate;
        }
    }
    if (best)
    {
        return best->entry;
    }
    for (EntryIndex const unnamed: membersNamed(scope, StringIndex{}))
    {
        if (entries_[unnamed].kind == SymbolKind::Enum &&
            !entries_[unnamed].has(EntryFlags::scopedEnum))
        {
            return unnamed;
        }
    }
    EntryIndex const id = insertEntry(scope, SymbolKind::Enum, {});
    insert(id);
    return id;
}

void
TagfileIndex::
insertMembers(
    EntryIndex const scope,
    TagfileCompound const& compound,
    std::uint8_t const baseUrlIndex)
{
    std::vector<EnumAnchor> enums;
    for (TagfileMember const& member: compound.members)
    {
        std::string_view const name = trim(member.name);
        std::string const& anchorFile = anchorFileOf(compound, member);
        bool const hasUrl = isUsableAnchorFile(anchorFile);
        std::string_view const kind = member.kind;
        if (kind == "function" || kind == "slot" || kind == "signal")
        {
            if (hasUrl && !name.empty())
            {
                insertFunction(scope, member, anchorFile, baseUrlIndex);
            }
        }
        else if (kind == "enumeration")
        {
            insertEnumeration(scope, compound, member, enums, baseUrlIndex);
        }
        else if (kind == "typedef")
        {
            if (!hasUrl || name.empty() ||
                listed(scope, SymbolKind::Typedef, strings_.insert(name)))
            {
                continue;
            }
            EntryIndex const id = insertEntry(scope, SymbolKind::Typedef, name);
            setRelativeReference(id, anchorFile, member.anchor, baseUrlIndex);
            std::string_view const target = trim(member.type);
            if (!target.empty())
            {
                targetTexts_.try_emplace(id, strings_.insert(target));
            }
            insert(id);
        }
        else if (kind == "variable" || kind == "property" ||
            kind == "event")
        {
            if (hasUrl && !name.empty() &&
                !listed(scope, SymbolKind::Variable, strings_.insert(name)))
            {
                EntryIndex const id =
                    insertEntry(scope, SymbolKind::Variable, name);
                setRelativeReference(
                    id, anchorFile, member.anchor, baseUrlIndex);
                insert(id);
            }
        }
    }

    // The enumerators of unscoped enumerations come as members of the
    // scope, so their enumerations have to be there first.
    for (TagfileMember const& member: compound.members)
    {
        std::string_view const name = trim(member.name);
        if (member.kind != "enumvalue" || name.empty() ||
            !isUsableAnchorFile(anchorFileOf(compound, member)))
        {
            continue;
        }
        EntryIndex const owner =
            enumerationOf(scope, compound, member, enums);
        if (listed(owner, SymbolKind::EnumConstant, strings_.insert(name)))
        {
            continue;
        }
        EntryIndex const id =
            insertEntry(owner, SymbolKind::EnumConstant, name);
        setRelativeReference(id, anchorFileOf(compound, member),
            member.anchor, baseUrlIndex);
        insert(id);
    }
}

void
TagfileIndex::
insertCompound(
    TagfileCompound const& compound,
    std::unordered_map<std::string, SymbolKind> const& compoundKinds,
    std::uint8_t const baseUrlIndex)
{
    std::string const key(trim(compound.name));
    EntryIndex const scope = ensureScope(key, compoundKinds);
    if (!key.empty())
    {
        nameScope(scope, key, compoundKinds);
        setRelativeReference(scope, compound.fileName, "", baseUrlIndex);
    }
    fillRecord(scope, compound);
    insertMembers(scope, compound, baseUrlIndex);
}

Expected<void>
TagfileIndex::
insert(std::string_view const contents, std::string_view const baseUrl)
{
    if (baseUrls_.size() >= 255)
    {
        return Unexpected(Error(
            "too many tagfiles: at most 255 can be read"));
    }

    // The first reading: the names of the compounds, which tell
    // what kind of scope each name is and which namespaces are inline.
    // It checks every element the second reading reads, so a tagfile
    // that fails fails here, before any entry is added
    std::unordered_map<std::string, SymbolKind> compoundKinds;
    std::set<std::string, std::less<>> inlineNamespaces;
    {
        std::vector<TagfileCompound> names;
        MRDOCS_TRY(forEachCompound(contents, TagfileCompoundDetail::Names,
            [&](TagfileCompound&& compound)
            {
                if (compound.isNamespace)
                {
                    names.push_back(std::move(compound));
                    return;
                }
                std::string const key(trim(compound.name));
                if (!key.empty())
                {
                    compoundKinds.emplace(key,
                        compound.kind == "concept"
                            ? SymbolKind::Concept
                            : SymbolKind::Record);
                }
            }));
        inlineNamespaces = inferInlineNamespaces(names, compoundKinds);
    }

    std::uint8_t const baseUrlIndex =
        static_cast<std::uint8_t>(baseUrls_.size());
    baseUrls_.emplace_back(normalizeBaseUrl(baseUrl));

    // The second reading adds the entries, one compound at a time
    MRDOCS_TRY(forEachCompound(contents, TagfileCompoundDetail::Full,
        [&](TagfileCompound&& compound)
        {
            insertCompound(compound, compoundKinds, baseUrlIndex);
        }));
    for (std::string const& name: inlineNamespaces)
    {
        Optional<EntryIndex> const found = findScope(name);
        if (found && entries_[*found].kind == SymbolKind::Namespace)
        {
            TagfileEntry& entry = entries_[*found];
            entry.flags |= EntryFlags::inlineNamespace;
            entries_[*entry.parent].flags |= EntryFlags::hasTransparentMember;
        }
    }
    return {};
}

Expected<void>
TagfileIndex::
insertFile(std::string_view const path, std::string_view const baseUrl)
{
    MRDOCS_TRY(std::string const contents, files::getFileText(path));
    Expected<void> const inserted = insert(contents, baseUrl);
    if (!inserted.has_value())
    {
        return Unexpected(formatError(
            "{}: {}", path, inserted.error().reason()));
    }
    return {};
}

} // mrdocs::detail::tagfile
