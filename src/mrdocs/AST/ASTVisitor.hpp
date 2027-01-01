//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_AST_ASTVISITOR_HPP
#define MRDOCS_LIB_AST_ASTVISITOR_HPP

#include <mrdocs/Support/ExecutionContext.hpp>
#include "ClangHelpers.hpp"
#include "MacroCollector.hpp"
#include <mrdocs/Config.hpp>
#include <mrdocs/Metadata/Name.hpp>
#include <mrdocs/Metadata/Symbol/ExtractionMode.hpp>
#include <mrdocs/Metadata/Symbol/Source.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <clang/AST/ODRHash.h>
#include <clang/Tooling/Tooling.h>
#include <llvm/ADT/SmallBitVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <unordered_map>
#include <vector>

namespace mrdocs {

class TypeBuilder;
class NameBuilder;
template <class Derived>
class TerminalTypeVisitor;

/** Convert AST to metadata representation.

    This class is responsible for converting AST nodes
    in a `clang::ASTContext` into metadata representation
    for the MrDocs Corpus.

    It's instantiated by the `ASTVisitorConsumer` class
    created by the `ASTAction` class. The `ASTVisitorConsumer`
    only handles translation units represented by a
    `clang::ASTContext` by creating an instance of this
    class and calling the `build` method, which recursively
    traverses the `clang::clang::Decl` representing the
    translation unit.

    As it traverses nodes, the `ASTVisitor` class will
    create MrDocs `Info` objects for each declaration that
    passes the filter configurations.
*/
class ASTVisitor
{
    friend TypeBuilder;
    friend NameBuilder;
    template <typename Derived>
    friend class TerminalTypeVisitor;

    /* Struct to hold pre-processed file information.

        This struct stores information about a file, including its full path,
        short path, and file kind.

        The short path is the path of the file relative to a search directory
        used by the compiler.
     */
    struct FileInfo
    {
        // The full path of the file.
        std::string full_path;

        // The file path relative to a search directory.
        std::string short_path;

        // The file path relative to the source-root directory.
        std::string source_path;

        // Whether this file passes the file filters
        Optional<bool> passesFilters;
    };

    /*  Determine how a clang::Decl matched the filters
     */
    enum class ExtractionMatchType {
        // It matches one of the patterns as is
        Strict,
        // It matches the prefix of a pattern, meaning
        // children of this symbol might be included
        Prefix,
        // A parent of this symbol matches a literal pattern,
        // meaning `parent::**`.
        LiteralParent,
        // The symbol is included because the parent is
        // included and the parent is not a prefix.
        StrictParent
    };

    /*  Extraction Info

        This struct is used to store information about
        the filters a clang::Decl pass.
     */
    struct ExtractionInfo
    {
        // The extraction mode for this symbol
        ExtractionMode mode;

        // Whether this is extraction mode is due to
        // it matching a prefix of another symbol.
        ExtractionMatchType kind;
    };

    /* How we should traverse the current node
     */
    enum TraversalMode {
        /*  Only symbols that pass the filters will be extracted

            Excluded symbols are not traversed. All other symbols
            are traversed and their appropriate ExtractionMode
            is determined.

            Member of these symbols are also traversed.

         */
        Regular,

        /*  All symbols are extracted

            Even excluded symbols are traversed. If a symbol
            doesn't pass the filters, it is extracted as a
            dependency.

            Members of these dependency symbols are not
            traversed.

            This is used when an included symbol makes a
            reference to an excluded symbol.
         */
        Dependency,

        /*  All symbols will be extracted and traversed

            This mode is used to extract all symbols, including
            those that are excluded by the filters. These
            excluded symbols are marked as dependencies.

            However, members of these dependency symbols are
            also traversed.

            This is used when an included record makes use
            of an excluded record as a base class.
            In this case, we also need information about the
            excluded base class members to populate the
            derived class.
         */
        BaseClass
    };

    /*  Struct to hold the underlying type result of a SFINAE type.

        This struct is used to store the underlying type and the template
        arguments of a type used in a SFINAE context.

        For instance, for the type `std::enable_if_t<std::is_integral_v<T>, T>`,
        the `Type` would be `T`, and the `Arguments` would be
        `{std::is_integral_v<T>, T}`.
     */
    struct SFINAEInfo
    {
        // The underlying type of the SFINAE type.
        clang::QualType Type;

        // The template arguments used in the SFINAE context.
        std::vector<ExprInfo> Constraints;
    };

    /* Struct to hold SFINAE information.

       This struct is used to store information about a template that is
       involved in a SFINAE context. It contains the template declaration,
       the member identifier, and the template arguments.

       For instance, for the type `std::enabled_if_t<std::is_integral_v<T>, T>`,
       the struct would contain the `Template` declaration for `std::enable_if`,
       and the `Arguments` `{std::is_integral_v<T>, T}`.
     */
    struct SFINAETemplateInfo
    {
        /// The template declaration involved in SFINAE
        clang::TemplateDecl* Template = nullptr;

        /// The identifier of the member being checked.
        clang::IdentifierInfo const* Member = nullptr;

        /// The template arguments used in the SFINAE context.
        llvm::ArrayRef<clang::TemplateArgument> Arguments;
    };

