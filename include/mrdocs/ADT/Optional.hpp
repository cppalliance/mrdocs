//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_ADT_OPTIONAL_HPP
#define MRDOCS_API_ADT_OPTIONAL_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/ADT/Nullable.hpp>
#include <mrdocs/Support/TypeTraits/Concepts.hpp>
#include <compare>
#include <concepts>
#include <optional>
#include <type_traits>
#include <utility>

namespace mrdocs {

template <class T>
class Optional;

namespace detail {
template <typename T, typename U>
using ConvertsFromAnyCvRef = std::disjunction<
    std::is_constructible<T, U&>,
    std::is_convertible<U&, T>,
    std::is_constructible<T, U>,
    std::is_convertible<U, T>,
    std::is_constructible<T, U const&>,
    std::is_convertible<U const&, T>,
    std::is_constructible<T, U const>,
    std::is_convertible<U const, T>>;

template <typename T, typename U>
using ConvertsFromOptional = ConvertsFromAnyCvRef<T, Optional<U>>;

template <typename T, typename U>
using AssignsFromOptional = std::disjunction<
    std::is_assignable<T&, Optional<U> const&>,
    std::is_assignable<T&, Optional<U>&>,
    std::is_assignable<T&, Optional<U> const&&>,
    std::is_assignable<T&, Optional<U>&&>>;

template<typename T>
inline constexpr bool isOptionalV = false;

template<typename T>
inline constexpr bool isOptionalV<Optional<T>> = true;

template<typename T>
inline constexpr bool isOptionalV<Optional<T&>> = true;
}

/** A compact optional that automatically uses nullable_traits<T> when
    available.

    Design
    - If nullable_traits<T> exists, the null state is encoded inside T
      (via sentinel or clearable-empty semantics). Storage is exactly one T.
    - Otherwise, this falls back to std::optional<T> and uses its discriminator.

    This single implementation uses a conditional storage type plus if constexpr
    on has_nullable_traits_v<T> to select the appropriate behavior at compile
    time.
*/
template <class T>
class Optional {
    using storage_t = std::conditional_t<
        has_nullable_traits_v<T>, T, std::optional<T>>;

    static constexpr bool uses_nullable_traits = has_nullable_traits_v<T>;

    template<typename From, typename = std::remove_cv_t<T>>
    static constexpr bool NotConstructingBoolFromOptional
        = true;

    template <typename From>
    static constexpr bool NotConstructingBoolFromOptional<From, bool>
        = !detail::isOptionalV<std::remove_cvref_t<From>>;

    template<typename From, typename = std::remove_cv_t<T>>
    static constexpr bool ConstructFromContainedValue
        = !detail::ConvertsFromOptional<T, From>::value;

    template<typename From>
    static constexpr bool ConstructFromContainedValue<From, bool>
        = true;

    storage_t s_;

public:
    /** Value type stored by this Optional.
    */
    using value_type = T;

