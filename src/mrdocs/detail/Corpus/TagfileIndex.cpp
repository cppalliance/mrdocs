//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/detail/Corpus/TagfileIndex.hpp>
#include "TagfileIndex/DeclarationText.hpp"
#include "TagfileIndex/Names.hpp"
#include "TagfileIndex/TagfileUrl.hpp"
#include "../ParseRef/ParsedRefTemplateArgument.hpp"
#include <mrdocs/ADT/Optional.hpp>
#include <mrdocs/Config.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <mrdocs/Support/String/String.hpp>
#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mrdocs::detail::tagfile {

namespace {

/*  Return whether a parameter declaration is a type-constraint.

    It is a type-constraint as in `std::integral T`, rather than a non-type
    parameter of a named type as in `order O`.

    A declaration is not constrained when it starts with the keyword of a
    type or template parameter, a fundamental or integer type, or the name
    of an earlier parameter. Otherwise the first token is looked up: the
    tagfiles tell a concept (constrained) from a class, an enumeration or
    an alias (a type), and a name they do not list is taken as
    constrained. `isConcept` answers that lookup, with nothing for a name
    no tagfile lists.

    # Example
    @code{.cpp}
    // A lookup that lists `std::integral` as a concept, and other names as types
    std::function<std::optional<bool>(std::string_view)> const isConcept =
        [](std::string_view const name) { return name == "std::integral"; };
    bool const integral =
        isConstrainedDeclaration("std::integral T", {}, isConcept);
    assert(integral);
    bool const order = isConstrainedDeclaration("order O", {}, isConcept);
    assert(!order);
    bool const integer = isConstrainedDeclaration("int N", {}, isConcept);
    assert(!integer);
    @endcode

    A tagfile shows a type-constraint only as this leading token of a parameter
    declaration, and the constraint may reject the arguments that a pattern
    fits.

    @param declaration The parameter declaration as the tagfile writes it,
        such as `class T` or `std::integral T`.
    @param earlier The parameters declared before this one. A dependent type
        such as `T::type` starts with one of their names.
    @param isConcept The lookup of a name: true for a concept, false for a
        class, an enumeration or an alias, and nothing for a name no
        tagfile lists.
    @return Whether the declaration may start with a type-constraint.
*/
bool
isConstrainedDeclaration(
    std::string_view const declaration,
    std::vector<Polymorphic<TParam>> const& earlier,
    std::function<std::optional<bool>(std::string_view)> const& isConcept)
{
    std::string_view const text = trim(declaration);
    std::size_t end = 0;
    while (end < text.size() &&
        (isAlphabetic(text[end]) || isDigit(text[end]) ||
            text[end] == '_' || text[end] == ':'))
    {
        ++end;
    }
    std::string_view const first = text.substr(0, end);
    static constexpr std::string_view keywords[] = {
        "class", "typename", "template", "auto", "decltype", "const",
        "volatile", "bool", "char", "wchar_t", "char8_t", "char16_t",
        "char32_t", "short", "int", "long", "unsigned", "signed", "float",
        "double", "size_t", "ptrdiff_t", "ssize_t", "intptr_t", "uintptr_t",
        "intmax_t", "uintmax_t", "nullptr_t", "std::size_t",
        "std::ptrdiff_t", "std::nullptr_t", "std::int8_t", "std::int16_t",
        "std::int32_t", "std::int64_t", "std::uint8_t", "std::uint16_t",
        "std::uint32_t", "std::uint64_t", "int8_t", "int16_t", "int32_t",
        "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t",
        "std::intptr_t", "std::uintptr_t", "std::intmax_t",
        "std::uintmax_t", "std::byte"};
    if (std::ranges::find(keywords, first) != std::end(keywords))
    {
        return false;
    }
    // A dependent type, as in `T::type V`, starts with an earlier parameter
    std::string_view const outer = first.substr(0, first.find("::"));
    if (std::ranges::any_of(earlier, [&](Polymorphic<TParam> const& p)
        {
            return !p->Name.empty() && p->Name == outer;
        }))
    {
        return false;
    }
    if (std::optional<bool> const listed = isConcept(first))
    {
        return *listed;
    }
    return true;
}

/*  Append the parameter that `text` declares and return whether it is
    constrained.

    `text` is as the tagfile writes it, `class C = char`: the parameter
    gets the name `C` and the default argument `char`. The default is read
    as one template argument, as `parseType` reads a type.
    `typename... Ts` appends the pack `Ts`;
    `class` appends a parameter with an empty name. `isConcept` is passed
    to `isConstrainedDeclaration`.

    The type-constraint is read from the declaration because the name of the
    specialization, `lib::k5<T*>`, does not carry it.

    @param params The parameters read so far, which the new one is appended
        to and which `isConstrainedDeclaration` reads, because a
        declaration may start with the name of an earlier parameter.
    @param text The declaration of one parameter, as the tagfile writes it,
        such as `class C = char` or `typename... Ts`.
    @param isConcept The lookup `isConstrainedDeclaration` uses.
    @return Whether the new parameter may start with a type-constraint.
*/
bool
addTemplateParameters(
    std::vector<Polymorphic<TParam>>& params,
    std::string_view const text,
    std::function<std::optional<bool>(std::string_view)> const& isConcept)
{
    std::string_view declaration = text;
    std::string_view defaultText;
    if (std::size_t const eq = topLevelEquals(text);
        eq != std::string_view::npos)
    {
        declaration = text.substr(0, eq);
        defaultText = trim(text.substr(eq + 1));
    }
    bool const constrained =
        isConstrainedDeclaration(declaration, params, isConcept);
    Polymorphic<TParam> parameter(std::in_place_type<TypeTParam>);
    std::string_view const name = lastIdentifier(declaration);
    parameter->Name = name == "class" || name == "typename"
        ? std::string()
        : std::string(name);
    parameter->IsParameterPack =
        declaration.find("...") != std::string_view::npos;
    if (!defaultText.empty())
    {
        if (Expected<ParsedRefTemplateArgument> argument =
                mrdocs::parse<ParsedRefTemplateArgument>(defaultText))
        {
            parameter->Default = std::move(argument->Value);
        }
    }
    params.push_back(std::move(parameter));
    return constrained;
}

/*  Return the name of a specialization written with its template arguments.

    The entry holds `box` and `char, int` apart, and `parseName` reads them
    as the one name `box<char, int>`.
*/
std::string
nameWithTemplateArguments(std::string_view name, std::string_view args)
{
    std::string result(name);
    result += '<';
    result += args;
    result += '>';
    return result;
}

/*  Return whether an entry is an inline namespace or an unscoped enumeration.

    The members of both are members of the scope around them too: `slow`
    of the unscoped `lib::mode` is a member of `lib`.
*/
bool
isTransparent(TagfileEntry const& entry) noexcept
{
    return entry.has(EntryFlags::inlineNamespace) ||
        (entry.kind == SymbolKind::Enum &&
            !entry.has(EntryFlags::scopedEnum));
}

/*  Return whether one member comes before another in the list of their scope.

    The order is `(name, isSpecialization, position)`: the `StringIndex`
    of the name, then the entries that are not specializations, then the
    order the entries were added. So `lib::box` comes before `lib::box<int>`
    even when it is added after it, and an overload added first comes first.

    `TagfileIndex::membersNamed` binary searches a list kept in this order.
*/
bool
listedBefore(
    IndexedVector<EntryIndex, TagfileEntry> const& entries,
    EntryIndex const a,
    EntryIndex const b) noexcept
{
    TagfileEntry const& ea = entries[a];
    TagfileEntry const& eb = entries[b];
    if (ea.name != eb.name)
    {
        return ea.name < eb.name;
    }
    bool const sa = ea.has(EntryFlags::specialization);
    bool const sb = eb.has(EntryFlags::specialization);
    if (sa != sb)
    {
        return !sa;
    }
    return a < b;
}

/*  The parse of the declarator of a function entry, with the text it was read from.

    The names in `ref` are views into the text, so the two are kept together,
    at one address.
*/
struct ParsedDeclarator
{
    // The declarator, a copy of the text of the index: `f(int x) const`.
    std::string text;

