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

#include "FunctionObjectFinalizer.hpp"
#include <mrdocs/Metadata/DocComment.hpp>
#include <mrdocs/Metadata/Specifiers/OperatorKind.hpp>
#include <mrdocs/Metadata/Symbol/Function.hpp>
#include <mrdocs/Metadata/Symbol/FunctionClass.hpp>
#include <mrdocs/Metadata/Symbol/Namespace.hpp>
#include <mrdocs/Metadata/Symbol/Param.hpp>
#include <mrdocs/Metadata/Symbol/Record.hpp>
#include <mrdocs/Metadata/Symbol/RecordTranche.hpp>
#include <mrdocs/Metadata/Symbol/SymbolBase.hpp>
#include <mrdocs/Metadata/Symbol/Variable.hpp>
#include <mrdocs/Support/Error/Assert.hpp>
#include <mrdocs/Support/Reporter.hpp>
#include <algorithm>
#include <format>

namespace mrdocs {

namespace {

// Reset the CXXMethodDecl-specific fields that do not apply
// to a free function synthesized from an operator() overload.
void
clearMethodQualifiers(FunctionSymbol& F)
{
    F.FuncClass                     = FunctionClass::Normal;
    F.OverloadedOperator            = OperatorKind::None;
    F.IsRecordMethod                = false;
    F.IsConst                       = false;
    F.IsVolatile                    = false;
    F.IsVirtual                     = false;
    F.IsVirtualAsWritten            = false;
    F.IsPure                        = false;
    F.IsFinal                       = false;
    F.RefQualifier                  = ReferenceKind::None;
    F.HasOverrideAttr               = false;
    F.IsExplicitObjectMemberFunction = false;
    F.Explicit                      = {};
}

} // anonymous namespace

bool
FunctionObjectFinalizer::
isEnclosingScope(
    SymbolID ancestor,
    SymbolID descendant) const
{
    // Walk from descendant upward through the parent chain.
    // Return true if ancestor appears anywhere in that chain.
    SymbolID cur = descendant;
    while (cur)
    {
        if (cur == ancestor)
        {
            return true;
        }
        Optional<Symbol const&> sym = corpus_.get(cur);
        if (!sym)
        {
            break;
        }
        cur = sym->Parent;
    }
    return false;
}

bool
FunctionObjectFinalizer::
isFunctionObjectType(
    RecordSymbol const& R,
    bool allowTemplates) const
{
    // A function object type is a record whose only public
    // non-special members are operator() overloads.
    // Class templates are excluded unless allowTemplates is
    // true, which prevents false positives from types like
    // std::hash<T> that match the heuristic but are not
    // function objects. The caller passes allowTemplates=true
    // when the type lives in a scope enclosed by the
    // variable's parent (e.g. a ::detail sub-namespace).
    if (R.Template && !allowTemplates)
    {
        return false;
    }

    // Iterate every public member. Skip special member functions
    // (C++ standard, [special]) and accept operator() overloads;
    // reject anything else.
    bool hasCallOperator = false;
    for (SymbolID const& mid : allMembers(R.Interface.Public))
    {
        Optional<Symbol const&> sym = corpus_.get(mid);
        MRDOCS_CHECK_OR(sym, false);

        auto const* func = sym->asFunctionPtr();
        if (!func)
        {
            // Non-function member.
            return false;
        }

        if (!isSpecialMemberFunction(*func))
        {
            if (func->OverloadedOperator != OperatorKind::Call)
            {
                return false;
            }
            hasCallOperator = true;
        }
    }
    return hasCallOperator;
}

std::vector<SymbolID>
FunctionObjectFinalizer::
findCallOperatorOverloads(RecordSymbol const& R) const
{
    std::vector<SymbolID> result;
    for (SymbolID const& fid : R.Interface.Public.Functions)
    {
        Optional<Symbol const&> sym = corpus_.get(fid);
        MRDOCS_CHECK_OR_CONTINUE(sym);
        auto const* func = sym->asFunctionPtr();
        MRDOCS_CHECK_OR_CONTINUE(func);
        if (func->OverloadedOperator == OperatorKind::Call)
        {
            result.push_back(fid);
        }
    }
    return result;
}

void
FunctionObjectFinalizer::
warnNoEffect(
    VariableSymbol const& V,
    std::string_view const reason) const
{
    auto loc = getPrimaryLocation(V);
    reporter_.warn(
        "{}:{}:{}: '{}': @functionobject/@functor command has no effect: {}",
        loc ? loc->SourcePath : "<unknown>",
        loc ? loc->LineNumber : 0,
        loc ? loc->ColumnNumber : 0,
        V.Name,
        reason);
}

void
FunctionObjectFinalizer::
markImplementationDefined(RecordSymbol const& R)
{
    SymbolID const id = R.id;
    corpus_.modify(id, [](Symbol& record) {
        record.Extraction = ExtractionMode::ImplementationDefined;
    });
    RecordSymbol const& record = *corpus_.get<RecordSymbol>(id);
    for (SymbolID const& childId : allMembers(record.Interface))
    {
        bool const found = corpus_.modify(childId, [](Symbol& child) {
            child.Extraction = ExtractionMode::ImplementationDefined;
        });
        MRDOCS_CHECK_OR_CONTINUE(found);
        if (Optional<RecordSymbol const&> nested = corpus_.get<RecordSymbol>(childId))
        {
            markImplementationDefined(*nested);
        }
    }
}

bool
FunctionObjectFinalizer::
processVariable(
    VariableSymbol const& V,
    std::vector<SymbolID>& sourceList,
    std::vector<SymbolID>& targetList)
{
    // Resolve the variable's type to a record.
    bool const variableMarked = V.doc && V.doc->IsFunctionObject;
    SymbolID const recordId =
        !V.Type.valueless_after_move() && (*V.Type).isNamed()
            ? (*V.Type).namedSymbol()
            : SymbolID::invalid;
    Optional<RecordSymbol const&> record =
        recordId ? corpus_.get<RecordSymbol>(recordId) : std::nullopt;
    if (!record)
    {
        if (variableMarked)
        {
            warnNoEffect(V, "its declared type does not name a class directly");
        }
        return false;
    }

    // Check if it qualifies: auto-detection or explicit
    // @functionobject doc command.
    //
    // Allow class templates when the function object type lives in
    // a scope enclosed by (or equal to) the variable's parent. This
    // catches patterns like detail::hash_fn<T> with hash in the outer
    // namespace, while excluding unrelated types like std::hash<T>.
    // Same-parent is always valid (even at global scope). The ancestor
    // walk is only used when V.Parent is not the global namespace,
    // because global is the root of every parent chain and would
    // match everything.
    bool const sameParent = record->Parent == V.Parent;
    bool const ancestorScope =
        V.Parent != SymbolID::global &&
        isEnclosingScope(V.Parent, record->Parent);
    bool const enclosed = sameParent || ancestorScope;
    bool const autoDetect =
        config_.autoFunctionObjects &&
        isFunctionObjectType(*record, /*allowTemplates=*/enclosed);
    bool const docMarked =
        variableMarked ||
        (record->doc && record->doc->IsFunctionObject);
    if (!autoDetect && !docMarked)
    {
        return false;
    }

    // Find operator() overloads.
    std::vector<SymbolID> callOverloads = findCallOperatorOverloads(*record);
    if (callOverloads.empty())
    {
        if (docMarked)
        {
            // A record extracted as a dependency lists no members, so
            // nothing is known about its call operators
            warnNoEffect(V, record->Extraction == ExtractionMode::Dependency
                ? "its type is not extracted"
                : "its type has no operator() overloads");
        }
        return false;
    }

    // For each operator() overload, create a synthetic
    // FunctionSymbol named after the variable. The OverloadsFinalizer
    // (which runs later) will naturally group same-named functions
    // into an OverloadsSymbol when there are multiple overloads.
    markImplementationDefined(*record);
    for (SymbolID const& oid : callOverloads)
    {
        Optional<Symbol const&> origSym = corpus_.get(oid);
        MRDOCS_CHECK_OR_CONTINUE(origSym);
        auto const* original = origSym->asFunctionPtr();
        MRDOCS_CHECK_OR_CONTINUE(original);

        // Copy the entire operator() signature, then override
        // identity and strip method-specific qualifiers.
        Polymorphic<Symbol> held(std::in_place_type<FunctionSymbol>, *original);
        FunctionSymbol& synth = cast<FunctionSymbol>(held);
        synth.id = SymbolID::createFromString(
            std::format("{}-funobj-{}",
                toBase16Str(V.id), toBase16Str(oid)));
        synth.Name       = V.Name;
        synth.Parent     = V.Parent;
        synth.Access     = V.Access;
        synth.Extraction = ExtractionMode::Regular;
        clearMethodQualifiers(synth);

        // Template: use the variable's template info when the
        // variable is a variable template.
        if (V.Template)
        {
            synth.Template = V.Template;
        }

        // Back-reference to the implementation type.
        synth.FunctionObjectImpl = recordId;

        // Documentation: prefer the operator()'s doc (which has
        // param/return details); fall back to the variable's doc.
        if (!synth.doc && V.doc)
        {
            synth.doc = V.doc;
        }

        targetList.push_back(synth.id);
        corpus_.insert(std::move(held));
    }

    // Remove the variable from its parent's member list and
    // mark it implementation-defined.
    SymbolID const variableId = V.id;
    corpus_.modify<VariableSymbol>(variableId, [](VariableSymbol& variable) {
        variable.Extraction = ExtractionMode::ImplementationDefined;
    });
    auto it = std::ranges::find(sourceList, variableId);
    if (it != sourceList.end())
    {
        sourceList.erase(it);
    }

    return true;
}

void
FunctionObjectFinalizer::
processNamespace(NamespaceSymbol const& NS)
{
    // Process variables in this namespace. The member lists are changed in
    // copies, since processVariable() reads the corpus, and the copies
    // then replace the lists of the namespace.
    SymbolID const id = NS.id;
    std::vector<SymbolID> const varIds = NS.Members.Variables;
    std::vector<SymbolID> variables = NS.Members.Variables;
    std::vector<SymbolID> functions = NS.Members.Functions;
    bool changed = false;
    for (SymbolID const& vid : varIds)
    {
        Optional<VariableSymbol const&> var = corpus_.get<VariableSymbol>(vid);
        MRDOCS_CHECK_OR_CONTINUE(var);
        changed |= processVariable(*var, variables, functions);
    }
    if (changed)
    {
        corpus_.modify<NamespaceSymbol>(id, [&](NamespaceSymbol& N) {
            N.Members.Variables = std::move(variables);
            N.Members.Functions = std::move(functions);
        });
    }

    NamespaceSymbol const& N = *corpus_.get<NamespaceSymbol>(id);

    // Recurse into sub-namespaces.
    for (SymbolID const& nsId : N.Members.Namespaces)
    {
        Optional<NamespaceSymbol const&> childNS = corpus_.get<NamespaceSymbol>(nsId);
        MRDOCS_CHECK_OR_CONTINUE(childNS);
        processNamespace(*childNS);
    }

    // Recurse into records.
    for (SymbolID const& recId : N.Members.Records)
    {
        Optional<RecordSymbol const&> childRec = corpus_.get<RecordSymbol>(recId);
        MRDOCS_CHECK_OR_CONTINUE(childRec);
        processRecord(*childRec);
    }
}

void
FunctionObjectFinalizer::
processRecord(RecordSymbol const& R)
{
    // Process static variables in each access tranche. The tranches are
    // changed in a copy, since processVariable() reads the corpus, and the
    // copy then replaces the members of the record.
    SymbolID const id = R.id;
    RecordInterface interface = R.Interface;
    RecordTranche* tranches[] = {
        &interface.Public,
        &interface.Protected,
        &interface.Private,
    };

    bool changed = false;
    for (RecordTranche* tranche : tranches)
    {
        // A non-static data member is never a function object
        for (SymbolID const& vid : tranche->Variables)
        {
            Optional<VariableSymbol const&> var = corpus_.get<VariableSymbol>(vid);
            MRDOCS_CHECK_OR_CONTINUE(var);
            if (var->doc && var->doc->IsFunctionObject)
            {
                warnNoEffect(*var, "it is a non-static data member");
            }
        }

        auto const staticVarIds = tranche->StaticVariables;
        for (SymbolID const& vid : staticVarIds)
        {
            Optional<VariableSymbol const&> var = corpus_.get<VariableSymbol>(vid);
            MRDOCS_CHECK_OR_CONTINUE(var);
            changed |= processVariable(
                *var,
                tranche->StaticVariables,
                tranche->StaticFunctions);
        }
    }
    if (changed)
    {
        corpus_.modify<RecordSymbol>(id, [&](RecordSymbol& record) {
            record.Interface = std::move(interface);
        });
    }

    // Recurse into nested records.
    RecordSymbol const& record = *corpus_.get<RecordSymbol>(id);
    for (RecordTranche const* tranche : {
             &record.Interface.Public,
             &record.Interface.Protected,
             &record.Interface.Private })
    {
        for (SymbolID const& recId : tranche->Records)
        {
            Optional<RecordSymbol const&> childRec = corpus_.get<RecordSymbol>(recId);
            MRDOCS_CHECK_OR_CONTINUE(childRec);
            processRecord(*childRec);
        }
    }
}

void
FunctionObjectFinalizer::
build()
{
    Optional<Symbol const&> globalPtr = corpus_.get(SymbolID::global);
    MRDOCS_CHECK_OR(globalPtr);
    MRDOCS_ASSERT(globalPtr->isNamespace());
    processNamespace(globalPtr->asNamespace());
}

} // mrdocs