    /// Default-constructs to the “null” state.
    constexpr Optional() noexcept(default_ctor_noex_())
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                return storage_t(nullable_traits<T>::null());
            } else
            {
                return storage_t(std::nullopt);
            }
        }())
    {}

    /** Construct from std::nullopt
    */
    constexpr Optional(std::nullopt_t) noexcept(default_ctor_noex_())
        : Optional() {}

    /// Copy constructor
    constexpr Optional(Optional const&) = default;

    /// Move constructor
    constexpr Optional(Optional&&) = default;

    /** Construct from a value.

        @param u The value to store. It must be convertible to T.
    */
    template <typename U = std::remove_cv_t<T>>
    requires(!std::is_same_v<Optional, std::remove_cvref_t<U>>)
            && (!std::is_same_v<std::in_place_t, std::remove_cvref_t<U>>)
            && std::is_constructible_v<T, U>
            && NotConstructingBoolFromOptional<U>
    constexpr explicit(!std::is_convertible_v<U, T>)
    Optional(U&& u) noexcept(std::is_nothrow_constructible_v<T, U>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                return storage_t(static_cast<T>(std::forward<U>(u)));
            } else
            {
                return storage_t(std::forward<U>(u));
            }
        }())
    {}

    /** Construct from another Optional with a convertible contained value.

        @param t Source optional.
    */
    template <typename U>
    requires(!std::is_same_v<T, U>) && std::is_constructible_v<T, U const&>
            && ConstructFromContainedValue<U>
    constexpr explicit(!std::is_convertible_v<U const&, T>)
    Optional(Optional<U> const& t) noexcept(std::is_nothrow_constructible_v<T, U const&>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                if (t)
                    return storage_t(static_cast<T>(*t));
                else
                    return storage_t(nullable_traits<T>::null());
            } else
            {
                if (t)
                    return storage_t(*t);
                else
                    return storage_t(std::nullopt);
            }
        }())
    {}

    /** Construct from another Optional rvalue with a convertible value.

        @param t Source optional.
    */
    template <typename U>
    requires(!std::is_same_v<T, U>)
            && std::is_constructible_v<T, U> && ConstructFromContainedValue<U>
    constexpr explicit(!std::is_convertible_v<U, T>)
    Optional(Optional<U>&& t) noexcept(std::is_nothrow_constructible_v<T, U>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                if (t)
                    return storage_t(static_cast<T>(std::move(*t)));
                else
                    return storage_t(nullable_traits<T>::null());
            } else
            {
                if (t)
                    return storage_t(std::move(*t));
                else
                    return storage_t(std::nullopt);
            }
        }())
    {}

    /** Construct from std::optional lvalue with convertible value.

        @param t Source optional.
    */
    template <typename U>
    requires
        std::is_constructible_v<T, U const&> &&
        ConstructFromContainedValue<U>
    constexpr explicit(!std::is_convertible_v<U const&, T>)
    Optional(std::optional<U> const& t) noexcept(std::is_nothrow_constructible_v<T, U const&>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                if (t)
                    return storage_t(static_cast<T>(*t));
                else
                    return storage_t(nullable_traits<T>::null());
            } else
            {
                if (t)
                    return storage_t(*t);
                else
                    return storage_t(std::nullopt);
            }
        }())
    {}

    /** Construct from std::optional rvalue with convertible value.

        @param t Source optional.
    */
    template <typename U>
    requires
        std::is_constructible_v<T, U> &&
        ConstructFromContainedValue<U>
    constexpr explicit(!std::is_convertible_v<U, T>)
    Optional(std::optional<U>&& t) noexcept(std::is_nothrow_constructible_v<T, U>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                if (t)
                    return storage_t(static_cast<T>(std::move(*t)));
                else
                    return storage_t(nullable_traits<T>::null());
            } else
            {
                if (t)
                    return storage_t(std::move(*t));
                else
                    return storage_t(std::nullopt);
            }
        }())
    {}

    /** In-place construct the contained value.

        @param args Arguments forwarded to T's constructor.
    */
    template <typename... Args>
    requires std::is_constructible_v<T, Args...>
    explicit constexpr
    Optional(std::in_place_t, Args&&... args)
        noexcept(std::is_nothrow_constructible_v<T, Args...>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                return storage_t(T(std::forward<Args>(args)...));
            } else
            {
                return storage_t(std::in_place, std::forward<Args>(args)...);
            }
        }())
    {}

    /** In-place construct the contained value from an initializer list.

        @param il Initializer list forwarded to T's constructor.
        @param args Additional arguments forwarded to T's constructor.
    */
    template <typename U, typename... Args>
    requires std::is_constructible_v<T, std::initializer_list<U>&, Args...>
    explicit constexpr Optional(
        std::in_place_t, std::initializer_list<U> il, Args&&... args)
        noexcept(std::is_nothrow_constructible_v<T, std::initializer_list<U>&, Args...>)
        : s_([&] {
            if constexpr (uses_nullable_traits)
            {
                return storage_t(T(il, std::forward<Args>(args)...));
            } else
            {
                return storage_t(std::in_place, il, std::forward<Args>(args)...);
            }
        }())
    {}

    /** Copy assignment.
        @return *this.
    */
    constexpr Optional&
    operator=(Optional const&) = default;

    /** Move assignment.
        @return *this.
    */
    constexpr Optional&
    operator=(Optional&&) = default;

    /** Reset to disengaged state from nullptr tag.
        @return *this.
    */
    constexpr Optional&
    operator=(std::nullptr_t) noexcept(reset_noex_())
    {
        reset();
        MRDOCS_ASSERT(!has_value());
        return *this;
    }

    /** Assign from a value.

        @param u The value to store. It must be convertible to T.
    */
    template <typename U = std::remove_cv_t<T>>
    requires(!std::is_same_v<Optional, std::remove_cvref_t<U>>)
            && std::is_constructible_v<T, U> && std::is_assignable_v<T&, U>
    constexpr Optional&
    operator=(U&& u) noexcept(
        std::is_nothrow_constructible_v<T, U> &&
        std::is_nothrow_assignable_v <T&, U>)
    {
        if constexpr (uses_nullable_traits)
        {
            s_ = std::forward<U>(u);
        }
        else
        {
            s_ = std::forward<U>(u);
        }
        return *this;
    }

    /** Assign from another Optional with convertible contained value.
        @param u Source optional.
    */
    template<typename U>
    requires (!std::is_same_v<T, U>)
            && std::is_constructible_v<T, const U&>
            && std::is_assignable_v<T&, const U&>
            && (!detail::ConvertsFromOptional<T, U>::value)
            && (!detail::AssignsFromOptional<T, U>::value)
    constexpr Optional&
    operator=(const Optional<U>& u) noexcept(
        std::is_nothrow_constructible_v<T, U const&>
        && std::is_nothrow_assignable_v<T&, U const&>)
    {
        if (u)
        {
            if constexpr (uses_nullable_traits)
            {
                s_ = *u;
            }
            else
            {
                s_ = *u;
            }
        }
        else
        {
            reset();
        }
        return *this;
    }

    /** Assign from std::optional lvalue with convertible value.

        @param u Source optional.
    */
    template<typename U>
    requires (!std::is_same_v<T, U>)
            && std::is_constructible_v<T, const U&>
            && std::is_assignable_v<T&, const U&>
            && (!detail::ConvertsFromOptional<T, U>::value)
            && (!detail::AssignsFromOptional<T, U>::value)
    constexpr Optional&
    operator=(std::optional<U> const& u) noexcept(
        std::is_nothrow_constructible_v<T, U const&>
        && std::is_nothrow_assignable_v<T&, U const&>)
    {
        if (u)
        {
            if constexpr (uses_nullable_traits)
            {
                s_ = *u;
            }
            else
            {
                s_ = *u;
            }
        }
        else
        {
            reset();
        }
        return *this;
    }

    /** Assign from another Optional rvalue with convertible contained value.
        @param u Source optional.
    */
    template<typename U>
    requires (!std::is_same_v<T, U>)
            && std::is_constructible_v<T, U>
            && std::is_assignable_v<T&, U>
            && (!detail::ConvertsFromOptional<T, U>::value)
            && (!detail::AssignsFromOptional<T, U>::value)
    constexpr Optional&
    operator=(Optional<U>&& u) noexcept(
        std::is_nothrow_constructible_v<T, U>
        && std::is_nothrow_assignable_v<T&, U>)
    {
        if (u)
        {
            if constexpr (uses_nullable_traits)
            {
                s_ = std::move(*u);
            }
            else
            {
                s_ = std::move(*u);
            }
        }
        else
        {
            reset();
        }
        return *this;
    }

    /** Assign from std::optional rvalue with convertible value.

        @param u Source optional.
    */
    template<typename U>
    requires (!std::is_same_v<T, U>)
            && std::is_constructible_v<T, U>
            && std::is_assignable_v<T&, U>
            && (!detail::ConvertsFromOptional<T, U>::value)
            && (!detail::AssignsFromOptional<T, U>::value)
    constexpr Optional&
    operator=(std::optional<U>&& u) noexcept(
        std::is_nothrow_constructible_v<T, U>
        && std::is_nothrow_assignable_v<T&, U>)
    {
        if (u)
        {
            if constexpr (uses_nullable_traits)
            {
                s_ = std::move(*u);
            }
            else
            {
                s_ = std::move(*u);
            }
        }
        else
        {
            reset();
        }
        return *this;
    }

    /** Reset to the null state. *
    */
    constexpr void
    reset() noexcept(reset_noex_())
    {
        if constexpr (uses_nullable_traits)
        {
            nullable_traits<T>::make_null(s_);
        }
        else
        {
            s_.reset();
        }
        MRDOCS_ASSERT(!has_value());
    }

    /** In-place construct a new value, replacing any existing one.

        @param args The arguments to forward to T's constructor.

        @return A reference to the newly constructed value.
    */
    template <class... Args>
    requires std::is_constructible_v<T, Args...>
    constexpr value_type&
    emplace(Args&&... args) noexcept(
        std::is_nothrow_constructible_v<T, Args...>)
    {
        if constexpr (uses_nullable_traits)
        {
            s_ = T(std::forward<Args>(args)...);
            return s_;
        }
        else
        {
            return s_.emplace(std::forward<Args>(args)...);
        }
    }

    /** Determine if the value is inlined via nullable traits.

        This is a compile-time property of T. If nullable_traits<T> is not
        specialized, this function returns false to indicate that the
        optional uses std::optional<T> as storage with an extra discriminator.
        If nullable_traits<T> is specialized, this function returns true
        to suggest that the null state is encoded inside T and no extra
        storage is used.

        @return `true` if the optional uses nullable_traits<T> for storage.
    */
    static constexpr bool
    is_inlined() noexcept
    {
        return uses_nullable_traits;
    }

    /** True if engaged (contains a value).

        @return `true` if the optional contains a value.
    */
    constexpr bool
    has_value() const noexcept(has_value_noex_())
    {
        if constexpr (uses_nullable_traits)
        {
            return !nullable_traits<T>::is_null(s_);
        }
        else
        {
            return s_.has_value();
        }
    }

    /** Contextual bool.
    */
    constexpr explicit
    operator bool() const noexcept(noexcept(this->has_value()))
    {
        return has_value();
    }

    /** Return the contained value, or throw `std::bad_optional_access`.

        Unlike `operator*`, which asserts that a value is present, this
        function throws when the optional is empty, in every build.

        @return A reference to the contained value.

        @throws std::bad_optional_access When the optional is empty.
    */
    constexpr value_type&
    value() &
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        if constexpr (uses_nullable_traits)
        {
            return s_;
        }
        else
        {
            return *s_;
        }
    }

    /// @copydoc value() &
    constexpr value_type const&
    value() const&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        if constexpr (uses_nullable_traits)
        {
            return s_;
        }
        else
        {
            return *s_;
        }
    }

    /// @copydoc value() &
    constexpr value_type&&
    value() &&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        if constexpr (uses_nullable_traits)
        {
            return std::move(s_);
        }
        else
        {
            return std::move(*s_);
        }
    }

    /// @copydoc value() &
    constexpr value_type const&&
    value() const&&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        if constexpr (uses_nullable_traits)
        {
            return std::move(s_);
        }
        else
        {
            return std::move(*s_);
        }
    }

    /** Return the contained value as a new `value_type`, or `default_value` when there is none.

        A value that the nullable traits of `T` count as empty, such as the
        empty `std::string`, takes the fallback too.

        # Example
        @code{.cpp}
        Optional<std::string> empty{ "" };
        std::string const value = empty.value_or("fallback");
        assert(value == "fallback");
        @endcode

        @param default_value The value to use when there is no contained
        value.
    */
    template <class U>
    requires std::convertible_to<U, value_type>
    constexpr value_type
    value_or(U&& default_value) const&
    {
        return has_value()
            ? **this
            : static_cast<value_type>(std::forward<U>(default_value));
    }

    /** Return the contained value, moved out, or `default_value` when there is none.

        An rvalue optional takes this overload, including one that is not
        named: `std::move(o).value_or("fallback")`.

        @param default_value The value to use when there is no contained
        value.
    */
    template <class U>
    requires std::convertible_to<U, value_type>
    constexpr value_type
    value_or(U&& default_value) &&
    {
        return has_value()
            ? std::move(**this)
            : static_cast<value_type>(std::forward<U>(default_value));
    }

    /** Pointer-like access.

        @return A pointer to the contained value.
    */
    constexpr value_type*
    operator->() noexcept
    {
        if constexpr (uses_nullable_traits)
        {
            return std::addressof(s_);
        }
        else
        {
            MRDOCS_ASSERT(has_value());
            return std::addressof(*s_);
        }
    }

    /// @copydoc operator->() noexcept
    constexpr value_type const*
    operator->() const noexcept
    {
        if constexpr (uses_nullable_traits)
        {
            return std::addressof(s_);
        }
        else
        {
            MRDOCS_ASSERT(has_value());
            return std::addressof(*s_);
        }
    }

    /** Dereference-like access.

        The precondition is `has_value()`. Use `value()` for a checked
        access that throws when the optional is empty.

        @return A reference to the contained value.
    */
    constexpr value_type&
    operator*() noexcept
    {
        if constexpr (uses_nullable_traits)
        {
            return s_;
        }
        else
        {
            MRDOCS_ASSERT(has_value());
            return *s_;
        }
    }

    /// @copydoc operator*() noexcept
    constexpr value_type const&
    operator*() const noexcept
    {
        if constexpr (uses_nullable_traits)
        {
            return s_;
        }
        else
        {
            MRDOCS_ASSERT(has_value());
            return *s_;
        }
    }