    /* The controlling parameters of a SFINAE template.

       This struct is used to store information about the controlling
       parameters of a template that is involved in a SFINAE context.

       It contains the template parameters, the controlling parameters,
       and the index of the parameter that represents the result.

       For instance, for the template `template<bool B, typename T> typename
       std::enable_if<B,T>::type`, the struct would contain the template
       parameters `{B, T}`, the index of the controlling parameters `{B}`,
       and the index `1` to represent the second result parameter `T`.
     */
    struct SFINAEControlParams
    {
        // The template parameters of the template declaration
        clang::TemplateParameterList* Parameters = nullptr;

        // The controlling parameters of the template declaration
        llvm::SmallBitVector ControllingParams;

        // The index of the parameter that represents the SFINAE result
        std::size_t ParamIdx = static_cast<std::size_t>(-1);
    };

    /* The strategy for checking filters in `checkSymbolFilters`.
     */
    enum SymbolCheckType {
        // Check if the symbol matches one of the patterns as a whole
        Strict,
        // Check if the symbol matches the prefix of the patterns
        // even if the symbol is not a whole match
        PrefixOnly,
        // Check if the pattern is literal and the symbol contains
        // exactly the same contents.
        Literal
    };

    /* Result of an upsert operation.

        This struct is used to return the result of an
        upsert operation. The struct contains a reference
        to the Info object that was created or found, and
        a boolean flag indicating whether the Info object
        was newly created or not.
     */
    template <class InfoTy>
    struct upsertResult {
        InfoTy& I;
        bool isNew;
    };

    // MrDocs configuration
    Config const& config_;

    // MrDocs diagnostics
    Diagnostics diags_;

    // The reporter of the run
    report::Reporter& reporter_;

    // The compiler instance
    clang::CompilerInstance& compiler_;

    // The AST context
    clang::ASTContext& context_;

    // The source files in memory
    clang::SourceManager& source_;

    // Semantic analysis
    clang::Sema& sema_;

    // Macros captured by `MacroCollector` during preprocessing.
    // Owned by `ASTAction`.
    std::vector<CollectedMacro>& macroDefs_;

    // The symbols the visitor extracted, keyed by their IDs.
    //
    // Every symbol the traversal created, owned as a
    // `Polymorphic<Symbol>` under its own ID.
    //
    // # Example
    //
    // For `namespace lib { struct widget; }`, the global
    // namespace, `lib` and `lib::widget`, each under its ID.
    //
    // # Key apart from the symbol
    //
    // The traversal fills a symbol over many calls, and finds it by
    // ID meanwhile, such as the parent a member adds itself to. A map
    // keeps the key apart from the symbol, so the symbol can change in
    // place, and `results` hands the symbols over as a
    // `detail::SymbolSet`, whose elements are const.
    //
    // # Filled by
    //
    // upsert and populateMacros.
    //
    // # Read by
    //
    // find, checkUndocumented and results.
    std::unordered_map<SymbolID, Polymorphic<Symbol>> info_;

    /*  The symbols we would extract if they were documented.

        When `extract-all` is false, we only extract symbols
        that are documented. If a symbol reappears in the
        translation unit, we only extract the declaration
        that's documented.

        When `extract-all` is false and `warn-if-undocumented`
        is true, we also warn if a symbol is not documented.
        However, because a symbol can appear multiple times
        in multiple translation units, we cannot be sure
        a symbol is undocumented until we have processed
        all translation units.

        For this reason, this set stores the symbols that
        are not documented but would otherwise have been
        extracted as regular symbols in the current
        translation unit. After symbols from all translation
        units are merged, we will iterate these symbols
        and warn if they are not documented.
     */
    detail::UndocumentedSymbolSet undocumented_;

    /*
        A set of records already traversed for base class extraction.

        When traversing base classes in BaseClass traversal mode,
        we need to avoid traversing the same record multiple times.
        This set keeps track of records that have already been
        traversed for base class extraction.
    */
    std::unordered_set<clang::CXXRecordDecl const*>
        traversedRecordsForBaseClassExtraction_;

    /*  A map of Clang FileEntry objects to Visitor FileInfo objects.

        This map is used to store information about files
        that have been identified through the translation
        unit AST, including the full path to the file, the
        short path to the file relative to a search path,
        and the kind of file (source, system, etc.).

        This map is later used by the @ref buildFileInfo
        function to retrieve a pointer to a FileInfo
        object. This can be used later on to determine
        if a file should be extracted or to add the
        SourceInfo to an Info object.
    */
    llvm::DenseMap<clang::FileID, FileInfo> files_;

    /*  A map of Clang clang::Decl objects to ExtractionMode values.

        This map is used to store the extraction mode for
        declarations that have been identified through the
        translation unit AST.

        This map is later used by the @ref shouldExtract
        function to determine if a declaration should be
        extracted based on the extraction mode.
    */
    std::unordered_map<clang::Decl const*, ExtractionInfo> extraction_;

    /* The current traversal mode

        This defines the traversal mode assigned to
        new Info types.

        A symbol that passes the filters will be
        extracted as a regular symbol.

        If a symbol also passes the see-below or
        implementation-defined filters, we
        change the current traversal mode
        accordingly so the symbol can be tagged.
        Members of this symbol types are not
        extracted.

        A symbol that doesn't pass the filters
        can only be extracted as a dependency.
        A symbol is extracted as a dependency
        when another symbol makes a reference
        to it.
     */
    TraversalMode mode_ = Regular;

