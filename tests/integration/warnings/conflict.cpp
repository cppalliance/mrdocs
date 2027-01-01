//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

namespace lib {
template <class T>
struct box {};
template <>
struct box<char> {};

inline namespace v2 {
template <class T>
struct box {};
template <>
struct box<char> {};
} // v2
} // lib