private:
    // --- noexcept helpers (avoid instantiating both branches) ---
    static consteval bool default_ctor_noex_()
    {
        if constexpr (uses_nullable_traits)
            return noexcept(nullable_traits<T>::null());
        else
            return noexcept(storage_t{}); // std::optional<T>{} is noexcept
    }

    static consteval bool reset_noex_()
    {
        if constexpr (uses_nullable_traits)
            return noexcept(nullable_traits<T>::make_null(std::declval<T&>()));
        else
            return noexcept(std::declval<std::optional<T>&>().reset());
    }

    static consteval bool has_value_noex_()
    {
        if constexpr (uses_nullable_traits)
            return noexcept(nullable_traits<T>::is_null(std::declval<T const&>()));
        else
            return noexcept(std::declval<std::optional<T> const&>().has_value());
    }
};

namespace detail {
template <typename T>
using OptionalRelOpT = std::enable_if_t<std::is_convertible_v<T, bool>, bool>;

template <typename T, typename U>
using OptionalEqT = OptionalRelOpT<
    decltype(std::declval<T const&>() == std::declval<U const&>())>;

template <typename T, typename U>
using OptionalNeT = OptionalRelOpT<
    decltype(std::declval<T const&>() != std::declval<U const&>())>;

template <typename T, typename U>
using OptionalLtT = OptionalRelOpT<
    decltype(std::declval<T const&>() < std::declval<U const&>())>;

template <typename T, typename U>
using OptionalGtT = OptionalRelOpT<
    decltype(std::declval<T const&>() > std::declval<U const&>())>;

template <typename T, typename U>
using OptionalLeT = OptionalRelOpT<
    decltype(std::declval<T const&>() <= std::declval<U const&>())>;

template <typename T, typename U>
using OptionalGeT = detail::OptionalRelOpT<
    decltype(std::declval<T const&>() >= std::declval<U const&>())>;

template <typename T>
concept isDerivedFromOptional = requires(T const& t) {
    []<typename U>(Optional<U> const&) {
    }(t);
};

} // namespace detail

