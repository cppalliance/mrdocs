//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#include <mrdocs/Support/Proxy.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Support/Proxy/ArrayProxy.hpp>
#include <mrdocs/Support/Proxy/ObjectProxy.hpp>
#include <mrdocs/Support/Proxy/ProxyMember.hpp>
#include <test_suite/test_suite.hpp>
#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace mrdocs {
namespace {

/*  A list of numbers with a name. `Named` is its first member, at the same address.
*/
struct Named
{
    std::string name;
};

struct Numbers
{
    Named named;
    std::vector<int> values;
};

/*  The adapter of a `Numbers`, with the key `name`, a function that reads and one that writes.
*/
template <class T>
class NumbersProxyAdapter
{
    T* numbers_;
    std::shared_ptr<ProxyState const> state_;

public:
    using Member = ProxyMember<NumbersProxyAdapter, T const>;
    using MutableMember = ProxyMember<NumbersProxyAdapter, Numbers>;

    dom::Expected<dom::Value>
    count(T const& numbers, dom::Array const&) const
    {
        return dom::Value(numbers.values.size());
    }

    dom::Expected<dom::Value>
    append(Numbers& numbers, dom::Array const& args) const
    {
        numbers.values.push_back(static_cast<int>(args.get(0).getInteger()));
        return dom::Value(true);
    }

    static constexpr Member constMembers[] = {
        {"count", &NumbersProxyAdapter::count}};

    static constexpr MutableMember mutableMembers[] = {
        {"append", &NumbersProxyAdapter::append}};

    explicit
    NumbersProxyAdapter(
        T* numbers,
        std::shared_ptr<ProxyState const> state = ProxyState::alwaysValid())
        : numbers_(numbers)
        , state_(std::move(state))
    {
    }

    std::string_view
    name() const
    {
        return "numbers";
    }

    T*
    object() const
    {
        return numbers_;
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return state_;
    }

    dom::Value
    get(T const& numbers, std::string_view key) const
    {
        return key == "name" ? dom::Value(numbers.named.name) : dom::Value();
    }

    bool
    exists(T const&, std::string_view key) const
    {
        return key == "name";
    }

    std::size_t
    size(T const&) const
    {
        return 1;
    }

    bool
    visit(
        T const& numbers,
        std::function<bool(dom::String, dom::Value)> const& fn) const
    {
        return fn("name", numbers.named.name);
    }
};

/*  The adapter of a `Named`. Its field `equals` hides the function.
*/
class NamedProxyAdapter
{
    Named const* named_;

public:
    explicit
    NamedProxyAdapter(Named const& named)
        : named_(&named)
    {
    }

    std::string_view
    name() const
    {
        return "named";
    }

    Named const*
    object() const
    {
        return named_;
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return ProxyState::alwaysValid();
    }

    dom::Value
    get(Named const&, std::string_view key) const
    {
        return key == "equals" ? dom::Value("field") : dom::Value();
    }

    bool
    exists(Named const&, std::string_view key) const
    {
        return key == "equals";
    }

    std::size_t
    size(Named const&) const
    {
        return 1;
    }

    bool
    visit(
        Named const&,
        std::function<bool(dom::String, dom::Value)> const& fn) const
    {
        return fn("equals", "field");
    }
};

/*  The adapter of a vector. A write works only when `T` is not const.
*/
template <class T>
class VectorProxyAdapter
{
    T* vector_;
    std::shared_ptr<ProxyState const> state_;

public:
    explicit
    VectorProxyAdapter(
        T& vector,
        std::shared_ptr<ProxyState const> state = ProxyState::alwaysValid())
        : vector_(&vector)
        , state_(std::move(state))
    {
    }

    std::string_view
    name() const
    {
        return "list";
    }

    T*
    object() const
    {
        return vector_;
    }

    std::shared_ptr<ProxyState const> const&
    state() const
    {
        return state_;
    }

    std::size_t
    size(T const& vector) const
    {
        return vector.size();
    }

    dom::Value
    get(T const& vector, std::size_t i) const
    {
        return vector[i];
    }