    // The parse of `text`, and nothing when it does not parse.
    std::optional<ParsedRef> ref;

    /*  Construct the parse of a declarator.

        The text is stored before the views into it are made.
    */
    explicit
    ParsedDeclarator(std::string_view const declarator)
        : text(declarator)
        , ref(parseDeclarator(text))
    {
    }

    // A copy would hold views into the text of the original
    ParsedDeclarator(ParsedDeclarator const&) = delete;
    ParsedDeclarator& operator=(ParsedDeclarator const&) = delete;
};

/*  The template arguments and parameters read from the text of an entry.

    `TemplateSignature` only views the two lists, so this holds them in its
    `storage`.
*/
struct ParsedTemplate
{
    // The template arguments: `T*` for the entry of `lib::box<T*>`.
    std::vector<Polymorphic<TArg>> args;

    // The template parameters: `class T` for the same entry.
    std::vector<Polymorphic<TParam>> params;
};

/*  Return the class of a function that a tagfile lists in a scope.

    A tagfile writes a constructor as a function with the name of its class,
    with nothing else to tell it.

    @param name The name of the function.
    @param scope The entry of the scope, or nothing.
    @param scopeName The name of the scope.
    @param last The last component of the declarator.
*/
FunctionClass
functionClassOf(
    std::string_view const name,
    TagfileEntry const& scope,
    std::string_view const scopeName,
    ParsedRefComponent const& last)
{
    if (last.isConversion())
    {
        return FunctionClass::Conversion;
    }
    if (name.starts_with("~"))
    {
        return FunctionClass::Destructor;
    }
    return scope.kind == SymbolKind::Record && scopeName == name
        ? FunctionClass::Constructor
        : FunctionClass::Normal;
}

} // (anon)