    /** Whether the declaration being traversed is the parent of a written
        declaration that is extracted in regular mode.

        Parents are traversed as dependencies. An implicit specialization
        reached that way is a dependency like any other, except when what is
        being attached to it was written by the user, an explicit
        specialization of one of its members: then the specialization gets a
        place in the output to hold it. Set by traverseParent for the
        duration of the parent's traversal.
    */
    bool parentOfWritten_ = false;

    /* A map which stores the Info types created by each decl.
     */
    std::unordered_map<clang::FriendDecl const*, Symbol const*> friendDecls_;

public:
    /** Constructor for ASTVisitor.

        This constructor initializes the ASTVisitor with the given configuration,
        diagnostics, compiler instance, AST context, and clang::Sema object.

        It also initializes clang custom documentation commands and
        populates `files_` with the FileInfo for files in the
        translation unit.

        @param config The configuration object.
        @param diags The diagnostics object.
        @param reporter The reporter of the run.
        @param compiler The compiler instance.
        @param context The AST context.
        @param sema The clang::Sema object.
        @param macroDefs The macro definitions captured by MacroCollector.
    */
    ASTVisitor(
        Config const& config,
        Diagnostics const& diags,
        report::Reporter& reporter,
        clang::CompilerInstance& compiler,
        clang::ASTContext& context,
        clang::Sema& sema,
        std::vector<CollectedMacro>& macroDefs) noexcept;

    /** Build the metadata representation from the AST.

        This function initiates the process of converting AST nodes
        in the `clang::ASTContext` into metadata representation for
        the MrDocs Corpus. It recursively traverses the AST and
        extracts relevant information based on the filter configurations.

        It's the main entry point for the ASTVisitor class, and is
        called by the ASTVisitorConsumer class when the ASTs for
        the entire translation unit have been parsed.

        The translation unit declaration is processed with
        `traverseAny`, which will traverse all scopes and declarations
        recursively.

        If the configuration option `referencedDeclarations`
        is not set to `never`, a second pass is made to extract
        referenced declarations. The `buildDependencies` function
        is responsible for this second pass.
    */
    void
    build();

    /** Move the extracted symbols into a set, and return it.

        The visitor keeps none of them.
    */
    detail::SymbolSet
    results();

    /** Get the set of extracted Info declarations.

        This function returns a reference to the set of Info
        declarations that have been extracted by the ASTVisitor.

        @return A reference to the detail::SymbolSet containing the extracted Info declarations.
    */
    detail::UndocumentedSymbolSet&
    undocumented()
    {
        return undocumented_;
    }

private:
    /*  Turn the captured macros into `MacroSymbol`s in `info_`.

        Runs after traversal, once the preprocessor has finished
        and `macroDefs_` holds every user `#define`. Each entry is
        filtered, given a `MacroSymbol`, and populated via
        `populate`. Macros carry `Parent = SymbolID::invalid`
        (they live at the corpus root, not under any namespace).
     */
    void
    populateMacros();

    /*  Apply the configured symbol-pattern filters to a macro
        name and return the corresponding extraction mode.
        `Dependency` means "filter out". Mirrors the pattern
        precedence used for declarations.
     */
    ExtractionMode
    macroNameMode(std::string_view name) const;

    // =================================================
    // AST Traversal
    // =================================================

    /*  The default implementation for the traverse function

        This function defines the usual behavior for the
        traverse function for a concrete declaration type.

        It creates a new corresponding Info object for the
        declaration, populates it with the necessary information,
        and optionally traverses the members of the declaration.

        @tparam InfoTy The type of Info object to create. If the
        default type is used, the function will determine the
        appropriate Info type based on the declaration type.
        @tparam DeclTy The type of the declaration to traverse.

        @param D The declaration to traverse
     */
    template <
        class InfoTy = void,
        std::derived_from<clang::Decl> DeclTy>
    Symbol*
    traverse(DeclTy const* D);

    /*  Traverse a function template

        This function redirects the traversal
        so that it can be handled as a
        concept or function template.

     */
    Symbol*
    traverse(clang::FunctionTemplateDecl const* D);

    /*  Traverse a using directive

        This function is called to traverse a using directive
        such as `using namespace std;`.

        If the parent declaration is a Namespace, we
        update its `UsingDirectives` const field.
    */
    Symbol*
    traverse(clang::UsingDirectiveDecl const* D);

    /*  Traverse a member of an anonymous union.

        We get the anonymous union field and traverse it
        as a regular `FieldDecl`.
     */
    Symbol*
    traverse(clang::IndirectFieldDecl const* D);

    /*  Traverse a linkage specification (`extern "C" { ... }`).

        A linkage spec is a transparent DeclContext with no Symbol of its own,
        so we visit its children and let each attach to the enclosing scope.
        This is the usual shape of a C library header (OpenSSL, zlib, ...);
        without visiting them every wrapped declaration would be dropped.
     */
    Symbol*
    traverse(clang::LinkageSpecDecl const* D);

    /*  Traverse a C++20 export block (`export { ... }`).

        Like a linkage spec, an export declaration is a transparent
        DeclContext with no Symbol of its own, so we visit its children.
     */
    Symbol*
    traverse(clang::ExportDecl const* D);