    void
    set(std::size_t i, dom::Value newElement)
        requires (!std::is_const_v<T>)
    {
        vector_->at(i) = static_cast<int>(newElement.getInteger());
    }

    void
    emplace_back(dom::Value newElement)
        requires (!std::is_const_v<T>)
    {
        vector_->push_back(static_cast<int>(newElement.getInteger()));
    }
};

/*  Return the object of a `Numbers`, which can be null.
*/
template <class T>
dom::Object
makeObject(
    T* numbers,
    std::shared_ptr<ProxyState const> state = ProxyState::alwaysValid())
{
    return dom::newObject<ObjectProxy<NumbersProxyAdapter<T>>>(
        NumbersProxyAdapter<T>(numbers, std::move(state)));
}

/*  Return the array of a vector.
*/
template <class T>
dom::Array
makeArray(
    T& vector,
    std::shared_ptr<ProxyState const> state = ProxyState::alwaysValid())
{
    return dom::newArray<ArrayProxy<VectorProxyAdapter<T>>>(
        VectorProxyAdapter<T>(vector, std::move(state)));
}

/*  An adapter whose list has a function of another class.
*/
struct WrongListProxyAdapter
    : NamedProxyAdapter
{
    static constexpr std::array constMembers = {
        ProxyMember<NumbersProxyAdapter<Numbers>, Numbers const>{
            "count", &NumbersProxyAdapter<Numbers>::count}};
};

/*  Adapters with an optional function that a proxy cannot call.
*/
struct WrongSetProxyAdapter
    : NamedProxyAdapter
{
    void set(dom::String key);
};

struct WrongTargetProxyAdapter
    : NamedProxyAdapter
{
    // It is not const
    ProxyTarget target();
};

struct WrongAppendProxyAdapter
    : VectorProxyAdapter<std::vector<int>>
{
    void emplace_back(int, int);
};

/*  An adapter that represents the first member of the object it reads.
*/
struct FirstMemberProxyAdapter
    : NumbersProxyAdapter<Numbers const>
{
    using NumbersProxyAdapter<Numbers const>::NumbersProxyAdapter;

    ProxyTarget
    target() const
    {
        return {&object()->named, typeid(Named)};
    }

    // The lists of the base class name the functions of the base class
    static constexpr std::array<
        ProxyMember<FirstMemberProxyAdapter, Numbers const>, 0>
    constMembers = {};
};

static_assert(object_proxy_adapter<NumbersProxyAdapter<Numbers>>);
static_assert(object_proxy_adapter<NumbersProxyAdapter<Numbers const>>);
static_assert(object_proxy_adapter<NamedProxyAdapter>);
static_assert(array_proxy_adapter<VectorProxyAdapter<std::vector<int>>>);
static_assert(!object_proxy_adapter<VectorProxyAdapter<std::vector<int>>>);
static_assert(!array_proxy_adapter<NamedProxyAdapter>);
static_assert(!object_proxy_adapter<Numbers>);
static_assert(!object_proxy_adapter<WrongListProxyAdapter>);
static_assert(!object_proxy_adapter<WrongSetProxyAdapter>);
static_assert(!object_proxy_adapter<WrongTargetProxyAdapter>);
static_assert(!array_proxy_adapter<WrongAppendProxyAdapter>);

} // (anon)

struct ProxyTest
{
    /*  Return the text of the exception of `fn`, or an empty string.
    */
    template <class F>
    static std::string
    errorOf(F&& fn)
    {
        try
        {
            fn();
        }
        catch (std::runtime_error const& error)
        {
            return error.what();
        }
        return {};
    }

    static bool
    equals(dom::Value const& proxy, dom::Value const& otherValue)
    {
        return proxy.get("equals").getFunction()(otherValue).getBool();
    }