std::size_t
TagfileIndex::
size() const noexcept
{
    // The number of entries the tagfiles listed, which is `entries_` without
    // the global namespace entry at position 0; a new index has size 0
    return entries_.empty() ? 0 : entries_.size() - 1;
}

std::string_view
TagfileIndex::
declaratorText(EntryIndex const entry) const
{
    auto const it = functionTexts_.find(entry);
    return it == functionTexts_.end()
        ? nameOf(entries_[entry])
        : str(it->second);
}

std::span<EntryIndex const>
TagfileIndex::
membersOf(EntryIndex const entry) const noexcept
{
    auto const it = members_.find(entry);
    return it == members_.end()
        ? std::span<EntryIndex const>()
        : std::span<EntryIndex const>(it->second);
}

std::span<EntryIndex const>
TagfileIndex::
membersNamed(EntryIndex const entry, StringIndex const name) const noexcept
{
    std::span<EntryIndex const> const all = membersOf(entry);
    auto const named = std::ranges::equal_range(
        all, name, {},
        [&](EntryIndex const member)
        {
            return entries_[member].name;
        });
    return std::span<EntryIndex const>(named.begin(), named.end());
}

std::optional<std::string>
TagfileIndex::
url(EntryIndex const entry) const
{
    TagfileEntry const& e = entries_[entry];
    if (e.anchorFile == StringIndex{})
    {
        return std::nullopt;
    }
    std::string const& baseUrl = baseUrls_[e.baseUrlIndex];
    return withDelimitersEncoded(
        makeTagfileUrl(baseUrl, str(e.anchorFile), str(e.anchor)),
        isNonUrlPrefix(baseUrl) ? baseUrl.size() : 0);
}

std::optional<bool>
TagfileIndex::
namesConcept(
    std::string_view const name,
    EntryIndex const scope) const
{
    // The name is looked up from the scope outwards, as the compound
    // wrote it
    for (Optional<EntryIndex> from = scope; from; from = entries_[*from].parent)
    {
        Optional<EntryIndex> context = from;
        std::string_view rest = name;
        std::optional<bool> result;
        while (!rest.empty())
        {
            auto const [component, next] = splitOutermost(rest);
            rest = next;
            Optional<StringIndex> const id = findString(component);
            if (!id)
            {
                context = std::nullopt;
                break;
            }
            std::span<EntryIndex const> const named =
                membersNamed(*context, *id);
            if (rest.empty())
            {
                for (EntryIndex const member: named)
                {
                    switch (entries_[member].kind)
                    {
                    case SymbolKind::Concept:
                        return true;
                    case SymbolKind::Record:
                    case SymbolKind::Enum:
                    case SymbolKind::Typedef:
                    case SymbolKind::Using:
                        result = false;
                        break;
                    default:
                        break;
                    }
                }
                break;
            }
            Optional<EntryIndex> hit;
            for (EntryIndex const member: named)
            {
                SymbolKind const k = entries_[member].kind;
                if (k == SymbolKind::Namespace || k == SymbolKind::Record)
                {
                    hit = member;
                    break;
                }
            }
            if (!hit)
            {
                context = std::nullopt;
                break;
            }
            context = hit;
        }
        if (context && result)
        {
            return result;
        }
    }
    return std::nullopt;
}

