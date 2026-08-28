//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include "AST/FrontendActionFactory.hpp"
#include "AST/MissingSymbolSink.hpp"
#include "AST/MrDocsFileSystem.hpp"
#include "Metadata/Finalizers/AnchorFinalizer.hpp"
#include "Metadata/Finalizers/BaseMembersFinalizer.hpp"
#include "Metadata/Finalizers/DerivedFinalizer.hpp"
#include "Metadata/Finalizers/DocCommentFinalizer.hpp"
#include "Metadata/Finalizers/FunctionObjectFinalizer.hpp"
#include "Metadata/Finalizers/HiddenFriendsFinalizer.hpp"
#include "Metadata/Finalizers/InlineMembersFinalizer.hpp"
#include "Metadata/Finalizers/NamespacesFinalizer.hpp"
#include "Metadata/Finalizers/OverloadsFinalizer.hpp"
#include "Metadata/Finalizers/SortMembersFinalizer.hpp"
#include "Metadata/Finalizers/SpecializationFinalizer.hpp"
#include "detail/CompilationDatabaseBuilder.hpp"
#include "detail/Corpus/CorpusObject.hpp"
#include "detail/MrDocsCompilationDatabase.hpp"
#include "Support/Debug.hpp"
#include "Support/ExecutionContext.hpp"
#include "Support/ReporterImpl.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/detail/ParseRef.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Chrono.hpp>
#include <mrdocs/Support/Concurrency/ThreadPool.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/ScopeExit.hpp>
#include <mrdocs/Support/TagfileReader.hpp>
#include <algorithm>
#include <chrono>
#include <compare>
#include <optional>
#include <ranges>