    /*  Traverse a typedef declaration.

        A `typedef struct { ... } Foo;` names an otherwise anonymous record.
        The record is extracted under that name (see `extractName`), so the
        alias is redundant and is skipped, leaving a single Record `Foo`.
        A typedef of a named type is extracted as a regular alias.
     */
    Symbol*
    traverse(clang::TypedefDecl const* D);

    // =================================================
    // AST Traversal Helpers
    // =================================================

    /*  Traverse the children of a transparent DeclContext.

        A linkage spec (`extern "C" { ... }`) or export block carries no
        Symbol of its own, so its explicit children are visited directly and
        attach to the enclosing scope.
    */
    void
    traverseTransparentContext(clang::DeclContext const* DC);

    /*  Traverse the members of a declaration

        This function is called to traverse the members of
        a clang::Decl that is a DeclContext with other members.

        The function will call traverseAny for all members of the
        declaration context.
    */
    template <
        std::derived_from<Symbol> InfoTy,
        std::derived_from<clang::Decl> DeclTy>
    requires (!std::derived_from<DeclTy, clang::RedeclarableTemplateDecl>)
    void
    traverseMembers(InfoTy& I, DeclTy const* DC);

    template <
        std::derived_from<Symbol> InfoTy,
        std::derived_from<clang::RedeclarableTemplateDecl> DeclTy>
    void
    traverseMembers(InfoTy& I, DeclTy const* DC);

    /*  Traverse the parents of a declaration

        This function is called to traverse the parents of
        a clang::Decl until we find the translation unit declaration
        or a parent that has already been extracted.

        This function is called when the declaration is
        being extracted as a dependency, and we need to
        identify the parent scope of the declaration.

        For regular symbols, the parent is identified
        during the normal traversal of the declaration
        context.
    */
    template <
        std::derived_from<Symbol> InfoTy,
        std::derived_from<clang::Decl> DeclTy>
    requires (!std::derived_from<DeclTy, clang::RedeclarableTemplateDecl>)
    void
    traverseParent(InfoTy& I, DeclTy const* DC);

    template <
        std::derived_from<Symbol> InfoTy,
        std::derived_from<clang::RedeclarableTemplateDecl> DeclTy>
    void
    traverseParent(InfoTy& I, DeclTy const* DC);

    /*  Generates a Unified Symbol Resolution value for a declaration.

        USRs are strings that provide an unambiguous reference to a symbol.

        This function determines the underlying clang::Decl type and
        generates a USR for it.

        @returns true if USR generation succeeded.
    */
    Expected<llvm::SmallString<128>>
    generateUSR(clang::Decl const* D) const;

    /*  Generate the symbol ID for a declaration.

        This function will extract the symbol ID for a
        declaration, and store it in the `id` input
        parameter.

        As USRs (Unified Symbol Resolution) could be
        large, especially for functions with long type
        arguments, we use 160-bits SHA1(USR) values.

        To guarantee the uniqueness of symbols while using
        a relatively small amount of memory (vs storing
        USRs directly), this function hashes the clang::Decl
        USR value with SHA1.

        @return true if the symbol ID could be extracted.
     */
    bool
    generateID(clang::Decl const* D, SymbolID& id) const;

    /*  Extracts the symbol ID for a declaration.

        This function will extract the symbol ID for a
        declaration, and return it.

        If the `generateID` function fails, the function
        will return SymbolID::invalid.

        @return the symbol ID for the declaration.
     */
    SymbolID
    generateID(clang::Decl const* D) const;

    // =================================================
    // Populate functions
    // =================================================
    /*  Populate a `MacroSymbol` from its `clang::MacroInfo`.

        The macro analogue of the `populate` overloads used for
        declarations. `MacroInfo` is not a `clang::Decl`, so it
        cannot be reached through `traverse`; this fills the symbol
        (kind flags, parameters, doc comment) directly instead.
     */
    void
    populate(MacroSymbol& I, clang::MacroInfo const* MI);

    template <std::derived_from<clang::Decl> DeclTy>
    void
    populate(Symbol& I, bool isNew, DeclTy const* D);

    template <std::derived_from<clang::Decl> DeclTy>
    void
    populate(SourceInfo& I, DeclTy const* D);

    /*  Parse the comments above a declaration as DocComment

        This function will parse the comments above a declaration
        as DocComment, and store the results in the `doc` input
        parameter.

        @param doc The documentation to populate
        @param D The declaration whose comment is parsed
        @param mode The extraction mode already decided for the symbol.
        Findings in the comment are reported as warnings only when the
        symbol is extracted as part of the project, not as a dependency.

        @return true if the comments were successfully parsed as
        DocComment, and false otherwise.
     */
    bool
    populate(
        Optional<DocComment>& doc,
        clang::Decl const* D,
        ExtractionMode mode);

    void
    populate(SourceInfo& I, clang::SourceLocation loc, bool definition, bool documented);

    void
    populate(NamespaceSymbol& I, clang::NamespaceDecl const* D);

    static
    void
    populate(NamespaceSymbol& I, clang::TranslationUnitDecl const* D);

    void
    populate(RecordSymbol& I, clang::CXXRecordDecl const* D);

    void
    populate(RecordSymbol& I, clang::ClassTemplateDecl const* D);

    void
    populate(RecordSymbol& I, clang::ClassTemplateSpecializationDecl const* D);