/** Optional reference wrapper that never owns storage.

    Stores a pointer to an externally owned object; the disengaged state is nullptr.
*/
template <class T>
class Optional<T&> {
    T* p_ = nullptr;

    template <class U>
    static constexpr bool ok_bind_v
        = std::is_constructible_v<T&, U>
          && !reference_constructs_from_temporary_v<T&, U>;

public:
    /// Referenced value type.
    using value_type = T;

    /// Construct an empty optional reference.
    constexpr
    Optional() noexcept = default;

    /// Copy constructor.
    constexpr
    Optional(Optional const&) noexcept = default;

    /// Move constructor.
    constexpr
    Optional(Optional&&) noexcept = default;

    /// Construct disengaged from std::nullopt.
    constexpr
    Optional(std::nullopt_t) noexcept
        : Optional() {}

    /** Bind to a referenceable object.

        @param u Object to bind to.
    */
    template <class U>
    requires(
        !std::is_same_v<std::remove_cvref_t<U>, Optional> &&
        !std::is_same_v<std::remove_cvref_t<U>, std::in_place_t> &&
        ok_bind_v<U>)
    constexpr
    explicit(!std::is_convertible_v<U, T&>)
    Optional(U&& u)
        noexcept(std::is_nothrow_constructible_v<T&, U>)
    {
        T& r(static_cast<U&&>(u));
        p_ = std::addressof(r);
    }