TagfileIndex::SearchedName
TagfileIndex::
searchedName(ParsedRefComponent const& component) const
{
    return {
        .name = component.Name.empty()
            ? std::nullopt : findString(component.Name),
        .isConversion = component.isConversion()};
}

TagfileIndex::VisibleMembersView
TagfileIndex::
visibleMembers(Node const scope, ParsedRefComponent const& component) const
{
    return {*this, searchedName(component), scope};
}

std::span<EntryIndex const>
TagfileIndex::
directMembers(Node const scope, SearchedName const& searched) const noexcept
{
    if (searched.isConversion)
    {
        return membersOf(*scope);
    }
    return searched.name
        ? membersNamed(*scope, *searched.name)
        : std::span<EntryIndex const>();
}

TagfileIndex::Node
TagfileIndex::
matching(EntryIndex const entry, SearchedName const& searched) const noexcept
{
    if (searched.isConversion && !entries_[entry].has(EntryFlags::conversion))
    {
        return std::nullopt;
    }
    return entry;
}

TagfileIndex::Node
TagfileIndex::
nextTransparent(Node const scope, Node const previous) const noexcept
{
    if (!entries_[*scope].has(EntryFlags::hasTransparentMember))
    {
        return std::nullopt;
    }
    std::span<EntryIndex const> const members = membersOf(*scope);
    auto const before = [&](EntryIndex const a, EntryIndex const b)
    {
        return listedBefore(entries_, a, b);
    };
    auto const first = previous
        ? std::ranges::upper_bound(members, *previous, before)
        : members.begin();
    auto const next = std::ranges::find_if(first, members.end(),
        [&](EntryIndex const member)
        {
            return isTransparent(entries_[member]);
        });
    return next == members.end() ? Node() : Node(*next);
}

TagfileIndex::Node
TagfileIndex::
global() const noexcept
{
    return EntryIndex{};
}

TagfileIndex::Node
TagfileIndex::
parent(Node const node) const noexcept
{
    return node ? entries_[*node].parent : std::nullopt;
}

SymbolKind
TagfileIndex::
kind(Node const node) const noexcept
{
    return node ? entries_[*node].kind : SymbolKind::Namespace;
}

std::string_view
TagfileIndex::
name(Node const node) const noexcept
{
    return node ? nameOf(entries_[*node]) : std::string_view();
}

std::span<StringIndex const>
TagfileIndex::
baseTextsOf(Node const record) const noexcept
{
    if (!record || entries_[*record].kind != SymbolKind::Record)
    {
        return {};
    }
    auto const it = baseTexts_.find(*record);
    return it == baseTexts_.end()
        ? std::span<StringIndex const>()
        : std::span<StringIndex const>(it->second);
}

NodeAndText<TagfileIndex::Node>
TagfileIndex::
aliasTarget(Node const alias) const
{
    NodeAndText<Node> target;
    // A type that is not the name of a symbol names nothing to step into
    if (Optional<Polymorphic<Type>> const type = aliasedType(alias);
        type && (*type)->isNamed())
    {
        target.text = str(targetTexts_.at(*alias));
        target.lookupFirst = true;
    }
    return target;
}

Optional<Polymorphic<Type>>
TagfileIndex::
aliasedType(Node const node) const
{
    if (!node || entries_[*node].kind != SymbolKind::Typedef)
    {
        return std::nullopt;
    }
    auto const it = targetTexts_.find(*node);
    return it == targetTexts_.end()
        ? std::nullopt
        : parseType(str(it->second));
}