    void
    populate(RecordSymbol& I, clang::ClassTemplatePartialSpecializationDecl const* D);

    void
    populate(FunctionSymbol& I, clang::FunctionDecl const* D);

    void
    populate(FunctionSymbol& I, clang::FunctionTemplateDecl const* D);

    void
    populate(FunctionSymbol& I, clang::CXXMethodDecl const* D);

    void
    populate(FunctionSymbol& I, clang::CXXConstructorDecl const* D);

    void
    populate(FunctionSymbol& I, clang::CXXDestructorDecl const* D);

    void
    populate(FunctionSymbol& I, clang::CXXConversionDecl const* D);

    void
    populate(EnumSymbol& I, clang::EnumDecl const* D);

    void
    populate(EnumConstantSymbol& I, clang::EnumConstantDecl const* D);

    void
    populate(TypedefSymbol& I, clang::TypedefNameDecl const* D);

    void
    populate(TypedefSymbol& I, clang::TypedefDecl const* D);

    void
    populate(TypedefSymbol& I, clang::TypeAliasDecl const* D);

    void
    populate(TypedefSymbol& I, clang::TypeAliasTemplateDecl const* D);

    void
    populate(VariableSymbol& I, clang::VarDecl const* D);

    void
    populate(VariableSymbol& I, clang::VarTemplateDecl const* D);

    void
    populate(VariableSymbol& I, clang::VarTemplateSpecializationDecl const* D);

    void
    populate(VariableSymbol& I, clang::VarTemplatePartialSpecializationDecl const* D);

    void
    populate(VariableSymbol& I, clang::FieldDecl const* D);

    /** Populate a friend entry of record `R` from its friend declaration.
    */
    void
    populate(FriendInfo& I, clang::FriendDecl const* D, RecordSymbol const& R);

    void
    populate(GuideSymbol& I, clang::CXXDeductionGuideDecl const* D);

    void
    populate(GuideSymbol& I, clang::FunctionTemplateDecl const* D);

    void
    populate(NamespaceAliasSymbol& I, clang::NamespaceAliasDecl const* D);

    void
    populate(UsingSymbol& I, clang::UsingDecl const* D);

    void
    populate(UsingSymbol& I, clang::UnresolvedUsingValueDecl const* D);

    void
    populate(UsingSymbol& I, clang::UnresolvedUsingTypenameDecl const* D);

    void
    populate(ConceptSymbol& I, clang::ConceptDecl const* D);

    /*  Default function to populate the template information

        This overload ignores the declaration and populates
        the template information with the template parameters
        of the template declaration.
     */
    template <
        std::derived_from<clang::Decl> DeclTy,
        std::derived_from<clang::TemplateDecl> TemplateDeclTy>
    void
    populate(TemplateInfo& Template, DeclTy const* D, TemplateDeclTy const* TD);

    void
    populate(TemplateInfo& Template, clang::ClassTemplateSpecializationDecl const* D, clang::ClassTemplateDecl const* CTD);

    /*  Populate the template information for a variable template

        The function will populate the template parameters
        depending on whether the variable is a specialization.
    */
    template<std::derived_from<clang::VarDecl> VarDeclTy>
    void
    populate(TemplateInfo& Template, VarDeclTy const* D, clang::VarTemplateDecl const* VTD);

    template<
        std::derived_from<clang::Decl> DeclTy,
        std::derived_from<clang::TemplateDecl> TemplateDeclTy>
    void
    populate(Optional<TemplateInfo>& Template, DeclTy const* D, TemplateDeclTy const* VTD)
    {
        MRDOCS_CHECK_OR(VTD);
        MRDOCS_CHECK_OR(!VTD->isImplicit());
        if (clang::TemplateParameterList const* TPL = VTD->getTemplateParameters();
            !TPL->empty() &&
            std::ranges::none_of(TPL->asArray(), [](clang::NamedDecl const* ND) {
                return !ND->isImplicit();
            }))
        {
            return;
        }
        if (!Template)
        {
            Template.emplace();
        }
        TemplateInfo &TI = *Template;
        populate(TI, D, VTD);
    }

    void
    populate(NoexceptInfo& I, clang::FunctionProtoType const* FPT);

    void
    populate(ExplicitInfo& I, clang::ExplicitSpecifier const& ES);

    void
    populate(ExprInfo& I, clang::Expr const* E);

    template <class T>
    void
    populate(ConstantExprInfo<T>& I, clang::Expr const* E);

    template <class T>
    void
    populate(ConstantExprInfo<T>& I, clang::Expr const* E, llvm::APInt const& V);

    void
    populate(Polymorphic<TParam>& I, clang::NamedDecl const* N);

    void
    populate(Optional<TemplateInfo>& TI, clang::TemplateParameterList const* TPL)
    {
        if (!TI)
        {
            TI.emplace();
        }
        populate(*TI, TPL);
    }

    void
    populate(TemplateInfo& TI, clang::TemplateParameterList const* TPL);

    template <range_of<clang::TemplateArgument> Range>
    void
    populate(
        std::vector<Polymorphic<TArg>>& result,
        Range&& args)
    {
        std::size_t i = 0;
        for (clang::TemplateArgument const& arg : args)
        {
            if (arg.getIsDefaulted())
            {
                break;
            }
            // KRYSTIAN NOTE: is this correct? should we have a
            // separate TArgKind for packs instead of "unlaminating"
            // them as we are doing here?
            if (arg.getKind() == clang::TemplateArgument::Pack)
            {
                populate(result, arg.pack_elements());
            }
            else
            {
                if (i + 1 > result.size())
                {
                    result.emplace_back(toTArg(arg));
                }
                else
                {
                    result[i] = toTArg(arg);
                }
            }
            ++i;
        }
    }