    void
    testObject()
    {
        Numbers numbers{{"primes"}, {2, 3}};
        dom::Object const object = makeObject<Numbers>(&numbers);
        BOOST_TEST(object.get("name") == "primes");
        BOOST_TEST(object.get("missing").isUndefined());
        BOOST_TEST(object.get("count").getFunction()() == 2);
        BOOST_TEST(object.get("append").getFunction()(5).getBool());
        BOOST_TEST(numbers.values.size() == 3);

        // A function is not a key
        BOOST_TEST(object.size() == 1);
        BOOST_TEST(object.exists("name"));
        BOOST_TEST(!object.exists("count"));
        BOOST_TEST(!object.exists("equals"));

        // A loop stops when the function returns false
        int visited = 0;
        for (bool const go : {true, false})
        {
            BOOST_TEST(object.visit([&](dom::String key, dom::Value value)
                {
                    ++visited;
                    BOOST_TEST(key == "name");
                    BOOST_TEST(value == "primes");
                    return go;
                }) == go);
        }
        BOOST_TEST(visited == 2);

        // A proxy of a const object has only the functions that read
        dom::Object const readOnly =
            makeObject<Numbers const>(&numbers);
        BOOST_TEST(readOnly.get("count").getFunction()() == 3);
        BOOST_TEST(readOnly.get("append").isUndefined());
        BOOST_TEST(errorOf([&] { readOnly.set("name", "x"); }) ==
            "cannot set field 'name': this is a read-only view");
    }

    void
    testArray()
    {
        std::vector<int> list = {1, 2};
        dom::Array writable = makeArray<std::vector<int>>(list);
        writable.set(0, 7);
        writable.emplace_back(8);
        BOOST_TEST((list == std::vector<int>{7, 2, 8}));
        BOOST_TEST(writable.size() == 3);
        BOOST_TEST(writable.get(2) == 8);
        BOOST_TEST(writable.get(3).isUndefined());

        dom::Array readOnly = makeArray<std::vector<int> const>(list);
        BOOST_TEST(readOnly.get(0) == 7);
        BOOST_TEST(errorOf([&] { readOnly.set(0, 1); }) ==
            "cannot set array element: this is a read-only view");
        BOOST_TEST(errorOf([&] { readOnly.emplace_back(1); }) ==
            "cannot append to array: this is a read-only view");
        BOOST_TEST(proxyTargetOf(writable) == proxyTargetOf(readOnly));
        BOOST_TEST((valueIdentityOf(writable) != valueIdentityOf(readOnly)));
    }

    /*  Two proxies are equal when they represent the same C++ object of the same type.
    */
    void
    testEquals()
    {
        Numbers numbers;
        Numbers other;
        dom::Value const a = makeObject<Numbers>(&numbers);
        dom::Value const again = makeObject<Numbers>(&numbers);
        dom::Value const readOnly = makeObject<Numbers const>(&numbers);
        BOOST_TEST(equals(a, a));
        BOOST_TEST(equals(a, again));
        BOOST_TEST(equals(a, readOnly));
        BOOST_TEST(equals(readOnly, a));
        BOOST_TEST(!equals(a, makeObject<Numbers>(&other)));
        BOOST_TEST(!equals(a, 1));
        BOOST_TEST(!equals(a, dom::Object()));
        BOOST_TEST(!a.get("equals").getFunction()().getBool());

        // The first member has the same address and another type
        dom::Value const named =
            dom::newObject<ObjectProxy<NamedProxyAdapter>>(
                NamedProxyAdapter(numbers.named));
        BOOST_TEST(!equals(a, named));
        BOOST_TEST(named.get("equals") == "field");

        // The adapter can say that its proxy represents another object
        dom::Value const first =
            dom::newObject<ObjectProxy<FirstMemberProxyAdapter>>(
                FirstMemberProxyAdapter(&numbers));
        BOOST_TEST(equals(first, named));
        BOOST_TEST(!equals(first, a));

        // Every field is undefined once the object is gone, and it equals nothing
        dom::Value const gone =
            makeObject<Numbers>(static_cast<Numbers*>(nullptr));
        BOOST_TEST(!equals(gone, gone));
        BOOST_TEST(gone.get("name").isUndefined());
        BOOST_TEST(!gone.getObject().get("count").getFunction()
            .tryInvoke().has_value());
        BOOST_TEST(gone.getObject().size() == 0);
        BOOST_TEST(!gone.getObject().exists("name"));
        BOOST_TEST(gone.getObject().visit([](dom::String, dom::Value)
            {
                BOOST_TEST(false);
                return true;
            }));
    }