FunctionSignature
TagfileIndex::
function(Node const node) const
{
    FunctionSignature result;
    if (!node || entries_[*node].kind != SymbolKind::Function)
    {
        return result;
    }
    static NoexceptInfo const noexceptNone;
    result.overloadable = true;
    result.noexceptInfo = &noexceptNone;
    result.isFunction = true;
    auto const parsed =
        std::make_shared<ParsedDeclarator const>(declaratorText(*node));
    result.storage = parsed;
    if (!parsed->ref)
    {
        return result;
    }
    ParsedRef const& ref = *parsed->ref;
    if (ref.HasFunctionParameters)
    {
        result.params =
            std::span<Polymorphic<Type> const>{ref.FunctionParameters};
    }
    result.explicitObject = ref.IsExplicitObjectMemberFunction;
    result.variadic = ref.IsVariadic;
    result.refQualifier = ref.Kind;
    result.isConst = ref.IsConst;
    result.isVolatile = ref.IsVolatile;
    result.noexceptInfo = &ref.ExceptionSpec;
    if (!ref.Components.empty())
    {
        // The operator and the conversion type of a function are in the
        // last component of its declarator
        ParsedRefComponent const& last = ref.Components.back();
        TagfileEntry const& e = entries_[*node];
        TagfileEntry const& scope = entries_[*e.parent];
        result.funcClass =
            functionClassOf(nameOf(e), scope, nameOf(scope), last);
        result.overloadedOperator = last.Operator;
        if (last.isConversion())
        {
            result.returnType = &*last.ConversionType;
        }
    }
    return result;
}

TemplateSignature
TagfileIndex::
templ(Node const node) const
{
    TemplateSignature result;
    if (!node)
    {
        return result;
    }
    TagfileEntry const& e = entries_[*node];
    if (e.kind == SymbolKind::Function)
    {
        std::string_view const text = declaratorText(*node);
        if (text.find('<') == std::string_view::npos)
        {
            return result;
        }
        auto const parsed = std::make_shared<ParsedDeclarator const>(text);
        if (parsed->ref && !parsed->ref->Components.empty())
        {
            ParsedRefComponent const& last = parsed->ref->Components.back();
            result.present = last.HasTemplateArguments;
            result.args = last.TemplateArguments;
        }
        result.storage = parsed;
        return result;
    }
    if (e.kind != SymbolKind::Record && e.kind != SymbolKind::Concept)
    {
        return result;
    }
    auto const params = templateParameterTexts_.find(*node);
    bool const hasParams = params != templateParameterTexts_.end();
    result.primary = e.has(EntryFlags::specialization);
    result.present = result.primary || hasParams;
    if (!result.present && e.kind == SymbolKind::Record && e.parent)
    {
        // A tagfile may list a class template with no `<templarg>`, and a
        // specialization of the name then tells that it is one
        result.present = std::ranges::any_of(
            membersNamed(*e.parent, e.name),
            [&](EntryIndex const sibling)
            {
                return entries_[sibling].kind == SymbolKind::Record &&
                    entries_[sibling].has(EntryFlags::specialization);
            });
    }
    if (!result.primary && !hasParams)
    {
        return result;
    }
    auto const parsed = std::make_shared<ParsedTemplate>();
    if (result.primary)
    {
        std::string const last =
            nameWithTemplateArguments(nameOf(e), argumentsText(node));
        std::optional<ParsedRef> const ref = parseName(last);
        std::size_t const open = last.find('<');
        if (ref && !ref->Components.empty())
        {
            parsed->args = ref->Components.back().TemplateArguments;
        }
        else if (open != std::string::npos && last.ends_with('>'))
        {
            // Arguments the parser cannot read stay one expression, so the
            // entry is still a specialization of the name
            Polymorphic<TArg> argument(std::in_place_type<ConstantTArg>);
            static_cast<ConstantTArg&>(*argument).Value.Written = trim(
                std::string_view(last).substr(open + 1, last.size() - open - 2));
            parsed->args.push_back(std::move(argument));
        }
    }
    if (hasParams)
    {
        for (StringIndex const param: params->second)
        {
            result.constrained |= addTemplateParameters(
                parsed->params, str(param),
                [&](std::string_view const name) -> std::optional<bool>
                {
                    return e.parent
                        ? namesConcept(name, *e.parent)
                        : std::nullopt;
                });
        }
    }
    result.args = parsed->args;
    result.params = parsed->params;
    result.storage = parsed;
    return result;
}

std::string_view
TagfileIndex::
argumentsText(Node const node) const
{
    auto const it = node
        ? specializationArgumentTexts_.find(*node)
        : specializationArgumentTexts_.end();
    return it == specializationArgumentTexts_.end()
        ? std::string_view()
        : str(it->second);
}