    void
    populate(
        std::vector<Polymorphic<TArg>>& result,
        clang::ASTTemplateArgumentListInfo const* args);

    // Record the name a dependent using-declaration introduces. There is
    // nothing else to record: the qualifier depends on a template
    // parameter, so nothing is named until the template is instantiated
    // and there are no declarations to point at.
    template <std::derived_from<clang::NamedDecl> DeclTy>
    void
    populateDependentUsing(UsingSymbol& I, UsingClass cls, DeclTy const* D);

    void
    populateAttributes(Symbol& I, clang::Decl const* D);

    // =================================================
    // Populate function helpers
    // =================================================
    template <std::derived_from<clang::Decl> DeclTy>
    std::string
    extractName(DeclTy const* D);

    // Extract the name of a declaration
    std::string
    extractName(clang::NamedDecl const* D);

    // Extract the name of a declaration
    std::string
    extractName(clang::DeclarationName N);

    // Name a conversion function after the type it converts to
    std::string
    conversionNameAsWritten(clang::CXXConversionDecl const* D);

    llvm::SmallString<256>
    qualifiedName(clang::Decl const* D) const;

    llvm::SmallString<256>
    qualifiedName(clang::NamedDecl const* ND) const;

    void
    addMember(NamespaceSymbol& I, Symbol const& Member);

    void
    addMember(RecordSymbol& I, Symbol const& Member);

    void
    addMember(RecordTranche& I, Symbol const& Member);

    void
    addMember(EnumSymbol& I, Symbol const& Member) const;

    void
    addMember(OverloadsSymbol& I, Symbol const& Member) const;

    void
    addMember(UsingSymbol& I, Symbol const& Member) const;

    void
    addMember(std::vector<SymbolID>& container, Symbol const& Member) const;

    Polymorphic<Type>
    toType(clang::QualType qt, TraversalMode mode);

    Polymorphic<Type>
    toType(clang::QualType const qt)
    {
        return toType(qt, TraversalMode::Dependency);
    }

    Optional<Polymorphic<Name>>
    toName(clang::NestedNameSpecifier NNS);

    template <class TArgRange = llvm::ArrayRef<clang::TemplateArgument>>
    Optional<Polymorphic<Name>>
    toName(
        clang::DeclarationName Name,
        Optional<TArgRange> TArgs = std::nullopt,
        clang::NestedNameSpecifier NNS = std::nullopt);

    template <class TArgRange = llvm::ArrayRef<clang::TemplateArgument>>
    Optional<Polymorphic<Name>>
    toName(
        clang::Decl const* D,
        Optional<TArgRange> TArgs = std::nullopt,
        clang::NestedNameSpecifier NNS = std::nullopt);

    Polymorphic<TArg>
    toTArg(clang::TemplateArgument const& A);

    // Pretty-print an expression
    std::string
    toString(clang::Expr const* E);

    // Pretty-print a type
    std::string
    toString(clang::Type const* T);

    template <class Integer>
    Integer
    toInteger(llvm::APInt const& V);

    /*  Get the original source code in a range

        This function is used to populate the information in
        Info types that contain expressions as written
        in the source code, such as the value of default
        arguments.
     */
    std::string
    getSourceCode(clang::SourceRange const& R) const;

    /* Get the underlying type result of a SFINAE type

        This function will return the underlying type of a
        type used in a SFINAE context.

        For instance, it returns the type `T` for the
        type `std::enable_if_t<std::is_integral_v<T>, T>`.

        @param T The type to check.

        @return `std::nullopt` if the type is not a SFINAE type,
        and the underlying type with the template arguments
        otherwise.
     */
    Optional<SFINAEInfo>
    extractSFINAEInfo(clang::QualType T);

    // @copydoc extractSFINAEInfo(clang::QualType)
    Optional<SFINAEInfo>
    extractSFINAEInfo(clang::Type const* T)
    {
        return extractSFINAEInfo(clang::QualType(T, 0));
    }

    /* Get the template declaration and member identifier

        This function is a helper used by `extractSFINAEInfo` to
        extract the template declaration and member identifier
        from a type used in a SFINAE context.

        For instance, for the type `std::enabled_if_t<std::is_integral_v<T>, T>`,
        the struct would contain the `Template` declaration for `std::enable_if`,
        and the `Arguments` `{std::is_integral_v<T>, T}`.

        If `AllowDependentNames` is set to `true`, the function will
        also populate the `Member` field with the member identifier
        if the type is a dependent name type. For instance,
        for the type `typename std::enable_if<B,T>::type`, the `Member`
        field would be `type`, and the other fields would be populated
        respective to `std::enable_if<B,T>`: `Template` would be `std::enable_if`,
        and `Arguments` would be `{B,T}`.
     */
    Optional<SFINAETemplateInfo>
    getSFINAETemplateInfo(clang::QualType T, bool AllowDependentNames) const;

