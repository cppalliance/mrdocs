//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "HandlebarsURLGenerator.hpp"
#include "VisitorHelpers.hpp"

namespace mrdocs::hbs {

Optional<std::string>
HandlebarsURLGenerator::
getURL(Symbol const& I) const
{
    MRDOCS_CHECK_OR(
        I.Extraction != ExtractionMode::ImplementationDefined, std::nullopt);
    if (Optional<std::string> url = getGeneratedPageURL(I))
    {
        return url;
    }
    if (Optional<std::string> url = corpus_.tagfileURL(I))
    {
        return url;
    }
    if (I.isRecord() && I.asRecord().Template)
    {
        Optional<Symbol const&> const primary =
            corpus_.get(I.asRecord().Template->Primary);
        if (Optional<std::string> url = primary
                ? corpus_.tagfileURL(*primary) : std::nullopt)
        {
            return url;
        }
    }
    // A namespace is not in the loop, since the page of a namespace says
    // nothing about a class that the tagfile does not list
    for (Optional<Symbol const&> scope = corpus_.get(I.Parent);
         scope && (scope->isRecord() || scope->isEnum());
         scope = corpus_.get(scope->Parent))
    {
        if (Optional<std::string> url = corpus_.tagfileURL(*scope))
        {
            return url;
        }
    }
    return std::nullopt;
}

Optional<std::string>
HandlebarsURLGenerator::
getGeneratedPageURL(Symbol const& I) const
{
    MRDOCS_CHECK_OR(
        I.Extraction != ExtractionMode::ImplementationDefined, std::nullopt);
    if (shouldGenerate(I, config_))
    {
        return getCanonicalURL(I);
    }
    if (I.isEnumConstant())
    {
        // The page of an enum lists its enumerators
        Optional<Symbol const&> const parent = corpus_.get(I.Parent);
        MRDOCS_CHECK_OR(parent, std::nullopt);
        return getGeneratedPageURL(*parent);
    }
    if (Symbol const* const primary = findPrimaryURLInfo(corpus_, config_, I))
    {
        MRDOCS_ASSERT(shouldGenerate(*primary, config_));
        return getCanonicalURL(*primary);
    }
    Symbol const* const found = findEnclosingURLInfo(
        corpus_, config_, I,
        [this](Symbol const& instantiation)
        {
            return corpus_.getTemplate(instantiation);
        });
    MRDOCS_CHECK_OR(found, std::nullopt);
    MRDOCS_ASSERT(shouldGenerate(*found, config_));
    // The page of the class around the symbol does not document it
    MRDOCS_CHECK_OR(isPageOfMember(*found, I), std::nullopt);
    return getCanonicalURL(*found);
}

Optional<std::string>
HandlebarsURLGenerator::
getResolvedURL(Corpus::Resolved const& resolved) const
{
    Optional<Symbol const&> const symbol = resolved.symbol();
    if (resolved.namesTagfileSpecialization())
    {
        if (Optional<std::string> url = resolved.tagfileURL())
        {
            return url;
        }
    }
    else if (symbol && shouldGenerate(*symbol, config_))
    {
        return getCanonicalURL(*symbol);
    }
    else if (resolved.fromTagfile())
    {
        return resolved.tagfileURL();
    }
    MRDOCS_CHECK_OR(symbol, std::nullopt);
    return getURL(*symbol);
}

Optional<std::string>
HandlebarsURLGenerator::
getReferenceURL(
    std::string_view const reference,
    SymbolID const& scope) const
{
    MRDOCS_CHECK_OR(!reference.empty(), std::nullopt);
    Expected<Corpus::Resolved> const res = corpus_.resolve(scope, reference);
    MRDOCS_CHECK_OR(res, std::nullopt);
    return getResolvedURL(*res);
}

namespace {

// Assemble a symbol's qualified legible name, joined with `delim`, from
// the per-symbol unqualified `Anchor` values the AnchorFinalizer stored on
// I and its ancestors. Each ancestor up to (but excluding) the global
// namespace contributes its own anchor: '/' joins them into a multipage
// file path, '-' into a single-page fragment.
void
appendQualifiedAnchor(
    Corpus const& corpus,
    Symbol const& I,
    char const delim,
    std::string& out)
{
    if (I.Parent != SymbolID::invalid && I.Parent != SymbolID::global)
    {
        if (Optional<Symbol const&> parent = corpus.get(I.Parent))
        {
            appendQualifiedAnchor(corpus, *parent, delim, out);
            out.push_back(delim);
        }
    }
    out.append(I.Anchor);
}

// The exact length appendQualifiedAnchor will produce: the same walk,
// summing per-symbol anchor sizes plus one delimiter per join, so a caller
// can reserve the result up front.
std::size_t
qualifiedAnchorLength(Corpus const& corpus, Symbol const& I)
{
    std::size_t len = I.Anchor.size();
    if (I.Parent != SymbolID::invalid && I.Parent != SymbolID::global)
    {
        if (Optional<Symbol const&> parent = corpus.get(I.Parent))
        {
            len += 1 + qualifiedAnchorLength(corpus, *parent);
        }
    }
    return len;
}

} // (anon)

std::string
HandlebarsURLGenerator::
getQualifiedAnchor(Symbol const& I, char const delim) const
{
    // A page-unique reference for the symbol: its qualified legible name,
    // walking the parent chain and joining per-symbol anchors with `delim`.
    // getCanonicalURL uses this with '/' (multipage paths) or '-'
    // (single-page fragments); templates use the '-' form for heading ids.
    // A hashed anchor is already unique on its own, so it stays flat.
    if (!config_.legibleNames)
    {
        return I.Anchor;
    }
    std::string out;
    out.reserve(qualifiedAnchorLength(corpus_, I));
    appendQualifiedAnchor(corpus_, I, delim, out);
    return out;
}

std::string
HandlebarsURLGenerator::
getCanonicalURL(Symbol const& I) const
{
    bool const multipage = config_.multipage;
    std::string const anchor = getQualifiedAnchor(I, multipage ? '/' : '-');
    std::string href;
    href.reserve(1 + anchor.size() + (multipage ? 1 + fileExtension_.size() : 0));
    href += multipage ? '/' : '#';
    href += anchor;
    if (multipage)
    {
        href += '.';
        href += fileExtension_;
    }
    return href;
}

} // mrdocs::hbs
