//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_SHARE_HEADERS_LIBC_STUBS_FEATURES_H
#define MRDOCS_SHARE_HEADERS_LIBC_STUBS_FEATURES_H

// libc++ includes this header on Linux to identify the C library, and
// takes the character classes from glibc, as our stubs do.
#if defined(__linux__)
#define __GLIBC__ 2
#endif

#endif // MRDOCS_SHARE_HEADERS_LIBC_STUBS_FEATURES_H