    /* Determine if a template is SFINAE and returns constraints

       This function is used by `isSFINAETemplate` to determine if a
       template is involved in a SFINAE context.

       If the template is involved in a SFINAE context, the function
       will return the template parameters, the controlling parameters,
       and the index of the parameter that controls the SFINAE context.

       If the template is an alias (such as `std::enable_if_t`), the
       template information of the underlying type
       (such as `typename enable_if<B,T>::type`) will be extract instead.

       If `Member` is `nullptr` and the template is not an alias, there
       is no member that could carry the SFINAE result, so the function
       returns `std::nullopt`.

       The function walks the base classes of every specialization
       of the template looking for the member that carries the SFINAE
       result. Templates can derive from each other through their
       specializations, so `InProgress` holds the templates on the
       current path and the function returns `std::nullopt` when it
       reaches one of them again.
     */
    Optional<SFINAEControlParams>
    getSFINAEControlParams(
        clang::TemplateDecl* TD,
        clang::IdentifierInfo const* Member,
        llvm::SmallPtrSetImpl<clang::TemplateDecl const*>& InProgress);

    // @copydoc getSFINAEControlParams(clang::TemplateDecl*, clang::IdentifierInfo const*, llvm::SmallPtrSetImpl<clang::TemplateDecl const*>&)
    Optional<SFINAEControlParams>
    getSFINAEControlParams(clang::TemplateDecl* TD, clang::IdentifierInfo const* Member)
    {
        llvm::SmallPtrSet<clang::TemplateDecl const*, 8> InProgress;
        return getSFINAEControlParams(TD, Member, InProgress);
    }

    // @copydoc getSFINAEControlParams(clang::TemplateDecl*, clang::IdentifierInfo const*, llvm::SmallPtrSetImpl<clang::TemplateDecl const*>&)
    Optional<SFINAEControlParams>
    getSFINAEControlParams(
        SFINAETemplateInfo const& SFINAE,
        llvm::SmallPtrSetImpl<clang::TemplateDecl const*>& InProgress)
    {
        return getSFINAEControlParams(SFINAE.Template, SFINAE.Member, InProgress);
    }

    // @copydoc getSFINAEControlParams(clang::TemplateDecl*, clang::IdentifierInfo const*, llvm::SmallPtrSetImpl<clang::TemplateDecl const*>&)
    Optional<SFINAEControlParams>
    getSFINAEControlParams(SFINAETemplateInfo const& SFINAE)
    {
        return getSFINAEControlParams(SFINAE.Template, SFINAE.Member);
    }

    /* Get the template argument with specified index.

        If the index is a valid index in the template arguments,
        the function will return the template argument at the
        specified index.

        If the index is outside the bounds of the
        arguments, the function will attempt to get the
        argument from the default template arguments.
     */
    Optional<clang::TemplateArgument>
    tryGetTemplateArgument(
        clang::TemplateParameterList* Parameters,
        llvm::ArrayRef<clang::TemplateArgument> Arguments,
        std::size_t Index);

    // =================================================
    // Filters
    // =================================================

    /*  Determine in what mode a declaration should be extracted

        This function will determine whether a declaration
        should be extracted and what extraction mode
        applies to the symbol.

        If the symbol should not be extracted, the function
        will return `ExtractionMode::Dependency`, meaning
        we should only extract it if the traversal is in
        dependency mode.

        The function filters private symbols, symbols outside
        the input files, and symbols in files that do not match
        the input file patterns.

        Any configuration options that affect extraction
        will be checked here.

        @param D the declaration to check
        @param access the access specifier of the declaration

        @return Return the most specific extraction mode
        possible for the declaration.
     */
    ExtractionMode
    checkFilters(clang::Decl const* D, clang::AccessSpecifier access);

    static
    ExtractionMode
    checkFilters(clang::TranslationUnitDecl const*, clang::AccessSpecifier)
    {
        return ExtractionMode::Regular;
    }

    template <std::derived_from<clang::Decl> DeclTy>
    ExtractionMode
    checkFilters(DeclTy const* D)
    {
        clang::AccessSpecifier A = getAccess(D);
        return checkFilters(D, A);
    }

    bool
    checkTypeFilters(clang::Decl const* D, clang::AccessSpecifier access);

    bool
    checkFileFilters(clang::Decl const* D);

    bool
    checkFileFilters(std::string_view symbolPath) const;

    /* Check all symbol filters for a declaration

       @param D The declaration to check
       @param AllowParent Whether a member declaration should
       be allowed to inherit the value from the parent.
     */
    ExtractionInfo
    checkSymbolFilters(clang::Decl const* D, bool AllowParent);

    ExtractionInfo
    checkSymbolFilters(clang::Decl const* D)
    {
        return checkSymbolFilters(D, true);
    }

    /** Inspect @p D's doc comment for `@implementationdefined` or
        `@seebelow` block commands and, if found, return the matching
        extraction mode. Returns `std::nullopt` otherwise.

        Honoring these flags inside the filter step lets the
        cascading rules (e.g. members of a see-below record becoming
        dependencies) fire before the child declarations are
        traversed, matching the behavior of the corresponding
        configuration globs.
    */
    std::optional<ExtractionMode>
    checkDocCommentExtractionFlag(clang::Decl const* D);

