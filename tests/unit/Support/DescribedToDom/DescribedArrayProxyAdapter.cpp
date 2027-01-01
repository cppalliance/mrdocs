//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/DescribedToDom.hpp>
#include <mrdocs/Support/DescribedToDom/DescribedArrayProxyAdapter.hpp>
#include <test_suite/test_suite.hpp>
#include <array>
#include <deque>
#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrdocs {

namespace {

struct DescribedArrayProxyAdapterTest
{
    // Return the message of the error that a write throws, or an empty string
    template <class Write>
    static std::string
    errorOf(Write const& write)
    {
        try
        {
            write();
        }
        catch (std::exception const& error)
        {
            return error.what();
        }
        return {};
    }

    // A vector and a deque grow, and each write changes the C++ range
    template <class Range>
    static void
    testGrowableRange()
    {
        Range names = {"a", "b"};
        dom::Value const namesArray = describedToDom(names);
        BOOST_TEST(namesArray.isArray());
        MRDOCS_CHECK_OR(namesArray.isArray());
        dom::Array array = namesArray.getArray();
        BOOST_TEST(array.size() == 2u);
        BOOST_TEST(array.get(1).getString() == "b");
        array.set(0, "c");
        array.emplace_back("d");
        array.set(3, "e");
        BOOST_TEST((names == Range{"c", "b", "d", "e"}));
        BOOST_TEST(errorOf([&] { array.set(5, "f"); }) ==
            "array index out of range");
        BOOST_TEST(names.size() == 4u);
    }

    // An element of a range with a fixed size can change, and an append is an
    // error
    static void
    testFixedSizeRange()
    {
        std::array<std::string, 2> names = {"a", "b"};
        std::span<std::string> const view(names);
        dom::Value const namesArray = describedToDom(names);
        dom::Value const viewArray = describedToDom(view);
        BOOST_TEST(namesArray.isArray());
        BOOST_TEST(viewArray.isArray());
        MRDOCS_CHECK_OR(namesArray.isArray() && viewArray.isArray());
        BOOST_TEST(viewArray.getArray().get(1).getString() == "b");
        dom::Array array = namesArray.getArray();
        BOOST_TEST(array.size() == 2u);
        array.set(1, "c");
        BOOST_TEST(names[1] == "c");
        BOOST_TEST(errorOf([&] { array.set(2, "d"); }) ==
            "array index out of range");
        BOOST_TEST(errorOf([&] { array.emplace_back("d"); }) ==
            "cannot append to array: its size is fixed");
    }

    // An element of a polymorphic type is built from an object with its kind,
    // and the range stays as it was when the object is wrong
    static void
    testPolymorphicRange()
    {
        std::vector<Polymorphic<doc::Inline>> inlines;
        dom::Array array = describedToDom(inlines).getArray();
        dom::Object text;
        text.set("kind", "text");
        text.set("literal", "a");
        array.emplace_back(text);
        BOOST_TEST(inlines.size() == 1u);
        MRDOCS_CHECK_OR(inlines.size() == 1u);

        dom::Object noKind;
        noKind.set("literal", "b");
        dom::Object unknownKind;
        unknownKind.set("kind", "unknown");
        dom::Object unknownField;
        unknownField.set("kind", "text");
        unknownField.set("unknown", "b");
        dom::Object wrongValue;
        wrongValue.set("kind", "text");
        wrongValue.set("literal", dom::Object());
        for (dom::Value const& wrong: {
                 dom::Value(1), dom::Value(noKind), dom::Value(unknownKind),
                 dom::Value(unknownField), dom::Value(wrongValue)})
        {
            BOOST_TEST(errorOf([&] { array.emplace_back(wrong); }) != "");
            BOOST_TEST(errorOf([&] { array.set(0, wrong); }) != "");
        }
        BOOST_TEST(errorOf([&] { array.emplace_back(noKind); }) ==
            "field 'array element' expects an object with a string `kind` field");
        BOOST_TEST(errorOf([&] { array.emplace_back(unknownField); }) ==
            "field 'array element': unknown sub-field 'unknown' for kind 'text'");
        BOOST_TEST(inlines.size() == 1u);
        BOOST_TEST(inlines[0]->asText().literal == "a");
    }

    // The array of a constant range refuses every write
    static void
    testConstantRange()
    {
        std::array<std::string, 1> const names = {"a"};
        dom::Array array = describedToDom(names).getArray();
        BOOST_TEST(array.get(0).getString() == "a");
        BOOST_TEST(errorOf([&] { array.set(0, "b"); }) ==
            "cannot set array element: this is a read-only view");
        BOOST_TEST(errorOf([&] { array.emplace_back("b"); }) ==
            "cannot append to array: this is a read-only view");
    }

    // A paragraph is a range of its children, and stays an object
    static void
    testDescribedRange()
    {
        doc::ParagraphBlock paragraph;
        paragraph.append("text");
        dom::Value const paragraphObject = describedToDom(paragraph);
        BOOST_TEST(paragraphObject.isObject());
        BOOST_TEST(paragraphObject.get("children").isArray());
    }

    void
    run()
    {
        testGrowableRange<std::vector<std::string>>();
        testGrowableRange<std::deque<std::string>>();
        testFixedSizeRange();
        testPolymorphicRange();
        testConstantRange();
        testDescribedRange();
    }
};

} // (anon)

TEST_SUITE(
    DescribedArrayProxyAdapterTest,
    "clang.mrdocs.Support.DescribedToDom.DescribedArrayProxyAdapter");

} // mrdocs
