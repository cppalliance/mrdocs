//
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_DYNAMICACCESSOR_HPP
#define MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_DYNAMICACCESSOR_HPP

#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace mrdocs::detail {

/*  Satisfied when a `DynamicAccessor<T>` can hold an `Accessor`.

    @li `read()` returns a pointer to the value, or `nullptr` when it is gone.
    @li `write(change)` calls `change` with the value, and throws when the value
    is gone.

    It asks for less than `value_accessor`, which a proxy needs. The class
    has no `value_type`, and `DynamicAccessor` makes the accessors of its
    children.
*/
template <class Accessor, class T>
concept accessor_of =
    std::move_constructible<Accessor> &&
    requires(
        Accessor const& accessor, std::function<void(T&)> const& change)
    {
        { accessor.read() } -> std::convertible_to<T const*>;
        accessor.write(change);
    };

/*  An accessor that finds its value for each use, where `PointerAccessor` keeps a pointer.

    Neither the value nor its children need a stable address. For example, the
    functions in a vector move when the vector grows:

        std::vector<Function> functions = {{{{"a"}}}};

        // Finds the first function, wherever the vector has it now
        struct FirstFunctionAccessor
        {
            // Return its current address
            Function const* read() const { return &functions[0]; }

            // Call `change` with the function, then update what depends on it
            void write(std::invocable<Function&> auto const& change) const
            {
                change(functions[0]);
                updateNameIndex();
            }
        };

        DynamicAccessor<Function> const function(FirstFunctionAccessor{});
        DynamicAccessor<Param> const param = makeChildAccessor(
            function, [](auto& parent) { return &parent.params[0]; });

        functions.resize(100);            // moves the function
        functions[0].params.resize(100);  // moves its parameter

        // Finds both again, and updates the index
        param.write([](Param& p) { p.name = "x"; });

    The accessors form a hierarchy. A write to `param` goes up to
    `FirstFunctionAccessor::write`, so the index is updated at any depth.

    A script needs this for the symbols of a corpus. It can delete a symbol, or
    make its lists grow, while it keeps an object of a parameter, and every
    write has to go through `Corpus::modify`.
*/
template <class T>
class DynamicAccessor
{
    static_assert(std::is_object_v<T> && !std::is_const_v<T>);

    // An accessor of any class
    struct AnyAccessor
    {
        virtual ~AnyAccessor() = default;
        virtual T const* read() const = 0;
        virtual void write(std::function<void(T&)> const& change) const = 0;
    };

    template <accessor_of<T> Accessor>
    struct StoredAccessor final : AnyAccessor
    {
        Accessor accessor;

        explicit
        StoredAccessor(Accessor stored)
            : accessor(std::move(stored))
        {
        }

        T const*
        read() const override
        {
            return accessor.read();
        }

        void
        write(std::function<void(T&)> const& change) const override
        {
            accessor.write(change);
        }
    };

    // The copies share it, since it never changes
    std::shared_ptr<AnyAccessor const> accessor_;

public:
    using value_type = T;
    static constexpr bool writable = true;

    // The first condition is there for the copies. Without it, Clang 18 asks
    // whether a `DynamicAccessor` satisfies `accessor_of`, which depends on this
    // constructor
    template <class Accessor>
    requires (!std::same_as<Accessor, DynamicAccessor>) &&
        accessor_of<Accessor, T>
    explicit
    DynamicAccessor(Accessor accessor)
        : accessor_(std::make_shared<StoredAccessor<Accessor> const>(
            std::move(accessor)))
    {
    }

    // Return a pointer to the value, or null when it is gone. The next write
    // can invalidate the pointer
    T const*
    read() const
    {
        return accessor_->read();
    }

    // Call `change` with the value. Throws when the value is gone
    void
    write(std::function<void(T&)> const& change) const
    {
        accessor_->write(change);
    }
};

} // mrdocs::detail

#endif // MRDOCS_LIB_DETAIL_CORPUS_CORPUSOBJECT_DYNAMICACCESSOR_HPP