void
TagfileIndex::
insert(EntryIndex const entry)
{
    TagfileEntry const& e = entries_[entry];
    MRDOCS_ASSERT(e.parent);
    auto const before = [&](EntryIndex const a, EntryIndex const b)
    {
        return listedBefore(entries_, a, b);
    };
    std::vector<EntryIndex>& list = members_[*e.parent];
    list.insert(std::ranges::upper_bound(list, entry, before), entry);
    if (isTransparent(e))
    {
        entries_[*e.parent].flags |= EntryFlags::hasTransparentMember;
    }
}

void
TagfileIndex::
shrink_to_fit()
{
    entries_.shrink_to_fit();
    baseUrls_.shrink_to_fit();
    strings_.shrinkToFit();
    members_.rehash(0);
    for (auto& [scope, list]: members_)
    {
        list.shrink_to_fit();
    }
    functionTexts_.rehash(0);
    templateParameterTexts_.rehash(0);
    for (auto& [entry, texts]: templateParameterTexts_)
    {
        texts.shrink_to_fit();
    }
    specializationArgumentTexts_.rehash(0);
    baseTexts_.rehash(0);
    for (auto& [record, texts]: baseTexts_)
    {
        texts.shrink_to_fit();
    }
    targetTexts_.rehash(0);
}

namespace {

/*  The name of the bundled cppreference tagfile in the `tagfiles`
    directory of the addons.
*/
constexpr std::string_view kCppreferenceTagfileName =
    "cppreference-doxygen-web.tag.xml";

/*  The base URL of the documentation of the bundled cppreference
    tagfile.

    The anchor files of that tagfile are relative. Without this prefix,
    `normalizeBaseUrl` would turn the empty base URL into `./`, and
    `std::vector::push_back` would link to
    `./cpp/container/vector/push_back`, a page the output does not ship.
*/
constexpr std::string_view kCppreferenceBaseUrl =
    "https://en.cppreference.com/";

/*  Read one tagfile into `index` and report the time the read took.

    The debug line tells which tagfile reads slowly when the list is
    long.

    @param baseUrl The base URL of the documentation the tagfile
    describes.
    @return Nothing, or the error of `TagfileIndex::insertFile`, which
    names the file.
*/
Expected<void>
loadOneTagfile(
    TagfileIndex& index,
    std::string_view path,
    std::string_view baseUrl,
    report::Reporter& reporter)
{
    using clock_type = std::chrono::steady_clock;
    auto const start = clock_type::now();
    MRDOCS_TRY(index.insertFile(path, baseUrl));
    auto const elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        clock_type::now() - start);
    reporter.debug(
        "  - \"{}\": read in {:.1f} ms",
        path,
        static_cast<double>(elapsed.count()) / 1000.0);
    return {};
}

} // (anon)

Expected<TagfileIndex>
loadTagfiles(Config const& config, report::Reporter& reporter)
{
    // The tagfiles are read in the order the user wrote them, and a symbol
    // two of them list is the one of the earlier tagfile.
    TagfileIndex index;
    for (PathMapEntry const& entry: config.inputTagfiles)
    {
        std::string const& path = entry.path;
        std::string const& baseUrl = entry.value;
        MRDOCS_TRY(loadOneTagfile(index, path, baseUrl, reporter));
    }

    // The bundled cppreference tagfile goes last, so a tagfile of the
    // user's that lists the same symbol wins. It lives in the `tagfiles`
    // directory of the addons. Without it, MrDocs warns and links nothing to
    // cppreference.com.
    if (config.useCppreferenceTagfile)
    {
        std::string const cppreferenceTagfile = files::appendPath(
            config.addons, "tagfiles", kCppreferenceTagfileName);
        if (files::exists(cppreferenceTagfile))
        {
            MRDOCS_TRY(loadOneTagfile(
                index, cppreferenceTagfile, kCppreferenceBaseUrl,
                reporter));
        }
        else
        {
            reporter.warn(
                "use-cppreference-tagfile: \"{}\" does not exist, so "
                "nothing links to cppreference.com",
                cppreferenceTagfile);
        }
    }
    // No more tagfiles are read, so the index gives its spare capacity back
    index.shrink_to_fit();
    return index;
}

} // mrdocs::detail::tagfile
