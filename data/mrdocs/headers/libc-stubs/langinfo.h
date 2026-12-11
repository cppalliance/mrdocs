//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Gennaro Prota (gennaro.prota@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_SHARE_HEADERS_LIBC_STUBS_LANGINFO_H
#define MRDOCS_SHARE_HEADERS_LIBC_STUBS_LANGINFO_H

#include "nl_types.h"

#define CODESET 0

char* nl_langinfo(nl_item item);

#endif // MRDOCS_SHARE_HEADERS_LIBC_STUBS_LANGINFO_H
