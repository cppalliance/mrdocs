//
// This is a derivative work. originally part of the LLVM Project.
// Licensed under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Copyright (c) 2023 Vinnie Falco (vinnie.falco@gmail.com)
// Copyright (c) 2023 Krystian Stasiowski (sdkrystian@gmail.com)
// Copyright (c) 2025 Alan de Freitas (alandefreitas@gmail.com)
//
// Official repository: https://github.com/cppalliance/mrdocs
//

#ifndef MRDOCS_API_METADATA_DOCCOMMENT_BLOCK_BLOCKBASE_HPP
#define MRDOCS_API_METADATA_DOCCOMMENT_BLOCK_BLOCKBASE_HPP

#include <mrdocs/Platform.hpp>
#include <mrdocs/ADT/ArrayView.hpp>
#include <mrdocs/Dom.hpp>
#include <mrdocs/Metadata/DocComment/Block/BlockKind.hpp>
#include <mrdocs/Metadata/DocComment/Inline.hpp>
#include <mrdocs/Support/Describe/Compare.hpp>
#include <mrdocs/Support/Describe/Describe.hpp>
#include <algorithm>
#include <string>

namespace mrdocs::doc {

/// @copydoc mrdocs::operator<=>(T const&, T const&)
using mrdocs::operator<=>;
/// @copydoc mrdocs::operator==(T const&, T const&)
using mrdocs::operator==;

/* Forward declarations
 */
#define INFO(Type) struct Type##Block;
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

/** A piece of block content

    The top level is a list of blocks.

    There are two types of blocks: headings and paragraphs.
*/
struct MRDOCS_VISIBLE Block
{
    /** Discriminator identifying which concrete block this instance holds.
    */
    BlockKind Kind = BlockKind::Paragraph;

    /** Virtual to allow deleting through a base pointer.
    */
    virtual ~Block() = default;

    /** View this object as a `Block` reference.
    */
    constexpr Block const& asBlock() const noexcept
    {
        return *this;
    }

    /** View this object as a mutable `Block` reference.
    */
    constexpr Block& asBlock() noexcept
    {
        return *this;
    }

    #define INFO(Type) constexpr bool is##Type() const noexcept { \
        return Kind == BlockKind::Type; \
    }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

#define INFO(Type) \
    constexpr Type##Block const& as##Type() const noexcept { \
        if (Kind == BlockKind::Type) \
            return reinterpret_cast<Type##Block const&>(*this); \
        MRDOCS_UNREACHABLE(); \
    }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

#define INFO(Type) \
    constexpr Type##Block & as##Type() noexcept { \
        if (Kind == BlockKind::Type) \
            return reinterpret_cast<Type##Block&>(*this); \
        MRDOCS_UNREACHABLE(); \
    }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

#define INFO(Type) \
    constexpr Type##Block const* as##Type##Ptr() const noexcept { \
        if (Kind == BlockKind::Type) { return reinterpret_cast<Type##Block const*>(this); } \
        return nullptr; \
    }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

#define INFO(Type) \
    constexpr Type##Block * as##Type##Ptr() noexcept { \
        if (Kind == BlockKind::Type) { return reinterpret_cast<Type##Block *>(this); } \
        return nullptr; \
    }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

protected:
    /** Default-construct a paragraph block.
    */
    constexpr
    Block() = default;

    /** Construct a block with the specified discriminant.
    */
    explicit
    Block(BlockKind const kind_) noexcept
        : Kind(kind_)
    {}

    /** Copy and move a `Block`, for the derived classes.

        They are protected to prevent object slicing: no other code can
        copy the base alone.
    */
    Block(Block const&) = default;
    Block(Block&&) = default;
    Block& operator=(Block const&) = default;
    Block& operator=(Block&&) = default;
};

/** Base class for providing variant discriminator functions.

    This offers functions that return a boolean at
    compile-time, indicating if the most-derived
    class is a certain type.
*/
template <BlockKind K>
struct BlockCommonBase : Block
{
    /** The variant discriminator constant of the most-derived class.

        It only distinguishes from `Block::kind` in that it is a constant.

    */
    static constexpr BlockKind kind_id = K;

    /** Virtual to keep dynamic dispatch working for block hierarchies.
    */
    ~BlockCommonBase() override = default;

    #define INFO(Kind) \
    static constexpr bool is##Kind() noexcept { return K == BlockKind::Kind; }
#include <mrdocs/Metadata/DocComment/Block/BlockNodes.inc>

    MRDOCS_DESCRIBE_CLASS(BlockCommonBase, (Block), ())

protected:
    /** Construct with the fixed block kind.
    */
    constexpr explicit BlockCommonBase()
        : Block(K)
    {}

    /** Copy and move a `BlockCommonBase`, for the derived classes.

        They are protected to prevent object slicing: no other code can
        copy the base alone.
    */
    BlockCommonBase(BlockCommonBase const&) = default;
    BlockCommonBase(BlockCommonBase&&) = default;
    BlockCommonBase& operator=(BlockCommonBase const&) = default;
    BlockCommonBase& operator=(BlockCommonBase&&) = default;
};

MRDOCS_DESCRIBE_STRUCT(
    Block,
    (),
    (Kind)
)

/** Removes leading whitespace from the block.

    @param el The Block to trim.
    @return void
*/
MRDOCS_DECL
void
ltrim(Block& el);

/** Removes trailing whitespace from the block.

    @param el The Block to trim.
    @return void
*/
MRDOCS_DECL
void
rtrim(Block& el);

/** Removes leading and trailing whitespace from the block.

    @param el The Block to trim.
    @return void
*/
inline
void
trim(Block& el)
{
    ltrim(el);
    rtrim(el);
}

/** Determine if the inline is empty
*/
MRDOCS_DECL
bool
isEmpty(Block const& el);


/** A composite block that stores a sequence of child blocks.
*/
struct MRDOCS_VISIBLE BlockContainer
{
    /** Child blocks contained within this composite block.
    */
    std::vector<Polymorphic<Block>> blocks;

    /** Access the container as a mutable view.
    */
    BlockContainer&
    asBlockContainer()
    {
        return *this;
    }

    /** Access the container as a const view.
    */
    BlockContainer const&
    asBlockContainer() const
    {
        return *this;
    }

};

MRDOCS_DESCRIBE_STRUCT(
    BlockContainer,
    (),
    (blocks)
)


/** Removes leading whitespace from the first text elements

    @param blocks The BlockContainer to trim.
    @return void
*/
MRDOCS_DECL
void
ltrim(BlockContainer& blocks);

/** Removes trailing whitespace from the last text elements

    @param blocks The BlockContainer to trim.
    @return void
*/
MRDOCS_DECL
void
rtrim(BlockContainer& blocks);

/** Removes leading and trailing whitespace from the text elements

    @param blocks The BlockContainer to trim.
    @return void
*/
inline
void
trim(BlockContainer& blocks)
{
    ltrim(blocks);
    rtrim(blocks);
}


} // mrdocs::doc

#endif // MRDOCS_API_METADATA_DOCCOMMENT_BLOCK_BLOCKBASE_HPP
