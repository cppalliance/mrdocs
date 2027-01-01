//
// Copyright (c) 2023 alandefreitas (alandefreitas@gmail.com)
//
// Distributed under the Boost Software License, Version 1.0.
// https://www.boost.org/LICENSE_1_0.txt
//

#include <mrdocs/detail/ParseRef.hpp>
#include <mrdocs/Metadata.hpp>
#include "../../../src/mrdocs/detail/ParseRef/ParsedRefTemplateArgument.hpp"
#include <test_suite/detail/decomposer.hpp>
#include <test_suite/diff.hpp>
#include <test_suite/test_suite.hpp>
#include <ctime>
#include <string>

namespace mrdocs {

using detail::parse;
using detail::ParsedRef;

struct ParseRef_test
{

#define ok(str) BOOST_TEST(parse<ParsedRef>(str).has_value())
#define fail(str) BOOST_TEST(!parse<ParsedRef>(str).has_value())

void
testComponents()
{
    fail("");
    ok("a");
    ok("  a");
    ok("::a");
    ok("a::b");
    ok("a::b::c");
    ok("a::~b");
    ok("a:: ~ b");
    ok("a::operator+");
    ok("a::operator()");
    ok("a:: operator ()");
    fail("a:: operator ( )");
    ok("a::operator bool");
    fail("a::operator bool::c");
    fail("a::operator+::c");
}

void
testFunctionParameters()
{
    ok("f()");
    ok("f  (  )");
    ok("f(void)");
    fail("f(void, void)");
    fail("f(int, void)");
    ok("f(...)");
    ok("f(int)");
    ok("f(this T)");
    fail("f(int, this T)");
    ok("f(int, int)");
    fail("f(,)");
}

void
testParameterDeclarationSpecifiers()
{
    // cv specifiers
    {
        ok("f(const int)");
        fail("f(const const int)");
        ok("f(volatile int)");
        fail("f(volatile volatile int)");
        ok("f(const volatile int)");
    }

    // signed/unsigned specifiers
    {
        ok("f(signed int)");
        ok("f(signed char)");
        fail("f(signed signed int)");
        ok("f(unsigned int)");
        fail("f(unsigned unsigned int)");
        fail("f(signed unsigned int)");
        ok("f(signed)");
        ok("f(unsigned)");
        ok("f(signed A)"); // `A` is the name of the parameter
        ok("f(unsigned A)"); // `A` is the name of the parameter
        fail("f(signed double)");
        fail("f(unsigned double)");
        fail("f(signed auto)");
        fail("f(unsigned auto)");
        fail("f(signed decltype(x))");
        fail("f(unsigned decltype(x))");
    }

    // short/long specifiers
    {
        ok("f(short int)");
        fail("f(short short int)");
        ok("f(long int)");
        ok("f(long long int)");
        fail("f(long long long int)");
        fail("f(long short int)");
        ok("f(short)");
        ok("f(long)");
        ok("f(short A)"); // `A` is the name of the parameter
        ok("f(long A)"); // `A` is the name of the parameter
        fail("f(short double)");
        ok("f(long double)");
        fail("f(short auto)");
        fail("f(long auto)");
        fail("f(short decltype(x))");
        fail("f(long decltype(x))");
    }

    // `decltype` needs an expression
    {
        ok("f(decltype(x))");
        fail("f(decltype");
        fail("f(decltype())");
        fail("f(decltype( ))");
    }

    // auto
    {
        ok("f(auto)");
        ok("f(const auto)");
        ok("f(volatile auto)");
        ok("f(const volatile auto)");
        ok("f(auto const)");
        fail("f(auto int)");
        fail("f(auto auto)");
        fail("f(auto decltype(auto))");
    }

    // decltype(auto)
    {
        ok("f(decltype(auto))");
        fail("f(decltype(auto) int)");
        fail("f(decltype(auto) auto)");
    }

    // decltype(expression)
    {
        ok("f(decltype(1))");
        ok("f(decltype(1 + 1))");
        ok("f(decltype((1) + 2 * (3)))");
        fail("f(decltype(1 + 1) int)");
        fail("f(decltype(1 + 1) auto)");
    }

    // elaborated type specifier
    // typename specifier
    {
        ok("f(class A)");
        ok("f(class A::B)");
        ok("f(struct A)");
        ok("f(union A)");
        ok("f(typename A)");
        ok("f(enum A)");
        ok("f(enum A::B)");
        fail("f(class A::B int)");
        fail("f(class A::B auto)");
    }
}

void
testParameterDeclarators()
{
    // unqualified-id
    {
        ok("f(int x)");
        ok("f(A x)");
        ok("f(A (x))");
        ok("f(A ((x)))");
        ok("f(A (  ((x ) )  ) )");
    }

    // ... identifier
    {
        ok("f(auto...)");
        ok("f(Args... args)");
    }

    // * attr (optional) cv (optional) declarator
    {
        ok("f(A* ptr)");
        ok("f(A *ptr)");
        ok("f(A * ptr)");
        ok("f(A* const ptr)");
        ok("f(A* volatile ptr)");
        ok("f(A* const volatile ptr)");
        ok("f(A* const volatile *ptr)");
        ok("f(A* const volatile * ptr)");
        ok("f(A* const volatile * const ptr)");
        ok("f(A* const volatile * const *ptr)");
        ok("f(A* const volatile * const * ptr)");
        // internal declarators
        ok("f(A*ptr)");
        ok("f(A**ptr)");
        ok("f(Args*...ptr)");
        ok("f(A*&ptr)");
        ok("f(A*&&ptr)");
        ok("f(A* C::* ptr)");
        fail("f(A*[] ptr)");
        fail("f(A*() ptr)");
    }

    // nested-name-specifier * attr (optional) cv (optional) declarator
    {
        ok("f(S C::* D)");
        ok("f(S C::D::* E)");
        ok("f(S C::** D)");
        ok("f(S C::*& D)");
        ok("f(S C::*&& D)");
        ok("f(int a<int>::*)");
        ok("f(int a<b::c, 2>::d::* m)");
        ok("f(void (a<int>::*)(int))");
        ok("f(void (lib::a<b<c>>::*f)(int))");
        ok("f(long a<int>::template b<char>::*)");
        ok("f(void (a<int>::*)(int) const)");
        ok("f(void (s::*)(int) const volatile &)");
        ok("f(void (s::*)(int) && noexcept)");
        ok("f(void (s::*)(int) const)");
        ok("f(void (*)(int) noexcept)");
        fail("f(int a<int>::)");
    }

    // & attr (optional) declarator
    {
        ok("f(A& x)");
        ok("f(const A& x)");
        ok("f(A const& x)");
        ok("f(A const&... x)");
        // invalid internal declarators
        fail("f(A&* x)");
        fail("f(A&&& x)");
        fail("f(A&[] x)");
        fail("f(A&() x)");
    }

    // && attr (optional) declarator
    {
        ok("f(A&& x)");
        ok("f(const A&& x)");
        ok("f(A const&& x)");
        ok("f(A const&&... x)");
        // invalid internal declarators
        fail("f(A&&* x)");
        fail("f(A&&&& x)");
        fail("f(A&&[] x)");
        fail("f(A&&() x)");
    }

    // noptr-declarator [ expr (optional) ] attr (optional)
    {
        ok("f(A[])");
        ok("f(A x[])");
        ok("f(A x[][])");
        ok("f(A [64])");
        ok("f(A x[64])");
        ok("f(A x[64][64])");
        ok("f(A x[1+2])");
        ok("f(A x[b[2]+c[4]])");
        ok("f(int (*p)[3])");
        ok("f(int (&a)[3])");
        ok("f(int (&a)[3][6])");
        ok("f(int (&&x)[3][6])");
    }

    // noptr-declarator ( parameter-list ) cv (optional) ref  (optional) except (optional) attr  (optional)
    {
        ok("f(A())");
        ok("f(A (A))"); // -> identifier
        ok("f(A (int, A))");
        ok("f(A (int, A)) noexcept");
        ok("f(A ((int, A))) noexcept");
        fail("f(A fn((int, A))) noexcept");
        ok("f(A (fn(int, A))) noexcept");
        ok("f(A (fn(int, A))) noexcept(true)");
        ok("f(A (fn(int, A))) noexcept(2+2)");
        ok("f(A (fn(int, A))) noexcept((2+5)+(3+2))");
        ok("f(A (fn(int, A))) throw()");
        // noptr-declarator is pointer
        ok("f(A (*fn)(int, A))");
        ok("f(A (*)(int, A))");
        ok("f(A (&)(int, A))");
        ok("f(A (&&)(int, A))");
    }
}

void
testMainFunctionQualifiers()
{
    ok("f(int) const");
    ok("f(int) volatile");
    ok("f(int) &");
    ok("f(int) &&");
    ok("f(int) noexcept");
    ok("f(int) noexcept(true)");
    ok("f(int) noexcept(2+2)");
    ok("f(int) noexcept((2+5)+(3+2))");

    fail("f(int) const const");
    ok("f(int) volatile const");
    ok("f(int) const &");
    ok("f(int) const &&");
    ok("f(int) const noexcept");

    ok("f(int) const volatile");
    fail("f(int) volatile volatile");
    ok("f(int) volatile &");
    ok("f(int) volatile &&");
    ok("f(int) volatile noexcept");

    ok("f(int) const &");
    ok("f(int) volatile &");
    ok("f(int) & noexcept");

    ok("f(int) const &&");
    ok("f(int) volatile &&");
    ok("f(int) && noexcept");
}

void
testTemplateArguments()
{
    // type template parameter
    ok("A::B<int>");
    ok("A::B<int, 2>");
    ok("A::B<int, true>");
    ok("A::B<C, true>");
    ok("A::B<Args..., true>");

    // an empty list, which holds no argument at all
    ok("A::B<>");
    ok("A::B< >");
    Expected<ParsedRef> const empty = parse<ParsedRef>("A::B<>");
    BOOST_TEST(empty.has_value());
    BOOST_TEST(empty->Components.back().TemplateArguments.empty());
    BOOST_TEST(empty->Components.back().HasTemplateArguments);
    BOOST_TEST(empty->Components.back().isSpecialization());
    Expected<ParsedRef> const plain = parse<ParsedRef>("A::B");
    BOOST_TEST(plain.has_value());
    BOOST_TEST(!plain->Components.back().HasTemplateArguments);
    BOOST_TEST(!plain->Components.back().isSpecialization());
    Expected<ParsedRef> const args = parse<ParsedRef>("A::B<int>");
    BOOST_TEST(args.has_value());
    BOOST_TEST(args->Components.back().isSpecialization());
    Expected<ParsedRef> const conversion =
        parse<ParsedRef>("A::operator B<>");
    BOOST_TEST(conversion.has_value());
    BOOST_TEST(toString(**conversion->Components.back().ConversionType) == "B<>");
}

// The identifier after `long`, `short`, `signed` or `unsigned` is the name of
// the parameter, so the type is the same with and without it.
void
testNameAfterIntegerSpecifiers()
{
    struct Case
    {
        std::string_view written;
        std::string_view type;
    };
    Case const cases[] = {
        {"long", "long"},
        {"long int", "long"},
        {"int long", "long"},
        {"short", "short"},
        {"short int", "short"},
        {"signed", "int"},
        {"signed char", "signed char"},
        {"unsigned", "unsigned int"},
        {"unsigned char", "unsigned char"},
        {"unsigned int", "unsigned int"},
        {"unsigned short", "unsigned short"},
        {"short unsigned", "unsigned short"},
        {"unsigned long", "unsigned long"},
        {"long unsigned int", "unsigned long"},
        {"long long", "long long"},
        {"signed long long", "long long"},
        {"unsigned long long", "unsigned long long"},
        {"long double", "long double"}};
    auto const check = [](std::string const& parameter, std::string_view type)
    {
        Expected<ParsedRef> const ref =
            parse<ParsedRef>("f(" + parameter + ")");
        BOOST_TEST(ref.has_value());
        MRDOCS_CHECK_OR(ref);
        BOOST_TEST(ref->FunctionParameters.size() == 1u);
        MRDOCS_CHECK_OR(ref->FunctionParameters.size() == 1u);
        BOOST_TEST(toString(*ref->FunctionParameters.front()) == type);
    };
    for (Case const& c: cases)
    {
        std::string const written(c.written);
        std::string const type(c.type);
        for (std::string const& text:
             {written, "const " + written, written + " const"})
        {
            for (std::string const name: {"", " x", " longer", " int_"})
            {
                check(text + name, type);
            }
        }
        check(written + "* x", type + "*");
        check(written + " const& x", "const " + type + "&");
    }
    fail("f(long x y)");
    fail("f(unsigned x int)");
}

// The type of the elements of an array and the return type of a function stay
// in the type of the parameter, and an array parameter is a pointer to its
// elements.
void
testArrayAndFunctionTypes()
{
    struct Case
    {
        std::string_view written;
        std::string_view type;
    };
    Case const cases[] = {
        // An array parameter is a pointer
        {"long[]", "long*"},
        {"long x[]", "long*"},
        {"long x[4]", "long*"},
        {"long x[n + 1]", "long*"},
        {"long* x", "long*"},
        {"const long x[]", "const long*"},
        {"A::B<int> x[]", "A::B<int>*"},
        // Only the outermost array of a parameter becomes a pointer
        {"long[3][6]", "long(*)[6]"},
        {"long x[3][6]", "long(*)[6]"},
        {"long x[3][6][9]", "long(*)[6][9]"},
        // An array of pointers
        {"char*[]", "char**"},
        {"char* argv[]", "char**"},
        {"char* const argv[]", "char* const*"},
        {"char** x[2]", "char***"},
        // Every pointer in the parentheses is outside the array
        {"long (**p)[3]", "long(**)[3]"},
        {"long* (*p)[3]", "long*(*)[3]"},
        {"long (*(*p))[3]", "long(**)[3]"},
        {"long (*x[3])", "long**"},
        {"long (*x[3])[6]", "long(**)[6]"},
        // A pointer or a reference to an array
        {"long (*p)[3]", "long(*)[3]"},
        {"long (&a)[3]", "long(&)[3]"},
        {"long (&a)[3][6]", "long(&)[3][6]"},
        // A template argument stays an array
        {"A<int[]>", "A<int[]>"},
        {"A<int[3]>", "A<int[3]>"},
        {"A<int (*[5])[1]>", "A<int(*[5])[1]>"},
        // References and pointers to members
        {"long*& x", "long*&"},
        {"long*&& x", "long*&&"},
        {"long* C::* x", "long*C::*"},
        {"long C::** x", "longC::**"},
        {"long C::* x[2]", "longC::**"},
        {"long (C::*x)[2]", "long(C::*)[2]"},
        {"int (lib::C::*x)(long)", "int(lib::C::*)(long)"},
        // Functions
        {"int (**g)(long)", "int(**)(long)"},
        {"int* (*g)(long)", "int*(*)(long)"},
        {"int (*g[3])(long)", "int(**)(long)"},
        {"int* g(long)", "int*(long)"},
        {"int C::* g(long)", "intC::*(long)"},
        {"int (*(*g)(long))(char)", "int(*(*)(long))(char)"},
        {"A<int(long)>", "A<int(long)>"},
        {"A<int(B)>", "A<int(B)>"},
        {"A<int(B(C))>", "A<int(B(C))>"},
        {"A<int(int(B))>", "A<int(int(B))>"},
        {"T (*(x))", "T*"},
        // Expressions that start like a type
        {"A<N * 2>", "A<N * 2>"},
        {"A<b & *p>", "A<b & *p>"},
        {"A<b && *p>", "A<b && *p>"},
        {"A<b && &c>", "A<b && &c>"},
        {"A<int C::*(long)>", "A<intC::*(long)>"},
        {"A<void (*[4])()>", "A<void(*[4])()>"},
        {"int (*g)(long)", "int(*)(long)"},
        {"int g(long)", "int(long)"}};
    for (Case const& c: cases)
    {
        Expected<ParsedRef> const ref =
            parse<ParsedRef>("f(" + std::string(c.written) + ")");
        BOOST_TEST(ref.has_value());
        MRDOCS_CHECK_OR_CONTINUE(ref);
        BOOST_TEST(ref->FunctionParameters.size() == 1u);
        MRDOCS_CHECK_OR_CONTINUE(ref->FunctionParameters.size() == 1u);
        BOOST_TEST(toString(*ref->FunctionParameters.front()) == c.type);
    }
    Expected<ParsedRef> const array = parse<ParsedRef>("f(long x[])");
    BOOST_TEST(array.has_value());
    BOOST_TEST(array->FunctionParameters.front()->isPointer());
    Expected<ParsedRef> const pack = parse<ParsedRef>("f(Args&&... args)");
    BOOST_TEST(pack.has_value());
    BOOST_TEST(pack->FunctionParameters.front()->isRValueReference());
    BOOST_TEST(pack->FunctionParameters.front()->IsPackExpansion);
    for (std::string_view const text: {"f(T (...x))", "f(T* (...x))"})
    {
        Expected<ParsedRef> const inner = parse<ParsedRef>(text);
        BOOST_TEST(inner.has_value());
        BOOST_TEST(!inner->FunctionParameters.front()->isFunction());
        BOOST_TEST(inner->FunctionParameters.front()->IsPackExpansion);
    }
    ok("f(T (...x)[3])");
    ok("f(int (...))"); // a function with variadic parameters
    // No argument after the comma
    fail("A<int,>");
    fail("A<int, >");
    fail("A<int,>::call");
    fail("f(long& x[3])"); // no array holds references
    fail("f(long x[3](int))"); // nor functions
    fail("f(long x(int)[3])"); // no function returns an array
    fail("f(long (*x)");
    fail("f(long (*x[3)");
    fail("f(long (*x]))");
}

// An unparsable name, whatever its length, is an error and not a crash.
void
testLongUnparsableNames()
{
    for (std::size_t length: {254u, 255u, 256u, 257u, 300u, 512u})
    {
        std::string const name = std::string(length - 3, 'a') + "::1";
        Expected<ParsedRef> const ref = parse<ParsedRef>(name);
        BOOST_TEST(!ref.has_value());
        BOOST_TEST(name.size() == length);
    }
}

// The parameter types of a parsed reference, one per line.
static std::string
parameterTypes(std::string_view text)
{
    Expected<ParsedRef> const ref = parse<ParsedRef>(text);
    if (!ref)
    {
        return "(not parsed)";
    }
    std::string types;
    for (auto const& parameter: ref->FunctionParameters)
    {
        types += toString(*parameter);
        types += '\n';
    }
    return types;
}

// A default argument is read and dropped, so the reference is the same as
// the one written without it.
void
testDefaultArguments()
{
    std::pair<std::string_view, std::string_view> const cases[] = {
        {"f(int a = 0)", "f(int a)"},
        {"f(int a=0, std::map<int, int> m = {})",
            "f(int a, std::map<int, int> m)"},
        {"f(char c = ',')", "f(char c)"},
        {"f(char c = ')', int)", "f(char c, int)"},
        {"f(char const* s = \"a,b)\\\"\")", "f(char const* s)"},
        {"f(int n = 1'000, int)", "f(int n, int)"},
        {"f(void (*g)(int) = nullptr)", "f(void (*g)(int))"},
        {"f(int = 0)", "f(int)"},
        {"f(int a = std::pair<int, int>().first)", "f(int a)"},
        {"f(std::pair<int, int> p = std::pair<int, int>(), int)",
            "f(std::pair<int, int> p, int)"},
        {"f(bool b = a < c, int d = e > g)", "f(bool b, int d)"},
        {"f(int a = x << 2, int b = p->x)", "f(int a, int b)"},
        {"f(int a = i<n)", "f(int a)"},
        {"f(int a = i<-1)", "f(int a)"},
        {"f(x<N >= 4> a, int b = i<n)", "f(x<N >= 4> a, int b)"},
        {"f(int a = i<n, std::map<int, int> m)",
            "f(int a, std::map<int, int> m)"}};
    for (auto const& [written, bare]: cases)
    {
        std::string const read = parameterTypes(written);
        std::string const expected = parameterTypes(bare);
        BOOST_TEST(read == expected);
        BOOST_TEST(read != "(not parsed)");
    }
    fail("f(int a =)");
    fail("f(int a = (1)");
    fail("f(int a = 1]");
    fail("f(int a = '1)");
    fail("f(int a = 0");
    // After a comparison, a `<` opens no list
    fail("f(int a = i<n && x<int, int>::v)");
}

// An expression that holds a `>` or a separator is one template argument.
void
testExpressionTemplateArguments()
{
    for (std::string_view const written: {"(a > b)", "a >= b", "x << 2",
             "','", "'>'", "\"x,y\"", "p->x", "{1,2}"})
    {
        std::string const text = "box<" + std::string(written) + ">";
        Expected<ParsedRef> const ref = parse<ParsedRef>(text);
        BOOST_TEST(ref.has_value());
        if (!ref)
        {
            continue;
        }
        auto const& arguments = ref->Components.front().TemplateArguments;
        BOOST_TEST(arguments.size() == 1);
        BOOST_TEST(arguments.front()->isConstant());
        std::string const read(
            arguments.front()->asConstant().Value.Written);
        BOOST_TEST(read == written);
    }
}

// A text is read as one template argument only when it is read whole.
void
testOneTemplateArgument()
{
    Expected<detail::ParsedRefTemplateArgument> const type =
        parse<detail::ParsedRefTemplateArgument>("const char*");
    BOOST_TEST(type.has_value());
    BOOST_TEST(type->Value->isType());
    Expected<detail::ParsedRefTemplateArgument> const value =
        parse<detail::ParsedRefTemplateArgument>("N + 1");
    BOOST_TEST(value.has_value());
    BOOST_TEST(value->Value->isConstant());
    for (std::string_view const text:
         {"int, long", "int>", "a> b", "", "a <="})
    {
        BOOST_TEST(!parse<detail::ParsedRefTemplateArgument>(text).has_value());
    }
}

// `>=` closes the list of a parameter type, where the `=` starts a default
// argument, unless a `>` after it closes the list instead.
void
testGreaterEqual()
{
    std::pair<std::string_view, std::string_view> const cases[] = {
        {"f(std::enable_if_t< C, int >=0, int b=1)",
            "f(std::enable_if_t<C, int>, int)"},
        {"f(std::vector< int >=std::vector< int >(), int b)",
            "f(std::vector<int>, int)"},
        {"f(std::function< void(int) >=nullptr, int b)",
            "f(std::function<void(int)>, int)"},
        {"f(std::enable_if_t< C, int >=0, int b = x > y)",
            "f(std::enable_if_t<C, int>, int)"},
        {"f(x<N == 1 >=0, int b)", "f(x<N == 1>, int)"},
        {"f(x<size_v<T> >= 4> a)", "f(x<size_v<T> >= 4>)"},
        {"f(x<N >= 2, int> a)", "f(x<N >= 2, int>)"},
        {"f(x<N >= 2, M == 3> a)", "f(x<N >= 2, M == 3>)"},
        {"f(x<N >= 2, M != 3> a, int)", "f(x<N >= 2, M != 3>, int)"}};
    for (auto const& [written, bare]: cases)
    {
        std::string const read = parameterTypes(written);
        std::string const expected = parameterTypes(bare);
        BOOST_TEST(read == expected);
        BOOST_TEST(read != "(not parsed)");
    }
    for (std::string_view const text:
         {"x<size_v<T> >= 4>", "x<size_v<T> >= 4, int>::m"})
    {
        Expected<ParsedRef> const ref = parse<ParsedRef>(text);
        BOOST_TEST(ref.has_value());
        if (!ref)
        {
            continue;
        }
        auto const& argument = ref->Components.front().TemplateArguments.front();
        BOOST_TEST(argument->isConstant());
        std::string const read(argument->asConstant().Value.Written);
        BOOST_TEST(read == "size_v<T> >= 4");
    }
    // A spaced `>=` after a `,` is an operator, and starts no default
    Expected<ParsedRef> const two =
        parse<ParsedRef>("f(x<N >= 4, M >= 3> a)");
    BOOST_TEST(two.has_value());
    if (two)
    {
        NamedType const& named = two->FunctionParameters.front()->asNamed();
        auto const& specialization =
            static_cast<SpecializationName const&>(*named.Name);
        BOOST_TEST(specialization.TemplateArgs.size() == 2u);
    }
    // A `::` needs a name after it, except before the `*` of a pointer to
    // member
    fail("f(a::)");
    fail("f(C::*)");
    fail("S::operator a::");
    ok("f(int C::*)");
    ok("f(int a::b::* p)");
    fail("f(int == 0)");
    fail("f(int a == b)");
    fail("f(void = 0)");
    ok("f(void* = 0)");
    ok("x<operator->");
    ok("x<operator->>");
    ok("x<&T::operator->, 1>");
}

// The operand of a noexcept is in the parentheses right after it.
void
testNoexceptOperand()
{
    for (std::string_view const text:
         {"f(int x) noexcept -> decltype(g(x))",
             "f(int x) noexcept requires (C< T >)"})
    {
        ParsedRef ref;
        parse(text.data(), text.data() + text.size(), ref);
        BOOST_TEST(ref.HasFunctionParameters);
        BOOST_TEST(ref.ExceptionSpec.Operand.empty());
    }
}

// A dynamic exception specification that names types is read and dropped.
void
testDynamicExceptionSpecification()
{
    for (std::string_view const text:
         {"f() throw (E, std::bad_alloc)", "f() const throw(E)",
             "f(T x=c ? y : throw (E()))"})
    {
        Expected<ParsedRef> const ref = parse<ParsedRef>(text);
        BOOST_TEST(ref.has_value());
        if (ref)
        {
            BOOST_TEST(ref->ExceptionSpec.Implicit);
        }
    }
    std::string const types = parameterTypes("f(T x=c ? y : throw (E()))");
    BOOST_TEST(types == "T\n");
    fail("f() throw");
    fail("f() throw (E");
}

// Parse a text and check that it takes a time linear in its length, with a
// bound of processor time far above what that needs.
static void
parseInTime(std::string const& text)
{
    std::clock_t const before = std::clock();
    ParsedRef ref;
    parse(text.data(), text.data() + text.size(), ref);
    std::clock_t const elapsed = std::clock() - before;
    BOOST_TEST(elapsed < 2 * CLOCKS_PER_SEC);
}

// C++ has no array of references or functions, and no function returns an array
// or a function.
void
testDeclaratorsThatNoTypeHas()
{
    ok("f(int (&x)[2])");
    fail("f(int &x[2])");
    fail("f(int &&x[2])");
    fail("f(int x[2](int))");
    ok("f(int (*x)(int))");
    fail("f(int x(int)[2])");
    fail("f(int x(int)(int))");
    fail("f(int x[)");
    fail("f(int (x)");
    fail("f(int (*x)(int)");
}

// Lists that fail inside one another are not read again at every level, and
// an opener with no partner is looked for only once.
void
testTimeOfUnbalancedTexts()
{
    for (std::string_view const unit:
         {"y<a >=0,", "a<=0,", "a<'>',", "a<b->c,", "y<(a>b),"})
    {
        std::string text = "x<";
        for (int i = 0; i != 64; ++i)
        {
            text += unit;
        }
        parseInTime(text);
        parseInTime(text + "1>");
    }
    std::pair<std::string_view, std::string_view> const long_texts[] = {
        {"x<", "("}, {"x<", "(,"}, {"f(int a=", "a<"},
        {"f(int a=", "1'"}, {"x<", "a<=,"}, {"x<", "a >=0,"},
        {"x<", "'"}, {"f(int a=", "\"("}, {"f(", "a::"}};
    for (auto const& [start, unit]: long_texts)
    {
        std::string text(start);
        while (text.size() < 16000)
        {
            text += unit;
        }
        parseInTime(text);
    }
}

// A default argument with many comparisons is read once.
void
testTimeOfComparisonsInDefaultArgument()
{
    std::string comparisons = "f(int a = ";
    while (comparisons.size() < 16000)
    {
        comparisons += "i<";
    }
    for (std::string const& text: {comparisons + "n)", comparisons + "n>)"})
    {
        parseInTime(text);
        BOOST_TEST(parse<ParsedRef>(text).has_value());
    }
}

// The class of a pointer to member in parentheses is parsed once at each level.
void
testTimeOfNestedMemberPointers()
{
    std::string type = "int";
    for (int i = 0; i != 40; ++i)
    {
        type = "int(a<" + type + ">::*)";
    }
    std::string const text = "f(" + type + ")";
    parseInTime(text);
    BOOST_TEST(parse<ParsedRef>(text).has_value());
}

void
run()
{
    testTimeOfNestedMemberPointers();
    testGreaterEqual();
    testNoexceptOperand();
    testDynamicExceptionSpecification();
    testTimeOfUnbalancedTexts();
    testTimeOfComparisonsInDefaultArgument();
    testDefaultArguments();
    testExpressionTemplateArguments();
    testOneTemplateArgument();
    testLongUnparsableNames();
    testComponents();
    testFunctionParameters();
    testParameterDeclarationSpecifiers();
    testParameterDeclarators();
    testMainFunctionQualifiers();
    testTemplateArguments();
    testNameAfterIntegerSpecifiers();
    testArrayAndFunctionTypes();
    testDeclaratorsThatNoTypeHas();
}

};

TEST_SUITE(
    ParseRef_test,
    "clang.mrdocs.ParseRef");

} // mrdocs
