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
#include "detail/Corpus/CorpusLookupOperations.hpp"
#include "detail/Corpus/CorpusObject.hpp"
#include "detail/Corpus/Lookup.hpp"
#include "detail/Corpus/UnionLookupOperations.hpp"
#include "detail/MrDocsCompilationDatabase.hpp"
#include "Support/Debug.hpp"
#include "Support/ExecutionContext.hpp"
#include "Support/ReporterImpl.hpp"
#include <mrdocs/Corpus.hpp>
#include <mrdocs/Metadata.hpp>
#include <mrdocs/Support/Chrono.hpp>
#include <mrdocs/Support/Concurrency/ThreadPool.hpp>
#include <mrdocs/Support/Container/Algorithm.hpp>
#include <mrdocs/Support/Error/Error.hpp>
#include <mrdocs/Support/ScopeExit.hpp>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <algorithm>
#include <chrono>
#include <optional>
#include <ranges>

namespace mrdocs {

//------------------------------------------------

Corpus::
Corpus()
{
    nameIndex_.insert(global_, *this);
}

Expected<Corpus>
Corpus::
build(
    Config const& config,
    report::Reporter& reporter)
{
    MRDOCS_TRY(
        detail::MrDocsCompilationDatabase compilations,
        detail::generateCompilationDatabase(config, reporter));
    return build(config, compilations, reporter);
}

Expected<Corpus>
Corpus::
build(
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
    // Tagfiles
    // ------------------------------------------
    // Before extracting anything: a tagfile that cannot be read should
    // not cost the time a large library takes to extract.
    MRDOCS_TRY(
        corpus.tagfileIndex_,
        detail::tagfile::loadTagfiles(config, reporter));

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
    // Every symbol enters through `Corpus::insert`, one at a time, so the
    // name index holds each one from the start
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
    // The name index grew one symbol at a time, and the corpus is built
    corpus.nameIndex_.shrink_to_fit();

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

namespace {

/*  Return the error for a name that no lookup found: it says whether the context, the syntax or the name failed. */
Error
lookupFailure(
    Corpus const& corpus, SymbolID const& context, std::string_view const name)
{
    Optional<Symbol const&> const scope = corpus.get(context);
    if (!scope)
    {
        return formatError("Failed to find the context of '{}'", name);
    }
    if (auto const parsed = parse<detail::ParsedRef>(name); !parsed)
    {
        return formatError(
            "Failed to parse '{}'\n     {}", name, parsed.error().reason());
    }
    return formatError(
        "Failed to find '{}' from context '{}'",
        name, corpus.qualifiedName(*scope));
}

} // (anon)

Expected<Symbol const&>
Corpus::
lookup(SymbolID const& context, std::string_view const name) const
{
    detail::LookupState<Symbol const*> state;
    state.permissive = true;
    detail::CorpusLookupOperations const source(*this, nameIndex_);
    Optional<Symbol const&> const scope = get(context);
    Symbol const* const found =
        scope ? detail::resolveName(source, state, &*scope, name) : nullptr;
    if (found)
    {
        return *found;
    }
    // A qualified name the tagfiles list says so, since the corpus has no
    // symbol to give for it
    if (scope && detail::findByQualifiedName(tagfileIndex_, name))
    {
        return Unexpected(formatError(
            "'{}' is documented only by a tagfile and has no symbol in the corpus",
            name));
    }
    return Unexpected(lookupFailure(*this, context, name));
}

Expected<Corpus::Resolved>
Corpus::
resolve(SymbolID const& context, std::string_view const name) const
{
    detail::UnionLookupOperations const source(
        detail::CorpusLookupOperations(*this, nameIndex_), tagfileIndex_);
    detail::LookupState<detail::NameNode> state;
    state.permissive = true;
    Optional<Symbol const&> const scope = get(context);
    detail::NameNode const found =
        detail::resolveName(source, state,
            detail::NameNode(scope ? &*scope : nullptr), name);
    if (!found)
    {
        return Unexpected(lookupFailure(*this, context, name));
    }
    Resolved result;
    result.corpus_ = this;
    result.symbol_ = found.symbol();
    // The project hides an implementation-defined symbol, so the name has no
    // tagfile page either
    bool const isHidden = result.symbol_ &&
        result.symbol_->Extraction == ExtractionMode::ImplementationDefined;
    // The lookup gives the primary template of the project with the entry of
    // a specialization when only a tagfile documents the specialization. The
    // name then names both, and the entry says more than the primary template
    result.namesTagfileSpecialization_ =
        result.symbol_ && !isHidden && found.entry() && result.symbol_->isRecord() &&
        result.symbol_->asRecord().Template &&
        result.symbol_->asRecord().Template->Args.empty() &&
        tagfileIndex_.templ(found.entry()).primary;
    // The tagfile entry of any other regular or see-below symbol is looked up
    // only when `tagfileURL` asks for it
    if (!result.symbol_ || result.namesTagfileSpecialization_ ||
        result.symbol_->Extraction == ExtractionMode::Dependency)
    {
        result.entry_ = found.entry() || !result.symbol_
            ? found.entry() : source.entryOf(*result.symbol_);
    }
    MRDOCS_ASSERT(result.symbol_ || result.entry_);
    return result;
}

Optional<std::string>
Corpus::Resolved::
tagfileURL() const
{
    if (entry_)
    {
        return corpus_->tagfileIndex_.url(*entry_);
    }
    // `Corpus::resolve` sets the entry of any other symbol a tagfile lists
    MRDOCS_CHECK_OR(
        mightGenerate(*symbol_),
        std::nullopt);
    return corpus_->tagfileURL(*symbol_);
}

Optional<Symbol const&>
Corpus::
getTemplate(Symbol const& instantiation) const
{
    MRDOCS_CHECK_OR(instantiation.isRecord() &&
        instantiation.asRecord().Template &&
        !instantiation.asRecord().Template->Args.empty(), std::nullopt);
    // An instantiation inside another instantiation is not looked up
    for (Optional<Symbol const&> scope = get(instantiation.Parent); scope;
         scope = get(scope->Parent))
    {
        MRDOCS_CHECK_OR(!(scope->isRecord() && scope->asRecord().Template &&
            !scope->asRecord().Template->Args.empty()), std::nullopt);
    }
    Optional<Symbol const&> const declaredIn = get(instantiation.Parent);
    MRDOCS_CHECK_OR(declaredIn, std::nullopt);
    detail::LookupState<Symbol const*> state;
    detail::CorpusLookupOperations const source(*this, nameIndex_);
    detail::ParsedRefComponent component;
    component.Name = instantiation.Name;
    component.HasTemplateArguments = true;
    component.TemplateArguments = instantiation.asRecord().Template->Args;
    llvm::SmallVector<Symbol const*, 8> members;
    detail::appendMembersNamed(source, state, &*declaredIn, component, members);
    // A dependency is not one of the templates the project declares
    llvm::erase_if(members, [](Symbol const* const member)
    {
        return member->Extraction == ExtractionMode::Dependency;
    });
    std::optional<Symbol const*> const picked = detail::pickSpecialization(
        source, state, &*declaredIn, std::span<Symbol const* const>(members),
        component);
    MRDOCS_CHECK_OR(picked && *picked, std::nullopt);
    return **picked;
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
        if (Optional<Symbol const&> PI = get(I.Parent))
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

    // Populate the legible anchor name of every symbol. The anchors come
    // from the names and the final member lists, so they are stored once
    // the members are final.
    {
        reporter.debug("  - Finalizing symbol anchors");
        AnchorFinalizer finalizer(*this, config);
        finalizer.build();
    }

    // Finalize documentation comments
    {
        reporter.debug("  - Finalizing documentation comments");
        DocCommentFinalizer finalizer(*this, config, reporter);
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
    Symbol const& held = **symbols_.insert(std::move(symbol)).first;
    nameIndex_.insert(held, *this);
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
    nameIndex_.erase(*symbol, *this);
    return symbol;
}

void
Corpus::
clear()
{
    symbols_.clear();
    nameIndex_ = detail::NameIndex();
    global_.Members = NamespaceTranche();
    global_.UsingDirectives.clear();
    global_.doc.reset();
    nameIndex_.insert(global_, *this);
}

bool
Corpus::
modifyGlobalNamespace(std::function<void(NamespaceSymbol&)> const& f)
{
    nameIndex_.erase(global_, *this);
    bool kept = true;
    {
        ScopeExit const putBack([&]
        {
            kept = global_.id == SymbolID::global;
            global_.id = SymbolID::global;
            nameIndex_.insert(global_, *this);
        });
        f(global_);
    }
    return kept;
}

Optional<std::string>
Corpus::
tagfileURL(Symbol const& symbol) const
{
    detail::UnionLookupOperations const source(
        detail::CorpusLookupOperations(*this, nameIndex_), tagfileIndex_);
    Optional<detail::tagfile::EntryIndex> const entry =
        source.entryOf(symbol);
    if (!entry)
    {
        return std::nullopt;
    }
    return tagfileIndex_.url(*entry);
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