    /** Construct from another Optional holding a related reference.

        @param rhs Optional to bind to if engaged.
    */
    template <class U>
    requires ok_bind_v<U&>
    constexpr
    explicit(!std::is_convertible_v<U&, T&>)
    Optional(Optional<U>& rhs)
        noexcept(std::is_nothrow_constructible_v<T&, U&>)
    {
        if (rhs)
        {
            p_ = std::addressof(*rhs);
        }
    }

    /** Construct from a const Optional holding a related reference.

        @param rhs Optional to bind to if engaged.
    */
    template <class U>
    requires ok_bind_v<U const&>
    constexpr
    explicit(!std::is_convertible_v<U const&, T&>)
    Optional(Optional<U> const& rhs)
        noexcept(std::is_nothrow_constructible_v<T&, U const&>)
    {
        if (rhs)
        {
            p_ = std::addressof(*rhs);
        }
    }

    /** Construct from std::optional lvalue.

        @param o Source optional to bind if engaged.
    */
    template <class U>
    requires ok_bind_v<U&>
    constexpr
    Optional(std::optional<U>& o)
        noexcept(std::is_nothrow_constructible_v<T&, U&>)
    {
        if (o)
        {
            p_ = std::addressof(*o);
        }
    }

    /** Construct from const std::optional lvalue.

        @param o Source optional to bind if engaged.
    */
    template <class U>
    requires ok_bind_v<U const&>
    constexpr
    Optional(std::optional<U> const& o)
        noexcept(std::is_nothrow_constructible_v<T&, U const&>)
    {
        if (o)
        {
            p_ = std::addressof(*o);
        }
    }

    /// Copy assignment.
    constexpr Optional&
    operator=(Optional const&) noexcept = default;

    /// Move assignment.
    constexpr Optional&
    operator=(Optional&&) noexcept = default;

    /// Reset from std::nullopt.
    constexpr Optional&
    operator=(std::nullopt_t) noexcept
    {
        p_ = nullptr;
        return *this;
    }

