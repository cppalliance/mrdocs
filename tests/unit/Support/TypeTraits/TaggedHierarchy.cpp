//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/TypeTraits/TaggedHierarchy.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <test_suite/test_suite.hpp>

namespace mrdocs {

// A named namespace, because the descriptor functions that the describe
// macros declare have no definition. In an anonymous namespace, GCC rejects
// them under -Werror=unused-function.
namespace tagged_hierarchy_test {

// Each hierarchy breaks one property of the accepted one

#define MRDOCS_TEST_SPECIAL_MEMBERS(T) \
    T(T const&) = default; \
    T(T&&) = default; \
    T& operator=(T const&) = default; \
    T& operator=(T&&) = default;

#define MRDOCS_TEST_BASE(Destructor) \
    struct Base \
    { \
        NodeKind Kind; \
        Destructor \
    protected: \
        explicit Base(NodeKind k) : Kind(k) {} \
        MRDOCS_TEST_SPECIAL_MEMBERS(Base) \
    }; \
    MRDOCS_DESCRIBE_STRUCT(Base, (), (Kind))

#define MRDOCS_TEST_DERIVED(Name, Value, Final, Extra) \
    struct Name Final : Base \
    { \
        static constexpr NodeKind kind_id = NodeKind::Value; \
        Extra \
        Name() : Base(kind_id) {} \
    }; \
    MRDOCS_DESCRIBE_STRUCT(Name, (Base), ())

namespace accepted {
enum class NodeKind { A, B };
MRDOCS_DESCRIBE_ENUM(NodeKind, A, B)
struct A;
struct B;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_TEST_DERIVED(B, B, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A, B)
}

namespace notFinal {
enum class NodeKind { A, B };
MRDOCS_DESCRIBE_ENUM(NodeKind, A, B)
struct A;
struct B;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, , )
MRDOCS_TEST_DERIVED(B, B, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A, B)
}

namespace sharedKind {
enum class NodeKind { A, B };
MRDOCS_DESCRIBE_ENUM(NodeKind, A, B)
struct A;
struct B;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_TEST_DERIVED(B, A, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A, B)
}

namespace kindWithoutClass {
enum class NodeKind { A, B };
MRDOCS_DESCRIBE_ENUM(NodeKind, A, B)
struct A;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace copyableBase {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
struct Base
{
    NodeKind Kind;
    explicit Base(NodeKind k) : Kind(k) {}
    virtual ~Base() = default;
};
MRDOCS_DESCRIBE_STRUCT(Base, (), (Kind))
struct A final : Base
{
    static constexpr NodeKind kind_id = NodeKind::A;
    A() : Base{kind_id} {}
};
MRDOCS_DESCRIBE_STRUCT(A, (Base), ())
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

// The protected destructor hides the public copy from
// `std::is_copy_constructible`, and `new` still makes one
namespace copyableBaseWithProtectedDestructor {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
struct Base
{
    NodeKind Kind;
    explicit Base(NodeKind k) : Kind(k) {}
    Base(Base const&) = default;
protected:
    virtual ~Base() = default;
    Base& operator=(Base const&) = default;
};
MRDOCS_DESCRIBE_STRUCT(Base, (), (Kind))
struct A final : Base
{
    static constexpr NodeKind kind_id = NodeKind::A;
    A() : Base{kind_id} {}
};
MRDOCS_DESCRIBE_STRUCT(A, (Base), ())
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace copyableFromMutableBase {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
struct Base
{
    NodeKind Kind;
    explicit Base(NodeKind k) : Kind(k) {}
    Base(Base&) = default;
    virtual ~Base() = default;
protected:
    Base(Base const&) = default;
    Base(Base&&) = default;
    Base& operator=(Base const&) = default;
    Base& operator=(Base&&) = default;
};
MRDOCS_DESCRIBE_STRUCT(Base, (), (Kind))
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace assignableFromMutableBase {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
struct Base
{
    NodeKind Kind;
    explicit Base(NodeKind k) : Kind(k) {}
    virtual ~Base() = default;
    Base& operator=(Base&) = default;
protected:
    Base(Base const&) = default;
    Base(Base&&) = default;
    Base& operator=(Base const&) = default;
    Base& operator=(Base&&) = default;
};
MRDOCS_DESCRIBE_STRUCT(Base, (), (Kind))
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace kindNotConstant {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
struct A final : Base
{
    static inline NodeKind kind_id = NodeKind::A;
    A() : Base(kind_id) {}
};
MRDOCS_DESCRIBE_STRUCT(A, (Base), ())
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace derivedWithoutAssignment {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
MRDOCS_TEST_BASE(virtual ~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, final, int const fixed = 0;)
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

namespace noVirtualDestructor {
enum class NodeKind { A };
MRDOCS_DESCRIBE_ENUM(NodeKind, A)
struct A;
MRDOCS_TEST_BASE(~Base() = default;)
MRDOCS_TEST_DERIVED(A, A, final, )
MRDOCS_DESCRIBE_DERIVED(Base, A)
}

#undef MRDOCS_TEST_DERIVED
#undef MRDOCS_TEST_BASE
#undef MRDOCS_TEST_SPECIAL_MEMBERS

struct TaggedHierarchyTest
{
    void
    test_accepted()
    {
        static_assert(tagged_hierarchy<accepted::Base>);
        BOOST_TEST(tagged_hierarchy<accepted::Base>);
    }

    void
    test_rejected()
    {
        BOOST_TEST_NOT(tagged_hierarchy<notFinal::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<sharedKind::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<kindWithoutClass::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<copyableBase::Base>);
        BOOST_TEST_NOT(
            tagged_hierarchy<copyableBaseWithProtectedDestructor::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<copyableFromMutableBase::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<assignableFromMutableBase::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<kindNotConstant::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<derivedWithoutAssignment::Base>);
        BOOST_TEST_NOT(tagged_hierarchy<noVirtualDestructor::Base>);
    }

    void
    run()
    {
        test_accepted();
        test_rejected();
    }
};

} // tagged_hierarchy_test

using tagged_hierarchy_test::TaggedHierarchyTest;

TEST_SUITE(TaggedHierarchyTest, "clang.mrdocs.Support.TypeTraits.TaggedHierarchy");

} // mrdocs
