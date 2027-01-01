//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2024 Fernando Pelliccioni (fpelliccioni@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "TagfileWriter.hpp"
#include "VisitorHelpers.hpp"
#include "detail/TagfileWriter/MetadataAsText.hpp"
#include <mrdocs/Support/RawOstream.hpp>
#include <mrdocs/Config.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <llvm/Support/FileSystem.h>

namespace mrdocs {

//------------------------------------------------
//
// TagfileWriter
//
//------------------------------------------------

TagfileWriter::
TagfileWriter(
    Corpus const& corpus,
    Config const& config,
    hbs::HandlebarsURLGenerator const& urlGenerator,
    llvm::raw_ostream& os,
    std::string_view const defaultFilename
    ) noexcept
    : corpus_(corpus)
    , config_(config)
    , urlGenerator_(urlGenerator)
    , os_(os)
    , tags_(os)
    , defaultFilename_(defaultFilename)
{}

Expected<TagfileWriter>
TagfileWriter::
create(
    Corpus const& corpus,
    Config const& config,
    hbs::HandlebarsURLGenerator const& urlGenerator,
    llvm::raw_ostream& os,
    std::string_view defaultFilename)
{
    return TagfileWriter(corpus, config, urlGenerator, os, defaultFilename);
}

void
TagfileWriter::
build()
{
    initialize();
    operator()(corpus_.globalNamespace());
    finalize();
}

void
TagfileWriter::
initialize()
{
    os_ << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    os_ << "<tagfile>\n";
}

void
TagfileWriter::
finalize()
{
    os_ << "</tagfile>\n";
}


template<class T>
requires std::derived_from<T, Symbol>
void
TagfileWriter::
operator()(T const& I)
{
    if (!shouldGenerate(I, config_))
    {
        return;
    }

    if constexpr (T::isNamespace())
    {
        // Namespaces are compound elements with members
        writeNamespace(I);
    }
    else if constexpr (T::isRecord() || T::isConcept())
    {
        // Records and concepts are compound elements of their own.
        // Everything else is a member of the scope it belongs to.
        writeScope(I);
    }
    else if constexpr (T::isUsing())
    {
        // A using-declared class is a compound of its own under the scope
        // that declares the name, as Doxygen writes it
        writeUsedRecord(I);
    }
}

#define INFO(Type) template void TagfileWriter::operator()<Type##Symbol>(Type##Symbol const&);
#include <mrdocs/Metadata/Symbol/SymbolNodes.inc>

void
TagfileWriter::
writeNamespace(
    NamespaceSymbol const& I)
{
    // Check if this namespace contains only other namespaces
    bool onlyNamespaces = true;
    corpus_.visitMembers(I, [&](Symbol const& U)
    {
        if (!shouldGenerate(U, config_))
        {
            return;
        }

        // An inline namespace has an element in the compound of the namespace
        // around it, whatever it holds, so that one gets a compound
        if (U.Kind != SymbolKind::Namespace || U.asNamespace().IsInline)
        {
            onlyNamespaces = false;
        }
    });

    // Write the compound element for this namespace
    if (!onlyNamespaces)
    {
        tags_.open("compound", {
            { "kind", "namespace" }
        });

        tags_.write("name", corpus_.qualifiedName(I));
        tags_.write("filename", generateFilename(I));
        writeMembers(I);
        tags_.close("compound");
    }

    // Write compound elements for the members of this namespace. With
    // `inline-namespace-members: copy`, the members of an inline namespace
    // are here too, and their compounds are written with that namespace.
    constexpr Corpus::VisitMembersOptions own{.skipInherited = true};
    corpus_.visitMembers<own>(I, [this](auto const& J)
        {
            this->operator()(J);
        });
}

template<class T>
requires std::derived_from<T, Symbol>
void
TagfileWriter::
writeScope(
    T const& I,
    std::string const* const copyName
)
{
    std::string_view kind = "class";
    if constexpr (T::isRecord())
    {
        kind = toString(I.KeyKind);
    }
    else
    {
        kind = "concept";
    }
    tags_.open("compound", {{ "kind", kind }});
    tags_.write("name", copyName
        ? *copyName
        : corpus_.qualifiedName(I, {.templateArguments = true}));
    tags_.write("filename", generateFilename(I));
    if constexpr (T::isRecord())
    {
        if (I.Template)
        {
            for (Polymorphic<TParam> const& param: I.Template->Params)
            {
                tags_.write(
                    "templarg",
                    detail::templateParameterAsText(
                        *param, I.Template->Params));
            }
        }
        for (BaseInfo const& base: I.Bases)
        {
            tags_.write("base", detail::baseClassAsText(corpus_, base));
        }
        writeMembers(I);
    }
    tags_.close("compound");

    if constexpr (T::isRecord())
    {
        // A copy under another scope has no nested compounds of its own:
        // the nested records are the ones of the class it copies
        if (copyName)
        {
            return;
        }
        // Write compound elements for the nested records. Only those
        // genuinely nested in this record (Parent == I.id): the members
        // inherited from a base are described in the compound of the base.
        constexpr Corpus::VisitMembersOptions own{.skipInherited = true};
        corpus_.visitMembers<own>(I, [this]<typename U>(U const& J)
        {
            if constexpr (U::isRecord() || U::isConcept() || U::isUsing())
            {
                if (!J.InheritedFrom)
                {
                    this->operator()(J);
                }
            }
        });
    }
}

template<class T, class F>
requires std::derived_from<T, Symbol> &&
    SymbolKindVisitor<F>
void
TagfileWriter::
visitPotentiallyInlinedMembers(T const& I, F&& f) const
{
    std::unordered_set<SymbolID> seen;
    visitPotentiallyInlinedMembers(I, f, seen);
}

template<class T, class F>
requires std::derived_from<T, Symbol> &&
    SymbolKindVisitor<F>
void
TagfileWriter::
visitPotentiallyInlinedMembers(
    T const& I, F&& f, std::unordered_set<SymbolID>& seen) const
{
    std::vector<NamespaceSymbol const*> inlineNamespaces;
    // The members of a namespace can have an inline namespace as the parent
    constexpr Corpus::VisitMembersOptions options{
        .skipInherited = T::isRecord()};
    corpus_.visitMembers<options>(I, [&]<typename U>(U const& J)
    {
        if (!seen.insert(J.id).second)
        {
            return;
        }
        f(J);
        if constexpr (U::isNamespace())
        {
            if (J.IsInline)
            {
                inlineNamespaces.push_back(&J);
            }
        }
    });
    // The members of an inline namespace are members of the namespace around
    // it as well, and `Corpus::visitMembers` reaches them only through the
    // inline namespace
    for (NamespaceSymbol const* const J : inlineNamespaces)
    {
        visitPotentiallyInlinedMembers(*J, f, seen);
    }
}

template<class T>
requires std::derived_from<T, Symbol>
void
TagfileWriter::
writeMembers(T const& I)
{
    // The inline namespaces of a namespace, and the namespaces that are
    // members of an inline namespace of it
    if constexpr (T::isNamespace())
    {
        visitPotentiallyInlinedMembers(I, [&]<typename U>(U const& J)
        {
            if constexpr (U::isNamespace())
            {
                if ((J.IsInline || J.Parent != I.id) &&
                    shouldGenerate(J, config_))
                {
                    tags_.write(
                        "namespace",
                        detail::nameAsPotentiallyInlinedMemberOf(
                            corpus_, J, I));
                }
            }
        });
    }

    // The records nested in the scope
    visitPotentiallyInlinedMembers(I, [&]<typename U>(U const& J)
    {
        if constexpr (U::isRecord())
        {
            if (!(T::isRecord() && J.InheritedFrom) &&
                shouldGenerate(J, config_))
            {
                tags_.write(
                    "class",
                    detail::nameAsPotentiallyInlinedMemberOf(corpus_, J, I),
                    {{"kind", toString(J.KeyKind)}});
            }
        }
        else if constexpr (U::isUsing())
        {
            if (!(T::isRecord() && J.InheritedFrom) &&
                shouldGenerate(J, config_))
            {
                if (RecordSymbol const* const target = usedRecord(J))
                {
                    tags_.write(
                        "class",
                        detail::nameAsPotentiallyInlinedMemberOf(corpus_, J, I),
                        {{"kind", toString(target->KeyKind)}});
                }
            }
        }
    });

    // The members that are not records. The members a record inherits are
    // described in the compound of the base class it inherits them from,
    // also when the record holds copies of them.
    visitPotentiallyInlinedMembers(I, [&]<typename U>(U const& J)
    {
        if ((T::isRecord() && J.InheritedFrom) ||
            !shouldGenerate(J, config_))
        {
            return;
        }
        if constexpr (U::isFunction())
        {
            writeFunctionMember(J);
        }
        else if constexpr (U::isOverloads())
        {
            // An overload set is its member functions. In a class, it can
            // have functions of the base classes too.
            for (SymbolID const& id: J.Members)
            {
                Optional<Symbol const&> member = corpus_.get(id);
                if (member && member->isFunction() &&
                    member->Parent == J.Parent &&
                    !(T::isRecord() && member->InheritedFrom) &&
                    shouldGenerate(*member, config_))
                {
                    writeFunctionMember(member->asFunction());
                }
            }
        }
        else if constexpr (U::isEnum())
        {
            writeEnumMember(J);
            if (!J.Scoped)
            {
                writeUnscopedEnumerators(J);
            }
        }
        else if constexpr (U::isTypedef())
        {
            writeTypedefMember(J);
        }
        else if constexpr (U::isVariable())
        {
            writeVariableMember(J);
        }
        else if constexpr (U::isUsing())
        {
            // As Doxygen writes it, the names a using-declaration introduces
            // are members of the scope with the page and anchor of the
            // declarations they stand for
            writeUsedMembers(J);
        }
    });
}

void
TagfileWriter::
writeFunctionMember(FunctionSymbol const& I)
{
    tags_.open("member", {{"kind", "function"}});
    MRDOCS_ASSERT(!I.ReturnType.valueless_after_move());
    // Doxygen writes no type for constructors, destructors and conversion
    // functions
    bool const hasType = I.FuncClass != FunctionClass::Constructor &&
        I.FuncClass != FunctionClass::Destructor &&
        I.FuncClass != FunctionClass::Conversion;
    tags_.write("type", hasType ? toString(*I.ReturnType) : std::string());
    tags_.write("name", nameWithTemplateArguments(I));
    auto [anchorFile, anchor] = generateFileAndAnchor(I);
    tags_.write("anchorfile", anchorFile);
    tags_.write("anchor", anchor);
    tags_.write("arglist", detail::functionParametersAsText(I));
    tags_.close("member");
}

void
TagfileWriter::
writeEnumMember(EnumSymbol const& I)
{
    tags_.open("member", {{"kind", "enumeration"}});
    tags_.write("name", I.Name);
    auto [anchorFile, anchor] = generateFileAndAnchor(I);
    tags_.write("anchorfile", anchorFile);
    tags_.write("anchor", anchor);
    tags_.write("arglist");
    if (I.Scoped)
    {
        // As Doxygen writes a scoped enumeration. The enumerators of an
        // unscoped one are members of its scope instead.
        for (SymbolID const& id: I.Constants)
        {
            Optional<Symbol const&> constant = corpus_.get(id);
            MRDOCS_CHECK_OR_CONTINUE(constant);
            auto [file, constantAnchor] = generateFileAndAnchor(*constant);
            tags_.write(
                "enumvalue",
                constant->Name,
                {{"file", file}, {"anchor", constantAnchor}});
        }
    }
    tags_.close("member");
}

void
TagfileWriter::
writeUnscopedEnumerators(EnumSymbol const& I)
{
    for (SymbolID const& id: I.Constants)
    {
        Optional<Symbol const&> constant = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(constant);
        tags_.open("member", {{"kind", "enumvalue"}});
        tags_.write("name", constant->Name);
        auto [anchorFile, anchor] = generateFileAndAnchor(*constant);
        tags_.write("anchorfile", anchorFile);
        tags_.write("anchor", anchor);
        tags_.write("arglist");
        tags_.close("member");
    }
}

void
TagfileWriter::
writeTypedefMember(TypedefSymbol const& I)
{
    MRDOCS_ASSERT(!I.Type.valueless_after_move());
    tags_.open("member", {{"kind", "typedef"}});
    tags_.write("type", toString(*I.Type));
    tags_.write("name", I.Name);
    auto [anchorFile, anchor] = generateFileAndAnchor(I);
    tags_.write("anchorfile", anchorFile);
    tags_.write("anchor", anchor);
    tags_.write("arglist");
    tags_.close("member");
}

void
TagfileWriter::
writeUsedMembers(UsingSymbol const& I)
{
    if (I.Class == UsingClass::Enum)
    {
        return;
    }
    auto const copy = [&](Symbol const& target)
    {
        MRDOCS_CHECK_OR(shouldGenerate(target, config_));
        visit(target, [&]<typename S>(S const& symbol)
        {
            if constexpr (S::isFunction())
            {
                // A using-declaration of a base class constructor names no
                // function of the class that has the declaration
                if (symbol.FuncClass != FunctionClass::Constructor &&
                    symbol.FuncClass != FunctionClass::Destructor)
                {
                    writeFunctionMember(symbol);
                }
            }
            else if constexpr (S::isEnum())
            {
                writeEnumMember(symbol);
                if (!symbol.Scoped)
                {
                    writeUnscopedEnumerators(symbol);
                }
            }
            else if constexpr (S::isTypedef())
            {
                writeTypedefMember(symbol);
            }
            else if constexpr (S::isVariable())
            {
                writeVariableMember(symbol);
            }
        });
    };
    for (SymbolID const& id: I.ShadowDeclarations)
    {
        Optional<Symbol const&> const target = corpus_.get(id);
        MRDOCS_CHECK_OR_CONTINUE(target);
        if (OverloadsSymbol const* set = target->asOverloadsPtr())
        {
            for (SymbolID const& member: set->Members)
            {
                if (Optional<Symbol const&> function = corpus_.get(member))
                {
                    copy(*function);
                }
            }
        }
        else
        {
            copy(*target);
        }
    }
}

RecordSymbol const*
TagfileWriter::
usedRecord(UsingSymbol const& I) const
{
    if (I.Class == UsingClass::Enum || I.Name.empty())
    {
        return nullptr;
    }
    for (SymbolID const& id: I.ShadowDeclarations)
    {
        Optional<Symbol const&> const target = corpus_.get(id);
        if (target && target->isRecord() &&
            shouldGenerate(*target, config_))
        {
            return &target->asRecord();
        }
    }
    return nullptr;
}

void
TagfileWriter::
writeUsedRecord(UsingSymbol const& I)
{
    if (RecordSymbol const* const target = usedRecord(I))
    {
        std::string const name =
            corpus_.qualifiedName(I, {.templateArguments = true});
        writeScope(*target, &name);
    }
}

void
TagfileWriter::
writeVariableMember(VariableSymbol const& I)
{
    MRDOCS_ASSERT(!I.Type.valueless_after_move());
    tags_.open("member", {{"kind", "variable"}});
    tags_.write("type", toString(*I.Type));
    tags_.write("name", I.Name);
    auto [anchorFile, anchor] = generateFileAndAnchor(I);
    tags_.write("anchorfile", anchorFile);
    tags_.write("anchor", anchor);
    tags_.write("arglist");
    tags_.close("member");
}


template<class T>
requires std::derived_from<T, Symbol>
std::string
TagfileWriter::
generateFilename(T const& I)
{
    std::string url = urlGenerator_.getURL(I).value_or(std::string());
    // In single page mode, getURL always returns an
    // anchor.
    if (!config_.multipage) {
        // filename is #<anchor>
        if (!url.starts_with('#'))
        {
            return defaultFilename_ + '#' + url;
        }
        return defaultFilename_ + url;
    }
    // In multipage mode, getURL returns a file path
    // starting with a slash, and it may contain an anchor
    if (url.starts_with('/'))
    {
        url.erase(0, 1);
    }
    return url;
}

template<class T>
requires std::derived_from<T, Symbol>
std::pair<std::string, std::string>
TagfileWriter::
generateFileAndAnchor(T const& I)
{
    std::string url = urlGenerator_.getURL(I).value_or(std::string());
    // Make relative to output dir
    if (url.starts_with('/'))
    {
        url.erase(0, 1);
    }
    // In single page mode, getURL always returns an
    // anchor. So the filename is the default and the
    // anchor is the URL.
    if (!config_.multipage) {
        if (url.starts_with('#'))
        {
            url.erase(0, 1);
        }
        return {defaultFilename_, url};
    }
    // In multipage mode, getURL returns a file path
    // starting with a slash, and it may contain an anchor
    auto const pos = url.find('#');
    if (pos == std::string::npos)
    {
        return {url, ""};
    }
    return {url.substr(0, pos), url.substr(pos + 1)};
}

} // mrdocs