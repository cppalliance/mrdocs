//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2024 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_MRDOCSCOMPILATIONDATABASE_HPP
#define MRDOCS_LIB_DETAIL_MRDOCSCOMPILATIONDATABASE_HPP

#include "../Support/Filesystem/Temp.hpp"
#include <mrdocs/Config.hpp>
#include <clang/Tooling/JSONCompilationDatabase.h>
#include <llvm/ADT/StringMap.h>
#include <vector>


namespace mrdocs::detail {

/** A compilation database for MrDocs.

    This class is a type of `clang::tooling::CompilationDatabase`
    where each compile command is adjusted to match the
    requirements of MrDocs.

    - Relative paths are converted to absolute paths,
    - Paths are converted to native format,
    - Implicit include directories are added to the compile commands,
    - Custom configuration macros are added to the compile commands,
    - Non C++ files are filtered out.
    - Warnings are disabled

*/
class MrDocsCompilationDatabase
    : public clang::tooling::CompilationDatabase
{
    std::vector<clang::tooling::CompileCommand> AllCommands_;
    llvm::StringMap<std::size_t> IndexByFile_;
    bool isClangCL_{};
    // Scratch directories the compile commands point into
    std::vector<ScopedTempDirectory> scratchDirs_;

public:
    /**
     * Constructor.
     *
     * This copies the contents of the source compilation
     * database. Each compile command is adjusted to match
     * the requirements of MrDocs.
     *
     * @param workingDir The working directory against which relative paths will be resolved.
     * @param inner The source compilation database to copy.
     * @param config The shared configuration object.
     * @param implicitIncludeDirectories A map from compiler executable paths and sysroots (see
     *        `implicitIncludeKey`) to their respective implicit include directories, as
     *        determined by the system's compiler.
     * @param reporter The reporter that prints the entries that are skipped.
    */
    MrDocsCompilationDatabase(
        llvm::StringRef workingDir,
        CompilationDatabase const& inner,
        Config const& config,
        std::unordered_map<std::string, std::vector<std::string>> const& implicitIncludeDirectories,
        report::Reporter& reporter);

    /** Take ownership of a scratch directory backing this database.

        Some compile commands reference paths inside a temporary directory
        (for example a CMake build tree generated to produce the database).
        Clang reads those paths while extracting the corpus, so the
        directory must outlive this database. Hand it here and it is removed
        when the database is destroyed.

        @param dir The scratch directory to keep alive.
    */
    void
    keepAlive(ScopedTempDirectory&& dir);

    /** Get all compile commands for a file.

        @return A vector of compile commands.
    */
    std::vector<clang::tooling::CompileCommand>
    getCompileCommands(
        llvm::StringRef FilePath) const override;

    /** Get all files in the database.

        @return A vector of file paths.
    */
    std::vector<std::string>
    getAllFiles() const override;

    /** Get all compile commands in the database.

        @return A vector of compile commands.
    */
    std::vector<clang::tooling::CompileCommand>
    getAllCompileCommands() const override;

    /** Whether the driver mode for the compilation database is ClangCL
    */
    bool
    isClangCL() const noexcept
    {
        return isClangCL_;
    }
};

} // mrdocs::detail


#endif // MRDOCS_LIB_DETAIL_MRDOCSCOMPILATIONDATABASE_HPP