namespace mrdocs {

namespace {
// The symbols every configured tagfile documents, in one index.
Expected<detail::TagfileIndex>
loadInputTagfiles(Config const& config, report::Reporter& reporter)
{
    detail::TagfileIndex index;
    for (auto const& [path, baseUrl]: config.inputTagfiles)
    {
        std::string const file = files::makeAbsolute(path, config.configDir());
        std::size_t const known = index.size();
        MRDOCS_TRY(loadTagfile(index, file, baseUrl));
        reporter.debug("  - \"{}\": {} symbols documented elsewhere",
            path, index.size() - known);
    }
    return index;
}

/*  The URL of the first entry a name reaches, qualified by each scope
    from `innermost` outward, and finally on its own.
*/
std::optional<std::string>
findOutward(
    Corpus const& corpus,
    detail::TagfileIndex const& index,
    SymbolID const& innermost,
    std::string_view name)
{
    std::optional<std::string> found;
    Optional<Symbol const&> scope = corpus.get(innermost);
    while (scope && !found)
    {
        std::string candidate = corpus.qualifiedName(*scope);
        if (!candidate.empty())
        {
            candidate += "::";
            candidate += name;
            found = index.find(candidate);
        }
        scope = corpus.get(scope->Parent);
    }
    if (!found)
    {
        found = index.find(name);
    }
    return found;
}

bool
isTransparent(Symbol const& info)
{
    return visit(info, []<typename InfoTy>(
        InfoTy const& I) -> bool
    {
        if constexpr (InfoTy::isNamespace())
        {
            return I.IsInline;
        }
        if constexpr (InfoTy::isEnum())
        {
            return !I.Scoped;
        }
        return false;
    });
}

SymbolID
findFirstParentInfo(Corpus const& corpus, SymbolID const& contextID)
{
    SymbolID currentID = contextID;

    while (true)
    {
        Optional<Symbol const&> const context = corpus.get(currentID);
        MRDOCS_CHECK_OR(context, SymbolID::invalid);
        bool const isParent = visit(*context, []<typename InfoTy>(
            InfoTy const&) -> bool
        {
            return SymbolParent<InfoTy>;
        });
        if (isParent)
        {
            return context->id;
        }
        currentID = context->Parent;
    }
}

/*  Return the address of the symbol with an ID, or null. */
Symbol const*
symbolPtr(Corpus const& corpus, SymbolID const& id)
{
    Optional<Symbol const&> const symbol = corpus.get(id);
    return symbol ? &*symbol : nullptr;
}

bool
qualifiedNameCompare(
    Name const& lhs0,
    Name const& rhs0,
    Symbol const& context,
    Corpus const& corpus)
{
    // Compare each component of the qualified name
    Name const* lhs = &lhs0;
    Name const* rhs = &rhs0;
    while (lhs && rhs)
    {
        if (lhs->Identifier != rhs->Identifier)
        {
            return false;
        }
        lhs = lhs->Prefix ? &**lhs->Prefix : nullptr;
        rhs = rhs->Prefix ? &**rhs->Prefix : nullptr;
    }
    // We consumed all components of both names
    if (!lhs && !rhs)
    {
        return true;
    }
    // One name has more components than the other:
    // these component should match the names from
    // the context. When we doesn't match the context
    // we try again with the parent context.
    Name const* curName0 = lhs ? lhs : rhs;
    Symbol const* curContext0 = &context;
    Name const* curName = curName0;
    Symbol const* curContext = curContext0;
    while (curName && curContext)
    {
        if (curName->Identifier != curContext->Name)
        {
            // The name doesn't match the context name
            // Try again, starting from the parent
            // context.
            curName = curName0;
            curContext0 = curContext0->Parent ? symbolPtr(corpus, curContext->Parent) : nullptr;
            // No parent context to try: return false
            if (!curContext0)
            {
                return false;
            }
            curContext = curContext0;
            continue;
        }
        // Names matches, match next component
        curName = curName->Prefix ? &**curName->Prefix : nullptr;
        curContext = curContext->Parent ? symbolPtr(corpus, curContext->Parent) : nullptr;
    }
    // We should have consumed all components of the name with the context
    return !curName;
}

/* Compare two types for equality for the purposes of overload resolution,
   judging names as a documentation reference would: resolved relative to
   `context`, so an unqualified name written in a comment matches the
   qualified name of the symbol it refers to.
 */
bool
isDecayedEqual(
    Polymorphic<Type> const& lhs,
    Polymorphic<Type> const& rhs,
    Symbol const& context,
    Corpus const& corpus)
{
    return isDecayedEqual(lhs, rhs, [&](Name const& a, Name const& b)
    {
        return qualifiedNameCompare(a, b, context, corpus);
    });
}

bool
isEqual(
    Polymorphic<TArg> const& lhs,
    Polymorphic<TArg> const& rhs,
    Symbol const& context,
    Corpus const& corpus)
{
    return isEqual(lhs, rhs, [&](Name const& a, Name const& b)
    {
        return qualifiedNameCompare(a, b, context, corpus);
    });
}

} // (anon)

namespace {
}

//------------------------------------------------

Expected<Corpus>
Corpus::
build(Config const& config, report::Reporter& reporter)
{
    MRDOCS_TRY(
        detail::MrDocsCompilationDatabase compilations,
        detail::generateCompilationDatabase(config, reporter));
    return build(config, compilations, reporter);
}

//------------------------------------------------

mrdocs::Expected<Corpus>
Corpus::build(
    Config const& config,
    detail::MrDocsCompilationDatabase const& compilations,
    report::Reporter& reporter)
{
    using clock_type = std::chrono::steady_clock;
    auto start_time = clock_type::now();

    // ------------------------------------------
    // Create empty corpus
    // ------------------------------------------
    Corpus corpus;

    // ------------------------------------------
    // Read the tagfiles of other documentation sets
    // ------------------------------------------
    // Before extracting anything: a tagfile that cannot be read should
    // not cost the time a large library takes to extract.
    MRDOCS_TRY(corpus.externalSymbols_, loadInputTagfiles(config, reporter));

    // ------------------------------------------
    // Execution context
    // ------------------------------------------
    // Create an execution context to store the
    // results of the AST traversal.
    // Any new Info objects will be added to the
    // detail::SymbolSet in the execution context.
    ExecutionContext context(config, reporter);

    // Identify if we should use "msvc/clang-cl" or "clang/gcc" format
    // for options.
    bool const is_clang_cl = compilations.isClangCL();

    // ------------------------------------------
    // "Process file" task
    // ------------------------------------------
    auto const processFile = [&](std::string path) {
        // max-errors: skip translation units that have not started once the
        // error budget is full. In-flight TUs still finish; we cannot cancel
        // Clang mid-parse safely.
        if (context.shouldStopExtraction())
        {
            return;
        }
        // Create an `ASTActionFactory` to create multiple
        // `ASTAction`s that extract the AST for each translation unit.
        // Each CompilerInstance is used only once.
        // Per-file sink: no sharing, no races
        MissingSymbolSink sink;
        ASTActionFactory actionFactory(context, config, sink);

        // Retry loop: grow a per-file shim and re-run
        std::size_t prevCount = 0;
        constexpr unsigned kMaxCollectSteps = 1000;
        int rc = 1;

        for (unsigned attempt = 0; attempt <= kMaxCollectSteps; ++attempt)
        {
            // Per-file (per-thread) VFS instance: safe to reuse across retries
            auto FS = createMrDocsFileSystem(config);
            auto* FSConcrete = dynamic_cast<mrdocs::MrDocsFileSystem*>(FS.get());
            MRDOCS_ASSERT(
                FSConcrete
                && "createMrDocsFileSystem must return MrDocsFileSystem");

            // Create a Clang Tool to run the action
            auto PHCCOntainerOps = std::make_shared<clang::PCHContainerOperations>();
            clang::tooling::ClangTool
                Tool(compilations, { path }, std::move(PHCCOntainerOps), FS);
            Tool.setPrintErrorMessage(false);

            // Set the shim for missing symbols
            Tool.clearArgumentsAdjusters();
            if (sink.numSymbols())
            {
                // Build/refresh this TU’s shim and publish it in this VFS
                std::string shimContent = sink.buildShim();
                auto makeShimPathPlatformAbsolute = []()-> std::string
                {
                    llvm::SmallString<260> wd;
                    auto ec = llvm::sys::fs::current_path(wd);
                    (void) ec;
                    // "C:"
                    llvm::SmallString<16> root(llvm::sys::path::root_name(wd));
                    llvm::sys::path::append(
                        root,
                        llvm::sys::path::root_directory(wd)); // "C:/"
                    llvm::SmallString<260> p(root);
                    llvm::sys::path::append(
                        p,
                        "__mrdocs_shims",
                        "virtual_diagnostics_shim.hpp");
                    llvm::sys::path::native(p, llvm::sys::path::Style::posix);
                    return std::string(p.str());
                };

                std::string shimPath = makeShimPathPlatformAbsolute();
                FSConcrete->addVirtualFile(shimPath, shimContent);
                Tool.appendArgumentsAdjuster(
                    clang::tooling::combineAdjusters(
                        clang::tooling::getInsertArgumentAdjuster(
                            is_clang_cl ? "/FI" : "-include"),
                        clang::tooling::getInsertArgumentAdjuster(
                            shimPath.data())));
            }

            // Run the action
            rc = Tool.run(&actionFactory);

            // Check for errors
            std::size_t const curCount = sink.numSymbols();
            MRDOCS_ASSERT(curCount >= prevCount);
            if (rc != 0)
            {
                // Regular failure: break
                break;
            }
            if (curCount == prevCount)
            {
                // Success and no new missing symbols: done
                break;
            }
            // Failure and new symbols: reevaluate TU with new shim
            prevCount = curCount;
        }

        if (rc != 0)
        {
            formatError("Failed to run action on {}", path).throwError();
        }
    };

    // ------------------------------------------
    // Run the process file task on all files
    // ------------------------------------------
    // Traverse the AST for all translation units.
    // This operation happens on a thread pool.
    reporter.info("Extracting declarations");

    // Get a copy of the filename strings
    std::vector<std::string> files = compilations.getAllFiles();
    MRDOCS_CHECK(files, "Compilations database is empty");
    std::vector<Error> errors;

    // Run the action on all files in the database. With max-errors set,
    // processFile skips translation units that have not started once the
    // warning budget is full; units already dispatched still finish.
    if (files.size() == 1)
    {
        try
        {
            processFile(std::move(files.front()));
        }
        catch (Exception const& ex)
        {
            errors.push_back(ex.error());
        }
    }
    else
    {
        ThreadPool threadPool(config.concurrency);
        TaskGroup taskGroup(threadPool);
        std::size_t index = 0;
        for (std::string& file : files)
        {
            taskGroup.async(
                [&, idx = ++index, path = std::move(file)]()
                {
                    reporter.debug("[{}/{}] \"{}\"", idx, files.size(), path);
                    processFile(path);
                });
        }
        errors = taskGroup.wait();
    }
    // Print diagnostics totals
    context.reportEnd(report::Level::info);

    // ------------------------------------------
    // Report warning and error totals
    // ------------------------------------------
    if (!errors.empty())
    {
        Error err(errors);
        if (!config.ignoreFailures)
        {
            return Unexpected(err);
        }
        reporter.warn(
            "Warning: mapping failed because ", err);
    }

    MRDOCS_TRY(auto results, context.results());
    auto undocumented = context.undocumented();
    // Every symbol enters through `Corpus::insert`, and the global
    // namespace, which the set leaves out, replaces the empty one
    corpus.symbols_.reserve(results.size());
    while (!results.empty())
    {
        auto node = results.extract(results.begin());
        Polymorphic<Symbol>& symbol = node.value();
        if (symbol->id == SymbolID::global)
        {
            corpus.modify<NamespaceSymbol>(
                SymbolID::global, [&](NamespaceSymbol& global)
                { global = std::move(symbol->asNamespace()); });
            continue;
        }
        corpus.insert(std::move(symbol));
    }
    corpus.undocumented_ = std::move(undocumented);

    // ------------------------------------------
    // Finalize corpus
    // ------------------------------------------
    corpus.finalize(config, reporter);

    reporter.info(
        "Extracted {} declarations in {}",
        corpus.symbols_.size(),
        formatDuration(clock_type::now() - start_time));
    if (reporter.getMinimumLevel() <= report::Level::info)
    {
        for (ExtractionMode m:
             { ExtractionMode::Regular,
               ExtractionMode::SeeBelow,
               ExtractionMode::ImplementationDefined,
               ExtractionMode::Dependency })
        {
            std::size_t const count = std::ranges::
                count_if(corpus.symbols_, [m](Polymorphic<Symbol> const& info) {
                return info->Extraction == m;
            });
            MRDOCS_CHECK_OR_CONTINUE(count);
            reporter.info(
                "  - {} symbols: {}",
                toString(m),
                count);
        }
    }

    return corpus;
}

auto
Corpus::
begin() const noexcept ->
    iterator
{
    if (symbols_.empty())
    {
        return end();
    }
    return iterator(this, &**symbols_.begin());
}

auto
Corpus::
end() const noexcept ->
    iterator
{
    return iterator();
}

bool
Corpus::
empty() const noexcept
{
    return symbols_.empty();
}

Expected<Symbol const&>
Corpus::
lookup(SymbolID const& context, std::string_view const name) const
{
    return lookupImpl(*this, context, name);
}

Symbol const*
Corpus::iterator::
next() const noexcept
{
    detail::SymbolSet const& symbols = corpus_->symbols_;
    auto const it = val_ == &corpus_->global_
        ? symbols.begin()
        : std::next(symbols.find(val_->id));
    return it != symbols.end() ? &**it : nullptr;
}

auto
Corpus::
find(SymbolID const& id) const noexcept ->
    iterator
{
    if (id == SymbolID::global)
    {
        return iterator(this, &global_);
    }
    auto const it = symbols_.find(id);
    return it != symbols_.end() ? iterator(this, &**it) : end();
}

NamespaceSymbol const&
Corpus::
globalNamespace() const noexcept
{
    return global_;
}

namespace {

// Append the qualified name of a symbol to a text
void
appendQualifiedName(
    Corpus const& corpus,
    Symbol const& I,
    Corpus::QualifiedNameOptions const& options,
    std::string& result)
{
    MRDOCS_CHECK_OR(I.id && I.id != SymbolID::global);
    if (I.Parent && I.Parent != SymbolID::global)
    {
        if (Optional<Symbol const&> const parent = corpus.get(I.Parent))
        {
            appendQualifiedName(corpus, *parent, options, result);
            result += "::";
        }
    }
    if (I.Name.empty())
    {
        result += "<unnamed ";
        result += toString(I.Kind);
        result += ">";
    }
    else if (options.templateArguments)
    {
        result += nameWithTemplateArguments(I);
    }
    else
    {
        result += I.Name;
    }
}

} // (anon)

void
Corpus::
qualifiedName(Symbol const& I, std::string& result) const
{
    result.clear();
    appendQualifiedName(*this, I, {}, result);
}

std::string
Corpus::
qualifiedName(Symbol const& I, QualifiedNameOptions const& options) const
{
    std::string result;
    appendQualifiedName(*this, I, options, result);
    return result;
}

void
Corpus::
qualifiedName(
    Symbol const& I,
    SymbolID const& context,
    std::string& result) const
{
    if (context == SymbolID::global)
    {
        qualifiedName(I, result);
        return;
    }

    result.clear();
    if (!I.id || I.id == SymbolID::global)
    {
        return;
    }

    if (I.Parent &&
        !isOneOf(I.Parent, {SymbolID::global, context}) &&
        I.id != context)
    {
        if (Optional<Symbol const&> const PI = get(I.Parent))
        {
            qualifiedName(*PI, context, result);
            result += "::";
        }
    }

    if (I.id == context)
    {
        return;
    }

    if (I.Parent == SymbolID::global)
    {
        result += "::";
    }
    if (!I.Name.empty())
    {
        result += I.Name;
    }
    else
    {
        result += "<unnamed ";
        result += toString(I.Kind);
        result += ">";
    }
}

void
Corpus::finalize(Config const& config, report::Reporter& reporter)
{
    reporter.info("Finalizing corpus");

    {
        reporter.debug("  - Finalizing namespaces");
        NamespacesFinalizer finalizer(*this, config, reporter);
        finalizer.build();
    }

    {
        reporter.debug("  - Finalizing function objects");
        FunctionObjectFinalizer finalizer(*this, config, reporter);
        finalizer.build();
    }

    if (config.inheritBaseMembers != ConfigSchema::BaseMemberInheritance::Never)
    {
        reporter.debug("  - Finalizing base members");
        BaseMembersFinalizer finalizer(*this, config, reporter);
        finalizer.build();
    }

    if (config.inheritHiddenFriends != ConfigSchema::BaseMemberInheritance::Never)
    {
        reporter.debug("  - Finalizing hidden friends");
        HiddenFriendsFinalizer finalizer(*this, config, reporter);
        finalizer.build();
    }

    if (config.overloads)
    {
        reporter.debug("  - Finalizing overloads");
        OverloadsFinalizer finalizer(*this, config);
        finalizer.build();
    }

    // The members of an inline namespace are copied into the namespace
    // around it once the members are complete, so a copied function is the
    // overload set of the inline namespace, which its own page documents.
    if (config.inlineNamespaceMembers ==
        ConfigSchema::InlineNamespaceMembers::Copy)
    {
        reporter.debug("  - Copying inline namespace members");
        InlineMembersFinalizer finalizer(*this);
        finalizer.build();
    }

    // Add auto relates for member functions
    {
        reporter.debug("  - Finalizing auto-relates");
        DerivedFinalizer finalizer(*this, config);
        finalizer.build();
    }

    // Populate primary -> specialization back-pointers
    // and the deduction-guide lists on deduced records.
    {
        reporter.debug("  - Finalizing specializations");
        SpecializationFinalizer finalizer(*this, config);
        finalizer.build();
    }

    // Sort members: this runs unconditionally because
    // the members of some symbol types are always sorted.
    {
        reporter.debug("  - Finalizing sorted members");
        SortMembersFinalizer finalizer(*this, config);
        finalizer.build();
    }

    // Finalize documentation comments
    {
        reporter.debug("  - Finalizing documentation comments");
        DocCommentFinalizer finalizer(*this, config, reporter);
        finalizer.build();
    }

    // Populate the legible anchor name of every symbol.
    {
        reporter.debug("  - Finalizing symbol anchors");
        AnchorFinalizer finalizer(*this, config);
        finalizer.build();
    }
}

bool
Corpus::
insert(Polymorphic<Symbol> const& symbol)
{
    MRDOCS_CHECK_OR(
        !symbol.valueless_after_move() && !exists(symbol->id),
        false);
    return insert(Polymorphic<Symbol>(symbol));
}

bool
Corpus::
insert(Polymorphic<Symbol>&& symbol)
{
    MRDOCS_CHECK_OR(
        !symbol.valueless_after_move() && !exists(symbol->id),
        false);
    symbols_.insert(std::move(symbol));
    invalidateLookupCache();
    return true;
}

Polymorphic<Symbol>
Corpus::
extract(SymbolID const& id)
{
    auto const it = symbols_.find(id);
    if (it == symbols_.end())
    {
        return nullOf<Polymorphic<Symbol>>();
    }
    auto node = symbols_.extract(it);
    Polymorphic<Symbol> symbol = std::move(node.value());
    invalidateLookupCache();
    return symbol;
}

void
Corpus::
clear()
{
    symbols_.clear();
    global_.Members = NamespaceTranche();
    global_.UsingDirectives.clear();
    global_.doc.reset();
    invalidateLookupCache();
}

bool
Corpus::
modifyGlobalNamespace(std::function<void(NamespaceSymbol&)> const& f)
{
    bool kept = true;
    {
        ScopeExit const putBack([&]
        {
            kept = global_.id == SymbolID::global;
            global_.id = SymbolID::global;
            invalidateLookupCache();
        });
        f(global_);
    }
    return kept;
}

Optional<Symbol const&>
Corpus::
get(
    SymbolID const& id) const noexcept
{
    iterator const it = find(id);
    MRDOCS_CHECK_OR(it != end(), std::nullopt);
    return *it;
}

Expected<Symbol const&>
Corpus::
lookup(SymbolID const& context, std::string_view name)
{
    return lookupImpl(*this, context, name);
}

Expected<std::string>
Corpus::
externalUrl(SymbolID const& context, std::string_view name) const
{
    std::optional<std::string> found;
    if (!externalSymbols_.empty())
    {
        Expected<detail::ParsedRef> const ref =
            parse<detail::ParsedRef>(name);
        if (ref.has_value())
        {
            std::string const key = tagfileKey(*ref);
            found = ref->IsFullyQualified
                ? externalSymbols_.find(key)
                : findOutward(
                    *this,
                    externalSymbols_,
                    findFirstParentInfo(*this, context),
                    key);
        }
    }
    Expected<std::string> result;
    if (found)
    {
        result = *std::move(found);
    }
    else
    {
        result = Unexpected(formatError(
            "No tagfile documents '{}'", name));
    }
    return result;
}

template <class Self>
Expected<Symbol const&>
Corpus::
lookupImpl(Self&& self, SymbolID const& contextId0, std::string_view name)
{
    if (name.starts_with("::"))
    {
        return lookupImpl(self, SymbolID::global, name.substr(2));
    }
    // Skip contexts that can't have members
    SymbolID const contextId = findFirstParentInfo(self, contextId0);
    MRDOCS_CHECK(contextId != SymbolID::invalid, formatError("Failed to find '{}'", contextId0));
    if (auto [info, found] = self.lookupCacheGet(contextId, name);
        found)
    {
        if (!info)
        {
            return Unexpected(formatError(
                "Failed to find '{}' from context '{}'",
                name,
                self.Corpus::qualifiedName(*self.get(contextId))));
        }
        return *info;
    }
    auto const expRef = parse<detail::ParsedRef>(name);
    if (!expRef)
    {
        return Unexpected(formatError("Failed to parse '{}'\n     {}", name, expRef.error().reason()));
    }
    detail::ParsedRef const& ref = *std::move(expRef);
    Symbol const* res = lookupImpl(self, contextId, ref, name, false);
    if (!res)
    {
        Optional<Symbol const&> const contextPtr = self.get(contextId);
        if (!contextPtr)
        {
            return Unexpected(formatError("Failed to find '{}'", contextId));
        }
        return Unexpected(formatError(
            "Failed to find '{}' from context '{}'",
            name,
            self.Corpus::qualifiedName(*contextPtr)));
    }
    return *res;
}

template <class Self>
Symbol const*
Corpus::
lookupImpl(
    Self&& self,
    SymbolID const& contextId,
    detail::ParsedRef const& ref,
    std::string_view name,
    bool const cache)
{
    if (cache)
    {
        if (auto [info, found] = self.lookupCacheGet(contextId, name); found)
        {
            return info;
        }
    }

    Symbol const* contextPtr = symbolPtr(self, contextId);
    MRDOCS_CHECK_OR(contextPtr, nullptr);

    // Check the current contextId
    Symbol const* curContext = contextPtr;
    for (std::size_t i = 0; i < ref.Components.size(); ++i)
    {
        detail::ParsedRefComponent const& component = ref.Components[i];
        bool const isLast = i == ref.Components.size() - 1;
        curContext = self.lookupImpl(curContext->id, component, ref, isLast);
        if (!curContext)
        {
            break;
        }
    }
    if (curContext)
    {
        self.lookupCacheSet(contextId, name, curContext);
        return curContext;
    }

    // Fallback to parent contextId
    Symbol const& contextInfo = *contextPtr;
    Symbol const* res = lookupImpl(self, contextInfo.Parent, ref, name, true);
    self.lookupCacheSet(contextId, name, res);
    return res;
}

Symbol const*
Corpus::
lookupImpl(
    SymbolID const& contextId,
    detail::ParsedRefComponent const& component,
    detail::ParsedRef const& ref,
    bool const checkParameters) const
{
    // 1. Find context
    Symbol const* contextPtr = symbolPtr(*this, contextId);
    MRDOCS_CHECK_OR(contextPtr, nullptr);

    // If context is a typedef, lookup in the resolved type
    if (auto* TI = contextPtr->asTypedefPtr())
    {
        MRDOCS_CHECK_OR(TI->Type, nullptr);
        MRDOCS_ASSERT(!TI->Type.valueless_after_move());
        SymbolID resolvedSymbolID = (*TI->Type).namedSymbol();
        contextPtr = symbolPtr(*this, resolvedSymbolID);
        MRDOCS_CHECK_OR(contextPtr, nullptr);
    }
    Symbol const& context = *contextPtr;

    // 2. Get a list of members
    llvm::SmallVector<SymbolID, 128> memberIDs;
    auto pushAllMembersOf = [&](Symbol const& I)
    {
        visit(I, [&]<typename CInfoTy>(CInfoTy const& C) -> Symbol const*
        {
            if constexpr (SymbolParent<CInfoTy>)
            {
                for (SymbolID const& MId : allMembers(C))
                {
                    memberIDs.push_back(MId);
                }
            }
            return nullptr;
        });
    };
    pushAllMembersOf(context);
    MRDOCS_CHECK_OR(!memberIDs.empty(), nullptr);

    // If a member is overloads, we also push the specific overloads
    std::size_t const rootMembersSize = memberIDs.size();
    for (std::size_t i = 0; i < rootMembersSize; ++i)
    {
        SymbolID const& id = memberIDs[i];
        Optional<Symbol const&> const I = get(id);
        MRDOCS_CHECK_OR_CONTINUE(I);
        MRDOCS_CHECK_OR_CONTINUE(I->isOverloads());
        pushAllMembersOf(*I);
    }

    // 3. Find the member that matches the component
    enum class MatchLevel {
        None,
        Name,
        TemplateArgsSize,
        TemplateArgs,
        FunctionParametersSize,
        FunctionParametersSizeAndDocumented,
        FunctionParameters,
        Qualifiers,
        NoExceptDefinition,
        NoExceptKind,
        NoExceptOperand
    };
    auto const highestMatchLevel =
        !checkParameters || !ref.HasFunctionParameters ?
            MatchLevel::TemplateArgs :
            MatchLevel::Qualifiers;
    auto matchLevel = MatchLevel::None;
    Symbol const* res = nullptr;
    for (SymbolID const& memberID : memberIDs)
    {
        Optional<Symbol const&> const memberPtr = get(memberID);
        MRDOCS_CHECK_OR_CONTINUE(memberPtr);
        Symbol const& member = *memberPtr;
        MatchLevel const memberMatchLevel =
            visit(member, [&]<typename MInfoTy>(MInfoTy const& M)
                -> MatchLevel
        {
            auto matchRes = MatchLevel::None;

            // Name match
            if constexpr (
                std::same_as<MInfoTy, FunctionSymbol> ||
                std::same_as<MInfoTy, OverloadsSymbol>)
            {
                if (component.isOperator())
                {
                    MRDOCS_CHECK_OR(M.OverloadedOperator == component.Operator, matchRes);
                }
                else if (component.isConversion())
                {
                    MRDOCS_CHECK_OR(M.FuncClass == FunctionClass::Conversion, matchRes);
                    MRDOCS_CHECK_OR(component.ConversionType == M.ReturnType, matchRes);
                }
                else
                {
                    MRDOCS_CHECK_OR(member.Name == component.Name, matchRes);
                }
            }
            else
            {
                MRDOCS_CHECK_OR(member.Name == component.Name, matchRes);
            }
            matchRes = MatchLevel::Name;

            // Template arguments size match
            TemplateInfo const* templateInfo = [&]() -> TemplateInfo const* {
                if constexpr (requires { M.Template; })
                {
                    Optional<TemplateInfo> const& OTI = M.Template;
                    MRDOCS_CHECK_OR(OTI, nullptr);
                    TemplateInfo const& TI = *OTI;
                    return &TI;
                }
                else
                {
                    return nullptr;
                }
            }();
            if (!templateInfo)
            {
                MRDOCS_CHECK_OR(!component.HasTemplateArguments, matchRes);
            }
            else
            {
                MRDOCS_CHECK_OR(templateInfo->Args.size() == component.TemplateArguments.size(), matchRes);
            }
            matchRes = MatchLevel::TemplateArgsSize;

            if (templateInfo)
            {
                for (std::size_t i = 0; i < templateInfo->Args.size(); ++i)
                {
                    auto& lhsType = templateInfo->Args[i];
                    auto& rhsType  = component.TemplateArguments[i];
                    MRDOCS_CHECK_OR(isEqual(lhsType, rhsType, context, *this), matchRes);
                }
            }
            matchRes = MatchLevel::TemplateArgs;

            // Function parameters size match
            MRDOCS_CHECK_OR(checkParameters && ref.HasFunctionParameters, matchRes);
            MRDOCS_CHECK_OR(MInfoTy::isFunction(), matchRes);
            auto const& F = M.asFunction();
            MRDOCS_CHECK_OR(F.Params.size() == ref.FunctionParameters.size(), matchRes);
            matchRes = MatchLevel::FunctionParametersSize;

            // Function parameters size and documented match
            // This is an intermediary level because among choices that
            // doesn't exactly match the function parameters, we prefer
            // the one that is documented as the most "natural" choice.
            if (F.doc)
            {
                matchRes = MatchLevel::FunctionParametersSizeAndDocumented;
            }

            // Function parameters match
            MRDOCS_CHECK_OR(F.IsExplicitObjectMemberFunction == ref.IsExplicitObjectMemberFunction, matchRes);
            for (std::size_t i = 0; i < F.Params.size(); ++i)
            {
                Polymorphic<Type> const& lhsType = F.Params[i].Type;
                MRDOCS_ASSERT(!lhsType.valueless_after_move());
                auto& rhsType  = ref.FunctionParameters[i];
                MRDOCS_CHECK_OR(isDecayedEqual(lhsType, rhsType, context, *this), matchRes);
            }
            MRDOCS_CHECK_OR(F.IsVariadic == ref.IsVariadic, matchRes);
            matchRes = MatchLevel::FunctionParameters;

            // Qualifiers match
            MRDOCS_CHECK_OR(F.RefQualifier == ref.Kind, matchRes);
            MRDOCS_CHECK_OR(F.IsConst == ref.IsConst, matchRes);
            MRDOCS_CHECK_OR(F.IsVolatile == ref.IsVolatile, matchRes);
            matchRes = MatchLevel::Qualifiers;

            // Noexcept match
            MRDOCS_CHECK_OR(F.Noexcept.Implicit == ref.ExceptionSpec.Implicit, matchRes);
            matchRes = MatchLevel::NoExceptDefinition;
            MRDOCS_CHECK_OR(F.Noexcept.Kind == ref.ExceptionSpec.Kind, matchRes);
            matchRes = MatchLevel::NoExceptKind;
            MRDOCS_CHECK_OR(F.Noexcept.Operand == ref.ExceptionSpec.Operand, matchRes);
            matchRes = MatchLevel::NoExceptOperand;
            return matchRes;
        });
        // Of two members that match equally well, the one that the context
        // declares goes before one that it lists from another scope, such as
        // a member copied from an inline namespace
        bool const declaredHere = member.Parent == context.id;
        bool const betterScope =
            res && declaredHere && res->Parent != context.id;
        if (memberMatchLevel > matchLevel ||
            (memberMatchLevel == matchLevel && betterScope))
        {
            res = &member;
            matchLevel = memberMatchLevel;
            // Early exit if the match level is the highest possible
            // for the component and the parsed reference
            if (declaredHere && matchLevel >= highestMatchLevel)
            {
                break;
            }
        }
    }

    // If we found a match, return it
    if (matchLevel != MatchLevel::None)
    {
        return res;
    }

    // Else, fallback to transparent contexts
    for (SymbolID const& memberID : memberIDs)
    {
        Optional<Symbol const&> const memberPtr = get(memberID);
        MRDOCS_CHECK_OR_CONTINUE(memberPtr);
        Symbol const& member = *memberPtr;
        MRDOCS_CHECK_OR_CONTINUE(isTransparent(member));
        if (Symbol const* r = lookupImpl(member.id, component, ref, checkParameters))
        {
            return r;
        }
    }

    // If we didn't find a match, return nullptr
    return nullptr;
}

std::pair<Symbol const*, bool>
Corpus::
lookupCacheGet(
    SymbolID const& context,
    std::string_view name) const
{
    auto contextTableIt = lookupCache_.find(context);
    if (contextTableIt == lookupCache_.end())
    {
        return { nullptr, false };
    }
    auto const& contextTable = contextTableIt->second;
    auto const lookupResIt = contextTable.find(name);
    if (lookupResIt == contextTable.end())
    {
        return { nullptr, false };
    }
    return { lookupResIt->second, true };
}

void
Corpus::
lookupCacheSet(
    SymbolID const& contextId,
    std::string_view name,
    Symbol const* info)
{
    lookupCache_[contextId][std::string(name)] = info;
}

void
Corpus::
invalidateLookupCache() noexcept
{
    lookupCache_.clear();
}

void
tag_invoke(dom::ValueFromTag, dom::Value& corpusObject, Corpus& corpus)
{
    corpusObject = detail::makeCorpusObject(corpus);
}

void
tag_invoke(dom::ValueFromTag, dom::Value& corpusObject, Corpus const& corpus)
{
    corpusObject = detail::makeCorpusObject(corpus);
}

} // mrdocs
