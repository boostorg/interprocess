//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_ADAPTIVE_NODE_POOL_HPP
#define BOOST_INTERPROCESS_DETAIL_ADAPTIVE_NODE_POOL_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/detail/utilities.hpp>
#include <boost/interprocess/detail/math_functions.hpp>
#include <boost/intrusive/set.hpp>
#include <boost/intrusive/slist.hpp>
#include <boost/interprocess/detail/type_traits.hpp>
#include <boost/interprocess/mem_algo/detail/mem_algo_common.hpp>
#include <boost/interprocess/allocators/detail/node_tools.hpp>
#include <boost/interprocess/allocators/detail/allocator_common.hpp>
#include <cstddef>
#include <boost/config/no_tr1/cmath.hpp>
#include <boost/container/detail/adaptive_node_pool_impl.hpp>
#include <boost/assert.hpp>
#include <boost/move/core.hpp>

//!\file
//!Describes the real adaptive pool shared by many Interprocess pool allocators

namespace boost {
namespace interprocess {
namespace dtl {

//Maximum alignment of the blocks of the adaptive pools. A pool finds the header of a block with a
//mask on the address of a node, so the blocks must be aligned in all the addresses where the segment
//is mapped. The operating system only guarantees the alignment of a mapping to:
//
//- Windows: the allocation granularity (64 KiB).
//- Other systems: the page size. Use the smallest usual size (4 KiB) and not the page size of this
//  process, because the page size can be different in other process, or in the computer that opens
//  a mapped file later.
//
//The alignment that a pool uses is stored in the pool, so this value can change without an ABI break.
#if defined(BOOST_INTERPROCESS_WINDOWS)
BOOST_STATIC_CONSTEXPR std::size_t adaptive_pool_max_block_alignment = 65536u;
#else
BOOST_STATIC_CONSTEXPR std::size_t adaptive_pool_max_block_alignment = 4096u;
#endif

template< class SegmentManager
        , std::size_t NodeSize
        , std::size_t NodesPerBlock
        , std::size_t MaxFreeBlocks
        , unsigned char OverheadPercent
        , std::size_t NodeAlign
        >
class private_adaptive_node_pool
   :  public boost::container::dtl::private_adaptive_node_pool_impl_rt
         < typename SegmentManager::segment_manager_base_type
         , ::boost::container::adaptive_pool_flag::size_ordered |
           ::boost::container::adaptive_pool_flag::address_ordered
         >
{
   typedef boost::container::dtl::private_adaptive_node_pool_impl_rt
      < typename SegmentManager::segment_manager_base_type
      , ::boost::container::adaptive_pool_flag::size_ordered |
        ::boost::container::adaptive_pool_flag::address_ordered
      > base_t;
   private_adaptive_node_pool();
   BOOST_MOVABLE_BUT_NOT_COPYABLE(private_adaptive_node_pool)

   public:
   typedef SegmentManager              segment_manager;
   typedef typename base_t::size_type  size_type;

   BOOST_STATIC_CONSTEXPR size_type nodes_per_block = NodesPerBlock;
   BOOST_STATIC_CONSTEXPR std::size_t node_alignment = NodeAlign != 0 ? NodeAlign : 1u;

   //!Constructor from a segment manager. Never throws
   private_adaptive_node_pool(segment_manager *segment_mngr)
      :  base_t( segment_mngr, NodeSize, NodesPerBlock, MaxFreeBlocks, OverheadPercent, NodeAlign
               , adaptive_pool_max_block_alignment)
   {}

   //!Move constructor: takes the blocks of other, which is left without blocks.
   //!Never throws
   private_adaptive_node_pool(BOOST_RV_REF(private_adaptive_node_pool) other)
      :  base_t(BOOST_MOVE_BASE(base_t, other))
   {}

   //!Move assignment: deallocates the blocks of *this and takes the blocks of other,
   //!which is left without blocks. All nodes allocated from *this must be
   //!deallocated before. Never throws
   private_adaptive_node_pool &operator=(BOOST_RV_REF(private_adaptive_node_pool) other)
   {
      base_t::operator=(BOOST_MOVE_BASE(base_t, other));
      return *this;
   }

   //!Returns the segment manager. Never throws
   segment_manager* get_segment_manager() const
   {  return static_cast<segment_manager*>(base_t::get_segment_manager_base()); }
};

//!Pooled shared memory allocator using adaptive pool. Includes
//!a reference count but the class does not delete itself, this is
//!responsibility of user classes. Node size (NodeSize) and the number of
//!nodes allocated per block (NodesPerBlock) are known at compile time
template< class SegmentManager
        , std::size_t NodeSize
        , std::size_t NodesPerBlock
        , std::size_t MaxFreeBlocks
        , unsigned char OverheadPercent
        , std::size_t NodeAlign
        >
class shared_adaptive_node_pool
   :  public dtl::shared_pool_impl
      < private_adaptive_node_pool
         <SegmentManager, NodeSize, NodesPerBlock, MaxFreeBlocks, OverheadPercent, NodeAlign>
      >
{
   typedef dtl::shared_pool_impl
      < private_adaptive_node_pool
         <SegmentManager, NodeSize, NodesPerBlock, MaxFreeBlocks, OverheadPercent, NodeAlign>
      > base_t;
   public:
   shared_adaptive_node_pool(SegmentManager *segment_mgnr)
      : base_t(segment_mgnr)
   {}
};

}  //namespace dtl {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //#ifndef BOOST_INTERPROCESS_DETAIL_ADAPTIVE_NODE_POOL_HPP