    /** Assign from a referenceable value.

        @param u Reference to bind.
        @return *this.
    */
    template <class U>
    requires ok_bind_v<U>
    constexpr Optional&
    operator=(U&& u)
        noexcept(std::is_nothrow_constructible_v<T&, U>)
    {
        T& r(static_cast<U&&>(u));
        p_ = std::addressof(r);
        return *this;
    }

    /** Assign from another Optional reference.

        @param rhs Source optional.
        @return *this.
    */
    template <class U>
    requires ok_bind_v<U&>
    constexpr
    Optional&
    operator=(Optional<U>& rhs)
        noexcept(std::is_nothrow_constructible_v<T&, U&>)
    {
        p_ = rhs ? std::addressof(*rhs) : nullptr;
        return *this;
    }

    /** Assign from a const Optional reference.

        @param rhs Source optional.
        @return *this.
    */
    template <class U>
    requires ok_bind_v<U const&>
    constexpr
    Optional&
    operator=(Optional<U> const& rhs)
        noexcept(std::is_nothrow_constructible_v<T&, U const&>)
    {
        p_ = rhs ? std::addressof(*rhs) : nullptr;
        return *this;
    }

    /** Assign from a movable Optional reference.

        @param rhs Source optional.
        @return *this.
    */
    template <class U>
    requires ok_bind_v<U>
    constexpr
    Optional&
    operator=(Optional<U>&& rhs)
        noexcept(std::is_nothrow_constructible_v<T&, U>)
    {
        p_ = rhs ? std::addressof(*rhs) : nullptr;
        return *this;
    }

    /** Bind to a new referenced value.

        @param u Referenceable value to bind.
        @return Reference to the bound value.
    */
    template <class U>
    requires ok_bind_v<U>
    constexpr
    value_type&
    emplace(U&& u)
        noexcept(std::is_nothrow_constructible_v<T&, U>)
    {
        T& r(static_cast<U&&>(u));
        p_ = std::addressof(r);
        return *p_;
    }

    static
    constexpr
    bool
    /** Return true because Optional<T&> never allocates storage.

        @return `true` always.
    */
    is_inlined() noexcept
    {
        return true;
    }

    constexpr
    bool
    /** Check whether the optional holds a reference.

        @return `true` if engaged.
    */
    has_value() const noexcept
    {
        return p_ != nullptr;
    }

    /** Return true when the optional holds a reference.
    */
    constexpr
    explicit
    operator bool() const noexcept
    {
        return has_value();
    }

    constexpr
    void
    /** Disengage the optional.
    */
    reset() noexcept
    {
        p_ = nullptr;
    }

    constexpr
    value_type*
    /** Return pointer to the referenced object.

        @return Pointer to the bound value.
    */
    operator->() noexcept
    {
        MRDOCS_ASSERT(has_value());
        return p_;
    }

    constexpr
    value_type const*
    /** Return pointer to the referenced object.

        @return Pointer to the bound value.
    */
    operator->() const noexcept
    {
        MRDOCS_ASSERT(has_value());
        return p_;
    }

    constexpr
    value_type&
    /** Dereference the referenced object.

        The precondition is `has_value()`. Use `value()` for a checked
        access that throws when the optional is empty.

        @return Reference to the bound value.
    */
    operator*() noexcept
    {
        MRDOCS_ASSERT(has_value());
        return *p_;
    }

    constexpr
    value_type const&
    /** Dereference the referenced object.

        The precondition is `has_value()`. Use `value()` for a checked
        access that throws when the optional is empty.

        @return Reference to the bound value.
    */
    operator*() const noexcept
    {
        MRDOCS_ASSERT(has_value());
        return *p_;
    }

    constexpr
    value_type&
    /** Return the referenced object, or throw `std::bad_optional_access`.

        Unlike `operator*`, which asserts that a reference is bound, this
        function throws when the optional is empty, in every build.

        @return Reference to the bound value.

        @throws std::bad_optional_access When no reference is bound.
    */
    value() &
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        return *p_;
    }

    constexpr
    value_type const&
    /** Return the referenced object, or throw `std::bad_optional_access`.

        Unlike `operator*`, which asserts that a reference is bound, this
        function throws when the optional is empty, in every build.

        @return Const reference to the bound value.

        @throws std::bad_optional_access When no reference is bound.
    */
    value() const&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        return *p_;
    }

    constexpr
    value_type&
    /** Return the referenced object, or throw `std::bad_optional_access`.

        Unlike `operator*`, which asserts that a reference is bound, this
        function throws when the optional is empty, in every build.

        @return Reference to the bound value.

        @throws std::bad_optional_access When no reference is bound.
    */
    value() &&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        return *p_;
    }

    constexpr
    value_type const&
    /** Return the referenced object, or throw `std::bad_optional_access`.

        Unlike `operator*`, which asserts that a reference is bound, this
        function throws when the optional is empty, in every build.

        @return Const reference to the bound value.

        @throws std::bad_optional_access When no reference is bound.
    */
    value() const&&
    {
        if (!has_value())
        {
            throw std::bad_optional_access();
        }
        return *p_;
    }

    /** Return a copy of the bound object, or `default_value` when none is bound.

        The result drops the cv-qualifiers of `T`: `value_or` of an
        `Optional<int const&>` returns an `int`.

        @param default_value The value to use when no object is bound.
        @return A copy of the bound object, or `default_value`.
    */
    template <class U>
    requires std::convertible_to<U, value_type>
    constexpr
    std::remove_cv_t<T>
    value_or(U&& default_value) const
    {
        return has_value()
            ? *p_
            : static_cast<std::remove_cv_t<T>>(
                std::forward<U>(default_value));
    }

    /** Exchange the contained value with another Optional.

        @param other Optional to swap with.
    */
    constexpr void
    swap(Optional& other) noexcept
    {
        using std::swap;
        swap(p_, other.p_);
    }
};