    /* Check if the symbol name matches one of the patterns

        This function checks if the symbol name matches one of the
        patterns according to the strategy defined by `t`.
     */
    template <SymbolCheckType t>
    bool
    checkSymbolFiltersImpl(
        std::vector<SymbolGlobPattern> const& patterns,
        std::string_view symbolName) const;


    // =================================================
    // Element access
    // =================================================

    /*  Get Info from ASTVisitor detail::SymbolSet
     */
    Symbol*
    find(SymbolID const& id);

     /*  Get Info from ASTVisitor detail::SymbolSet

        This function will generate a symbol ID for the
        declaration and call the other `find` function
        to get the Info object for the declaration.
     */
    Symbol*
    find(clang::Decl const* D);

    /*  Find or traverse a declaration

        This function will first attempt to find the Info
        object for a declaration in the detail::SymbolSet.

        If the Info object does not exist, the function
        will traverse the declaration and create a new
        Info object for the declaration.

        This function is useful when we need to find the
        Info object for a parameter or dependency, but
        we don't want to traverse or populate the
        declaration if it has already been extracted
        because the context where the symbol is being
        used (such as function parameters or aliases),
        does not contain extra non-redundant and relevant
        information about the symbol.

        Thus, it avoids circular dependencies and infinite
        loops when traversing the AST. If the traversal
        has been triggered by a dependency, the second
        call to this function will return the Info object
        that was created during the first call.

        @param D The declaration to find or traverse.

        @return a pointer to the Info object.
     */
    Symbol*
    findOrTraverse(clang::Decl const* D)
    {
        MRDOCS_CHECK_OR(D, nullptr);
        if (auto* I = find(D))
        {
            return I;
        }
        return traverse(D);
    }

    /*  Return the template that a class named with template arguments comes from.

        For this code, `box<char*>` gives the partial specialization
        `box<T*>`, and `box<char>` gives the primary template:

        @code{.cpp}
        template <class T> struct box;
        template <class T> struct box<T*>;
        void f(box<char*>, box<char>);
        @endcode

        Clang picks a partial specialization only when it instantiates the
        class, which `f` does not do, so this function picks it as Clang does.

        An explicit specialization is returned as it is, and so is any other
        declaration, as @ref decayToPrimaryTemplate does.

        @param D The declaration that a name refers to.
        @return The declaration of the template.
    */
    clang::Decl const*
    selectedTemplate(clang::Decl const* D) const;

    /*  Return the ID of the symbol that a name links to, and extract the symbol.

        It is the symbol of @ref selectedTemplate. For a specialization, the
        primary template is extracted too, since a link goes to it when the
        specialization has no page. A tagfile can list `box` and not
        `box<T*>`, for example.

        A specialization is not extracted when it has no documentation and
        `extract-all` is false. The name `box<char*>` then links to the
        primary template. A name of an explicit specialization, such as
        `box<char>`, has no link, since its members can be unrelated to those
        of the primary template.

        @param D The declaration that the name refers to.
        @return The ID, or an invalid ID when the symbol is not extracted.
    */
    SymbolID
    extractNamed(clang::Decl const* D);

    /* Get FileInfo from ASTVisitor files

        This function will return a pointer to a FileInfo
        object for a given Clang FileEntry object.

        If the FileInfo object does not exist in the cache,
        the function will build a new FileInfo object and
        add it to the files_ map.

        @param file The Clang FileEntry object to get the FileInfo for.

        @return a pointer to the FileInfo object.
     */
    FileInfo*
    findFileInfo(clang::SourceLocation loc);

    FileInfo*
    findFileInfo(clang::Decl const* D);

    /* Build a FileInfo for a string path

        This function will build a FileInfo object for a
        given file path.

        The function will extract the full path and short
        path of the file, and store the information in the
        FileInfo object.

        The search paths will be used to identify the
        short path of the file relative to the search
        directories.

        This function is used as an auxiliary function to
        `buildFileInfo` once the file path has been extracted
        from the FileEntry object.

        @param file_path The file path to build the FileInfo for.
        @return the FileInfo object.
     */
    FileInfo
    buildFileInfo(std::string_view path);
    /*  Get or construct an empty Info with a specified id.

        If an Info object for the declaration has already
        been extracted, this function will return a reference
        to the Info object.

        Otherwise, it will construct a new Info object of type
        `InfoTy` with the given `id`, and return a reference
        to the new Info object.
    */
    template <std::derived_from<Symbol> InfoTy>
    upsertResult<InfoTy>
    upsert(SymbolID const& id);

    /*  Get or construct an empty Info for a declaration.

        The function will determine if the declaration should
        be extracted, determine the symbol ID for the declaration,
        and, if there are no errors, call `upsert` with the
        symbol ID.

        The return type for the result is inferred from the
        declaration type.

        @param D The declaration to extract
     */
    template <
        class InfoTy = void,
        HasInfoTypeFor DeclType>
    Expected<
        upsertResult<
            std::conditional_t<
                std::same_as<InfoTy, void>,
                InfoTypeFor_t<DeclType>,
                InfoTy>>>
    upsert(DeclType const* D);

    template <
        std::derived_from<Symbol> InfoTy,
        std::derived_from<clang::Decl> DeclTy>
    Expected<void>
    checkUndocumented(
        SymbolID const& id,
        DeclTy const* D,
        ExtractionMode extractionMode);
};

} // mrdocs

#endif // MRDOCS_LIB_AST_ASTVISITOR_HPP
