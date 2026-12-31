//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/AST/MrDocsFileSystem.hpp>
#include <mrdocs/Config.hpp>
#include <mrdocs/Support/Filesystem/Path.hpp>
#include <mrdocs/Support/Filesystem/Temp.hpp>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/FileSystem.h>
#include <test_suite/test_suite.hpp>
#include <string>

namespace mrdocs {

struct MrDocsFileSystemTest
{
    // Two translation units with different working directories are extracted
    // at the same time, so neither one can change the directory of the other
    // or of the process
    void
    testWorkingDirectory()
    {
        ScopedTempDirectory const first("mrdocs-file-system-first");
        ScopedTempDirectory const second("mrdocs-file-system-second");
        BOOST_TEST(first);
        BOOST_TEST(second);
        BOOST_TEST(files::writeFileText(
            files::appendPath(first.path(), "a.hpp"), "").has_value());

        llvm::SmallString<256> before;
        BOOST_TEST(!llvm::sys::fs::current_path(before));

        Config const config;
        auto const a = createMrDocsFileSystem(config);
        auto const b = createMrDocsFileSystem(config);
        BOOST_TEST(!a->setCurrentWorkingDirectory(std::string(first.path())));
        BOOST_TEST(!b->setCurrentWorkingDirectory(std::string(second.path())));
        BOOST_TEST(a->exists("a.hpp"));
        BOOST_TEST(!b->exists("a.hpp"));

        llvm::SmallString<256> after;
        BOOST_TEST(!llvm::sys::fs::current_path(after));
        BOOST_TEST(before == after);
    }

    void
    run()
    {
        testWorkingDirectory();
    }
};

TEST_SUITE(MrDocsFileSystemTest, "clang.mrdocs.AST.MrDocsFileSystem");

} // mrdocs
