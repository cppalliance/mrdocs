//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2025 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Config.hpp>
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/DescribedToDom.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <compare>
#include <string>
#include <tuple>

namespace mrdocs {

namespace {

// The class of a function or of an overload set, such as a constructor
Optional<FunctionClass>
functionClassOf(Symbol const& symbol)
{
    return visit(symbol, []<class T>(T const& I) -> Optional<FunctionClass>
    {
        if constexpr (requires { I.FuncClass; })
        {
            return I.FuncClass;
        }
        return std::nullopt;
    });
}

// The operator of a function or of an overload set
Optional<OperatorKind>
operatorOf(Symbol const& symbol)
{
    return visit(symbol, []<class T>(T const& I) -> Optional<OperatorKind>
    {
        if constexpr (requires { I.OverloadedOperator; })
        {
            return I.OverloadedOperator;
        }
        return std::nullopt;
    });
}

// Whether `sort-members-relational-last` puts the operator last
bool
isListedAsRelational(OperatorKind const kind)
{
    switch (kind)
    {
    case OperatorKind::Exclaim:
    case OperatorKind::EqualEqual:
    case OperatorKind::ExclaimEqual:
    case OperatorKind::Less:
    case OperatorKind::Greater:
    case OperatorKind::LessEqual:
    case OperatorKind::GreaterEqual:
    case OperatorKind::Spaceship:
    case OperatorKind::LessLess:
        return true;
    default:
        return false;
    }
}

/*  Order two symbols of one kind that can be a template.

    It applies the criteria of `compareForListing` that follow the kind.
*/
template <class T>
std::strong_ordering
compareTemplatable(T const& a, T const& b)
{
    if (auto const cmp = a.Name <=> b.Name; !std::is_eq(cmp))
    {
        return cmp;
    }
    if constexpr (T::isGuide())
    {
        // What a guide deduces decides before anything it takes, since
        // that is what a list of guides shows of them.
        if (auto const cmp = a.Deduced <=> b.Deduced; !std::is_eq(cmp))
        {
            return cmp;
        }
    }
    if constexpr (requires { a.Params; })
    {
        if (auto const cmp = a.Params.size() <=> b.Params.size();
            !std::is_eq(cmp))
        {
            return cmp;
        }
    }
    if (auto const cmp = a.Template.has_value() <=> b.Template.has_value();
        !std::is_eq(cmp))
    {
        return cmp;
    }
    if (a.Template)
    {
        if (auto const cmp =
                a.Template->Args.size() <=> b.Template->Args.size();
            !std::is_eq(cmp))
        {
            return cmp;
        }
        if (auto const cmp =
                a.Template->Params.size() <=> b.Template->Params.size();
            !std::is_eq(cmp))
        {
            return cmp;
        }
    }
    if constexpr (requires { a.Params; })
    {
        if (auto const cmp = a.Params <=> b.Params; !std::is_eq(cmp))
        {
            return cmp;
        }
    }
    if (a.Template)
    {
        if (auto const cmp = a.Template->Args <=> b.Template->Args;
            !std::is_eq(cmp))
        {
            return cmp;
        }
        if (auto const cmp = a.Template->Params <=> b.Template->Params;
            !std::is_eq(cmp))
        {
            return cmp;
        }
    }
    return compareMembers<Symbol>(a, b);
}

} // (anon)

std::string
nameWithTemplateArguments(Symbol const& symbol)
{
    std::string result = symbol.Name;
    visit(symbol, [&](auto const& object)
    {
        if constexpr (requires { object.Template; })
        {
            // An explicit specialization with no arguments, `list<>`, has the
            // brackets as well, which tell it from the primary template
            if (object.Template &&
                (!object.Template->Args.empty() ||
                 object.Template->Params.empty()))
            {
                result += '<';
                bool first = true;
                for (Polymorphic<TArg> const& arg : object.Template->Args)
                {
                    result += first ? "" : ", ";
                    result += toString(*arg);
                    first = false;
                }
                result += '>';
            }
        }
    });
    return result;
}

std::strong_ordering
compareForListing(Symbol const& a, Symbol const& b)
{
    if (a.Kind != b.Kind)
    {
        return a.Kind <=> b.Kind;
    }
    return visit(a, [&]<class T>(T const& concrete) -> std::strong_ordering
    {
        auto const& other = static_cast<T const&>(b);
        if constexpr (requires { concrete.Template; })
        {
            return compareTemplatable(concrete, other);
        }
        else
        {
            return concrete <=> other;
        }
    });
}

std::strong_ordering
compareForListing(
    Symbol const& a,
    Symbol const& b,
    Config const& config,
    Corpus const& corpus)
{
    Optional<FunctionClass> const aClass = functionClassOf(a);
    Optional<FunctionClass> const bClass = functionClassOf(b);
    Optional<OperatorKind> const aOp = operatorOf(a);
    Optional<OperatorKind> const bOp = operatorOf(b);
    // `false` is less than `true`, so the symbol in the group goes last
    // here, and the sides are swapped for a group that goes first
    if (config.sortMembersCtors1St)
    {
        auto const cmp =
            (bClass == FunctionClass::Constructor) <=>
            (aClass == FunctionClass::Constructor);
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }
    if (config.sortMembersDtors1St)
    {
        auto const cmp =
            (bClass == FunctionClass::Destructor) <=>
            (aClass == FunctionClass::Destructor);
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }
    if (config.sortMembersAssignment1St)
    {
        auto const cmp =
            (bOp == OperatorKind::Equal) <=> (aOp == OperatorKind::Equal);
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }
    if (config.sortMembersRelationalLast)
    {
        bool const aIsRelational = aOp && isListedAsRelational(*aOp);
        bool const bIsRelational = bOp && isListedAsRelational(*bOp);
        auto const cmp = aIsRelational <=> bIsRelational;
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
        // The overloads of one operator are ordered as any other overloads
        if (aIsRelational && *aOp != *bOp)
        {
            return *aOp <=> *bOp;
        }
    }
    if (config.sortMembersConversionLast)
    {
        auto const cmp =
            (aClass == FunctionClass::Conversion) <=>
            (bClass == FunctionClass::Conversion);
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }

    auto const isRecordMember = [&](Symbol const& symbol)
    {
        Optional<Symbol const&> const parent = corpus.get(symbol.Parent);
        return parent && parent->isRecord();
    };
    bool const inRecord = isRecordMember(a);
    if (config.sortMembersBy != config.sortNamespaceMembersBy)
    {
        // Each of the two options orders one of the groups
        auto const cmp = inRecord <=> isRecordMember(b);
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }
    auto const criterion = inRecord
        ? config.sortMembersBy
        : config.sortNamespaceMembersBy;
    if (criterion == ConfigSchema::SortSymbolBy::Name)
    {
        auto const cmp = a.Name <=> b.Name;
        MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
    }
    else
    {
        MRDOCS_ASSERT(criterion == ConfigSchema::SortSymbolBy::Location);
        Optional<Location> const aLoc = getPrimaryLocation(a);
        Optional<Location> const bLoc = getPrimaryLocation(b);
        // A symbol without a location goes last
        auto const missing = !aLoc <=> !bLoc;
        MRDOCS_CHECK_OR(std::is_eq(missing), missing);
        if (aLoc)
        {
            auto const position = [](Location const& loc)
            {
                return std::tie(
                    loc.ShortPath, loc.LineNumber, loc.ColumnNumber);
            };
            auto const cmp = position(*aLoc) <=> position(*bLoc);
            MRDOCS_CHECK_OR(std::is_eq(cmp), cmp);
        }
    }
    return compareForListing(a, b);
}

bool
shouldGenerate(Symbol const& I, Config const& config)
{
    MRDOCS_CHECK_OR(mightGenerate(I), false);
    if (I.isEnumConstant() && !config.showEnumConstants)
    {
        return false;
    }
    if (!config.showNamespaces && I.isNamespace())
    {
        return false;
    }
    return true;
}

void
tag_invoke(dom::ValueFromTag, dom::Value& symbolObject, Symbol const& symbol)
{
    symbolObject = describedToDom(symbol);
}

} // mrdocs