/** Swap two Optional references.

    @param a First optional reference.
    @param b Second optional reference.
*/
template <class T>
constexpr void
swap(Optional<T&>& a, Optional<T&>& b) noexcept
{
    a.swap(b);
}

/** Compares two Optional values for equality.
    Returns true if both are engaged and their contained values are equal, or both are disengaged.
    @return `true` if both optionals are engaged and equal, or both are disengaged; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalEqT<T, U>
operator==(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return static_cast<bool>(lhs) == static_cast<bool>(rhs)
           && (!lhs || *lhs == *rhs);
}

/** Compares two Optional values for inequality.
    Returns true if their engagement states differ or their contained values are not equal.
    @return `true` if the optionals differ in engagement or value; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalNeT<T, U>
operator!=(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return static_cast<bool>(lhs) != static_cast<bool>(rhs)
           || (static_cast<bool>(lhs) && *lhs != *rhs);
}

/** Checks if the left Optional is less than the right Optional.
    Returns true if the right is engaged and either the left is disengaged or its value is less.
    @return `true` if `lhs` is less than `rhs` according to the described rules; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalLtT<T, U>
operator<(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return static_cast<bool>(rhs) && (!lhs || *lhs < *rhs);
}

/** Checks if the left Optional is greater than the right Optional.
    Returns true if the left is engaged and either the right is disengaged or its value is greater.
    @return `true` if `lhs` is greater than `rhs` according to the described rules; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalGtT<T, U>
operator>(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return static_cast<bool>(lhs) && (!rhs || *lhs > *rhs);
}

/** Checks if the left Optional is less than or equal to the right Optional.
    Returns true if the left is disengaged or the right is engaged and the left's value is less or equal.
    @return `true` if `lhs` is less than or equal to `rhs` according to the described rules; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalLeT<T, U>
operator<=(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return !lhs || (static_cast<bool>(rhs) && *lhs <= *rhs);
}

/** Checks if the left Optional is greater than or equal to the right Optional.
    Returns true if the right is disengaged or the left is engaged and its value is greater or equal.
    @return `true` if `lhs` is greater than or equal to `rhs` according to the described rules; otherwise, `false`.
*/
template <typename T, typename U>
constexpr detail::OptionalGeT<T, U>
operator>=(Optional<T> const& lhs, Optional<U> const& rhs)
{
    return !rhs || (static_cast<bool>(lhs) && *lhs >= *rhs);
}

/** Performs a three-way comparison between two Optional values.
    If both are engaged, compares their contained values; otherwise, compares engagement state.
    @return The result of the three-way comparison between the optionals or their values.
*/
template <typename T, std::three_way_comparable_with<T> U>
[[nodiscard]]
constexpr std::compare_three_way_result_t<T, U>
operator<=>(Optional<T> const& x, Optional<U> const& y)
{
    return x && y ? *x <=> *y : bool(x) <=> bool(y);
}

/** Checks if the Optional is disengaged (equal to std::nullopt).
    Returns true if the Optional does not contain a value.
    @return `true` if the optional is disengaged; otherwise, `false`.
*/
template <typename T>
[[nodiscard]]
constexpr bool
operator==(Optional<T> const& lhs, std::nullopt_t) noexcept
{
    return !lhs;
}

/** Performs a three-way comparison between an Optional and std::nullopt.
    Returns std::strong_ordering::greater if engaged, std::strong_ordering::equal if disengaged.
    @return The result of the three-way comparison with `std::nullopt`.
*/
template <typename T>
[[nodiscard]]
constexpr std::strong_ordering
operator<=>(Optional<T> const& x, std::nullopt_t) noexcept
{
    return bool(x) <=> false;
}