    /*  The identity separates the class, the function and the state, and not two reads.
    */
    void
    testIdentity()
    {
        Numbers numbers;
        auto const state = std::make_shared<ProxyState>("ended");
        auto const later = std::make_shared<ProxyState>("ended");
        auto const make = [&](std::shared_ptr<ProxyState const> s)
        {
            return makeObject<Numbers>(&numbers, std::move(s));
        };
        dom::Object const a = make(state);
        BOOST_TEST((valueIdentityOf(a) == valueIdentityOf(make(state))));
        std::hash<ValueIdentity> const hash;
        BOOST_TEST(
            hash(valueIdentityOf(a)) == hash(valueIdentityOf(make(state))));
        BOOST_TEST((valueIdentityOf(a) != valueIdentityOf(make(later))));

        auto const functionOf = [](
            dom::Object const& proxyObject, std::string_view key)
        {
            return valueIdentityOf(proxyObject.get(key).getFunction());
        };
        BOOST_TEST((functionOf(a, "count") == functionOf(make(state), "count")));
        BOOST_TEST((functionOf(a, "count") != functionOf(a, "append")));
        BOOST_TEST((functionOf(a, "count") != functionOf(a, "equals")));

        // The identity of any other value is the one of its implementation
        dom::Object const plain;
        BOOST_TEST((valueIdentityOf(plain) == valueIdentityOf(dom::Object(plain))));
        BOOST_TEST((valueIdentityOf(plain) != valueIdentityOf(dom::Object())));
        BOOST_TEST(!proxyTargetOf(plain).address);

        // So is the one of a proxy whose C++ object is gone
        Numbers* const none = nullptr;
        dom::Object const gone = makeObject<Numbers>(none);
        BOOST_TEST((valueIdentityOf(gone) == valueIdentityOf(dom::Object(gone))));
        BOOST_TEST((valueIdentityOf(gone) !=
            valueIdentityOf(makeObject<Numbers>(none))));
        BOOST_TEST(!valueIdentityOf(gone).state);
        BOOST_TEST(!proxyTargetOf("text").address);
    }

    void
    testInvalidate()
    {
        auto numbers = std::make_unique<Numbers>();
        numbers->named.name = "primes";
        numbers->values = {2, 3};
        auto const state = std::make_shared<ProxyState>("the run has ended");
        dom::Object object =
            makeObject<Numbers>(numbers.get(), state);
        dom::Array const list = makeArray<std::vector<int>>(
            numbers->values, state);
        dom::Function const count = object.get("count").getFunction();
        dom::Function const equal = object.get("equals").getFunction();
        BOOST_TEST(object.get("name") == "primes");

        state->invalidate();
        numbers.reset();
        BOOST_TEST(errorOf([&] { object.get("name"); }) ==
            "numbers.name: the run has ended");
        BOOST_TEST(errorOf([&] { object.set("name", 1); }) ==
            "numbers.name: the run has ended");
        BOOST_TEST(errorOf([&] { object.exists("name"); }) ==
            "numbers.name: the run has ended");
        BOOST_TEST(errorOf([&] { object.size(); }) ==
            "numbers: the run has ended");
        BOOST_TEST(errorOf([&] { list.size(); }) == "list: the run has ended");
        BOOST_TEST(errorOf([&] { list.get(0); }) == "list: the run has ended");
        BOOST_TEST(errorOf([&] { (void)count.tryInvoke(); }) ==
            "numbers.count: the run has ended");
        BOOST_TEST(errorOf([&] { (void)equal.tryInvoke(object); }) ==
            "numbers.equals: the run has ended");
        BOOST_TEST(!proxyTargetOf(object).address);
    }

    void
    run()
    {
        testObject();
        testArray();
        testEquals();
        testIdentity();
        testInvalidate();
    }
};

TEST_SUITE(ProxyTest, "clang.mrdocs.Support.Proxy");

} // mrdocs