/** Compares an engaged Optional to a value for equality.
    Returns true if the Optional is engaged and its value equals rhs.
    @return `true` if the optional is engaged and equal to `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalEqT<T, U>
operator==(Optional<T> const& lhs, U const& rhs)
{
    return lhs && *lhs == rhs;
}

/** Compares a value to an engaged Optional for equality.
    Returns true if the Optional is engaged and its value equals lhs.
    @return `true` if the optional is engaged and equal to `lhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalEqT<T, U>
operator==(T const& lhs, Optional<U> const& rhs)
{
    return rhs && lhs == *rhs;
}

/** Compares an Optional to a value for inequality.
    Returns true if the Optional is disengaged or its value does not equal rhs.
    @return `true` if the optional is disengaged or not equal to `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalNeT<T, U>
operator!=(Optional<T> const& lhs, U const& rhs)
{
    return !lhs || *lhs != rhs;
}

/** Compares a value to an Optional for inequality.
    Returns true if the Optional is disengaged or its value does not equal lhs.
    @return `true` if the optional is disengaged or not equal to `lhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalNeT<T, U>
operator!=(T const& lhs, Optional<U> const& rhs)
{
    return !rhs || lhs != *rhs;
}

/** Checks if the Optional is less than a value.
    Returns true if the Optional is disengaged or its value is less than rhs.
    @return `true` if the optional is disengaged or less than `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalLtT<T, U>
operator<[[nodiscard]] (Optional<T> const& lhs, U const& rhs)
{
    return !lhs || *lhs < rhs;
}

/** Checks if a value is less than an engaged Optional.
    Returns true if the Optional is engaged and lhs is less than its value.
    @return `true` if the optional is engaged and `lhs` is less than its value; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalLtT<T, U>
operator<[[nodiscard]] (T const& lhs, Optional<U> const& rhs)
{
    return rhs && lhs < *rhs;
}

/** Checks if the Optional is greater than a value.
    Returns true if the Optional is engaged and its value is greater than rhs.
    @return `true` if the optional is engaged and greater than `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalGtT<T, U>
operator>(Optional<T> const& lhs, U const& rhs)
{
    return lhs && *lhs > rhs;
}

/** Checks if a value is greater than an Optional.
    Returns true if the Optional is disengaged or lhs is greater than its value.
    @return `true` if the optional is disengaged or `lhs` is greater than its value; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalGtT<T, U>
operator>(T const& lhs, Optional<U> const& rhs)
{
    return !rhs || lhs > *rhs;
}

/** Checks if the Optional is less than or equal to a value.
    Returns true if the Optional is disengaged or its value is less than or equal to rhs.
    @return `true` if the optional is disengaged or less than or equal to `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalLeT<T, U>
operator<=(Optional<T> const& lhs, U const& rhs)
{
    return !lhs || *lhs <= rhs;
}

/** Checks if a value is less than or equal to an engaged Optional.
    Returns true if the Optional is engaged and lhs is less than or equal to its value.
    @return `true` if the optional is engaged and `lhs` is less than or equal to its value; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalLeT<T, U>
operator<=(T const& lhs, Optional<U> const& rhs)
{
    return rhs && lhs <= *rhs;
}

/** Checks if the Optional is greater than or equal to a value.
    Returns true if the Optional is engaged and its value is greater than or equal to rhs.
    @return `true` if the optional is engaged and greater than or equal to `rhs`; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<U>)
constexpr detail::OptionalGeT<T, U>
operator>=(Optional<T> const& lhs, U const& rhs)
{
    return lhs && *lhs >= rhs;
}

/** Checks if a value is greater than or equal to an Optional.
    Returns true if the Optional is disengaged or lhs is greater than or equal to its value.
    @return `true` if the optional is disengaged or `lhs` is greater than or equal to its value; otherwise, `false`.
*/
template <typename T, typename U>
requires(!detail::isOptionalV<T>)
constexpr detail::OptionalGeT<T, U>
operator>=(T const& lhs, Optional<U> const& rhs)
{
    return !rhs || lhs >= *rhs;
}

/** Performs a three-way comparison between an Optional and a value.
    If the Optional is engaged, compares its value to v; otherwise, returns less.
    @return The result of the three-way comparison with the value.
*/
template <typename T, typename U>
requires(!detail::isDerivedFromOptional<U>)
        && requires { typename std::compare_three_way_result_t<T, U>; }
        && std::three_way_comparable_with<T, U>
constexpr std::compare_three_way_result_t<T, U>
operator<=>(Optional<T> const& x, U const& v)
{
    return bool(x) ? *x <=> v : std::strong_ordering::less;
}

} // namespace mrdocs

#endif
