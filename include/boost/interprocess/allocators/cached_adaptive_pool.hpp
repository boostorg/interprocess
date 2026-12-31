//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_CACHED_ADAPTIVE_POOL_HPP
#define BOOST_INTERPROCESS_CACHED_ADAPTIVE_POOL_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>

#include <boost/interprocess/interprocess_fwd.hpp>
#include <boost/interprocess/allocators/detail/adaptive_node_pool.hpp>
#include <boost/interprocess/allocators/detail/allocator_common.hpp>
#include <boost/interprocess/detail/utilities.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/containers/version_type.hpp>
#include <boost/interprocess/allocators/detail/node_tools.hpp>
#include <cstddef>

//!\file
//!Describes cached_adaptive_pool pooled shared memory STL compatible allocator

namespace boost {
namespace interprocess {

#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace dtl {

template < class T
         , class SegmentManager
         , std::size_t NodesPerBlock = 64
         , std::size_t MaxFreeBlocks = 2
         , unsigned char OverheadPercent = 5
         >
class cached_adaptive_pool_v1
   :  public dtl::cached_allocator_impl
         < T
         , dtl::shared_adaptive_node_pool
            < SegmentManager
            , sizeof_value<T>::value
            , NodesPerBlock
            , MaxFreeBlocks
            , OverheadPercent
            , alignof_value<T>::value
            >
         , 1>
{
   BOOST_COPYABLE_AND_MOVABLE_ALT(cached_adaptive_pool_v1)
   public:
   typedef dtl::cached_allocator_impl
         < T
         , dtl::shared_adaptive_node_pool
            < SegmentManager
            , sizeof_value<T>::value
            , NodesPerBlock
            , MaxFreeBlocks
            , OverheadPercent
            , alignof_value<T>::value
            >
         , 1> base_t;

   typedef uses_segment_manager<SegmentManager> uses_segment_manager_t;

   template<class T2>
   struct rebind
   {
      typedef cached_adaptive_pool_v1
         <T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent>  other;
   };

   typedef typename base_t::size_type size_type;

   cached_adaptive_pool_v1(SegmentManager *segment_mngr,
                           size_type max_cached_nodes = base_t::DEFAULT_MAX_CACHED_NODES)
      : base_t(segment_mngr, max_cached_nodes)
   {}

   cached_adaptive_pool_v1(uses_segment_manager_t usm,
                           size_type max_cached_nodes = base_t::DEFAULT_MAX_CACHED_NODES)
      : base_t(usm.get_segment_manager(), max_cached_nodes)
   {}

   template<class T2>
   cached_adaptive_pool_v1
      (const cached_adaptive_pool_v1
         <T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other)
      : base_t(other)
   {}

   cached_adaptive_pool_v1(const cached_adaptive_pool_v1 &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   cached_adaptive_pool_v1(BOOST_RV_REF(cached_adaptive_pool_v1) other) BOOST_NOEXCEPT
      : base_t(BOOST_MOVE_BASE(base_t, other))
   {}
};

}  //namespace dtl{

#endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

//!An STL node allocator that uses a segment manager as memory
//!source. The internal pointer type will of the same type (raw, smart) as
//!"typename SegmentManager::void_pointer" type. This allows
//!placing the allocator in shared memory, memory mapped-files, etc...
//!
//!This node allocator shares a segregated storage between all instances of
//!cached_adaptive_pool with equal sizeof(T) placed in the same
//!memory segment. But also caches some nodes privately to
//!avoid some synchronization overhead.
//!
//!NodesPerBlock is the minimum number of nodes of nodes allocated at once when
//!the allocator needs runs out of nodes. MaxFreeBlocks is the maximum number of totally free blocks
//!that the adaptive node pool will hold. The rest of the totally free blocks will be
//!deallocated with the segment manager.
//!
//!OverheadPercent is the (approximated) maximum size overhead (1-20%) of the allocator:
//!(memory usable for nodes / total memory allocated from the segment manager)
template < class T
         , class SegmentManager
         , std::size_t NodesPerBlock
         , std::size_t MaxFreeBlocks
         , unsigned char OverheadPercent
         >
class cached_adaptive_pool
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   :  public dtl::cached_allocator_impl
         < T
         , dtl::shared_adaptive_node_pool
            < SegmentManager
            , sizeof_value<T>::value
            , NodesPerBlock
            , MaxFreeBlocks
            , OverheadPercent
            , alignof_value<T>::value
            >
         , 2>
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
{

   #ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
   public:
   typedef dtl::cached_allocator_impl
         < T
         , dtl::shared_adaptive_node_pool
            < SegmentManager
            , sizeof_value<T>::value
            , NodesPerBlock
            , MaxFreeBlocks
            , OverheadPercent
            , alignof_value<T>::value
            >
         , 2> base_t;

   BOOST_COPYABLE_AND_MOVABLE_ALT(cached_adaptive_pool)
   public:
   typedef boost::interprocess::version_type<cached_adaptive_pool, 2>   version;
   typedef uses_segment_manager<SegmentManager>                         uses_segment_manager_t;

   template<class T2>
   struct rebind
   {
      typedef cached_adaptive_pool
         <T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent>  other;
   };

   cached_adaptive_pool(SegmentManager *segment_mngr,
                         std::size_t max_cached_nodes = base_t::DEFAULT_MAX_CACHED_NODES)
      : base_t(segment_mngr, max_cached_nodes)
   {}

   cached_adaptive_pool(uses_segment_manager_t usm,
                        std::size_t max_cached_nodes = base_t::DEFAULT_MAX_CACHED_NODES)
      : base_t(usm.get_segment_manager(), max_cached_nodes)
   {}

   template<class T2>
   cached_adaptive_pool
      (const cached_adaptive_pool<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other)
      : base_t(other)
   {}

   cached_adaptive_pool(const cached_adaptive_pool &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   cached_adaptive_pool(BOOST_RV_REF(cached_adaptive_pool) other) BOOST_NOEXCEPT
      : base_t(BOOST_MOVE_BASE(base_t, other))
   {}

   #else
   public:
   typedef implementation_defined::segment_manager       segment_manager;
   typedef segment_manager::void_pointer                 void_pointer;
   typedef implementation_defined::pointer               pointer;
   typedef implementation_defined::const_pointer         const_pointer;
   typedef T                                             value_type;
   typedef typename dtl::add_reference
                     <value_type>::type                  reference;
   typedef typename dtl::add_reference
                     <const value_type>::type            const_reference;
   typedef typename segment_manager::size_type           size_type;
   typedef typename segment_manager::difference_type     difference_type;

   //!Obtains cached_adaptive_pool from
   //!cached_adaptive_pool
   template<class T2>
   struct rebind
   {
      typedef cached_adaptive_pool<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> other;
   };

   private:
   //!Not assignable from
   //!related cached_adaptive_pool
   template<class T2, class SegmentManager2, std::size_t N2, std::size_t F2, unsigned char OP2>
   cached_adaptive_pool& operator=
      (const cached_adaptive_pool<T2, SegmentManager2, N2, F2, OP2>&);

   //!Not assignable from
   //!other cached_adaptive_pool
   cached_adaptive_pool& operator=(const cached_adaptive_pool&);

   public:
   //!Constructor from a segment manager. If not present, constructs a node
   //!pool. Increments the reference count of the associated node pool.
   //!Can throw boost::interprocess::bad_alloc
   cached_adaptive_pool(segment_manager *segment_mngr);

   //!Copy constructor from other cached_adaptive_pool. Increments the reference
   //!count of the associated node pool. Never throws
   //!The program terminates if the segment or the pool can not be locked.
   cached_adaptive_pool(const cached_adaptive_pool &other) BOOST_NOEXCEPT;

   //!Move constructor from other. Increments the reference
   //!count of the associated node pool and captures the cache. Never throws
   //!The program terminates if the segment or the pool can not be locked.
   cached_adaptive_pool(cached_adaptive_pool &&other) BOOST_NOEXCEPT;

   //!Copy constructor from related cached_adaptive_pool. If not present, constructs
   //!a node pool. Increments the reference count of the associated node pool.
   //!Can throw boost::interprocess::bad_alloc
   template<class T2>
   cached_adaptive_pool
      (const cached_adaptive_pool<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other);

   //!Destructor, removes node_pool_t from memory
   //!if its reference count reaches to zero. Never throws
   ~cached_adaptive_pool();

   //!Returns a pointer to the node pool.
   //!Never throws
   node_pool_t* get_node_pool() const BOOST_NOEXCEPT;

   //!Returns the segment manager.
   //!Never throws
   segment_manager* get_segment_manager()const BOOST_NOEXCEPT;

   //!Returns the number of elements that could be allocated.
   //!Never throws
   size_type max_size() const BOOST_NOEXCEPT;

   //!Allocate memory for an array of count elements.
   //!Throws boost::interprocess::bad_alloc if there is no enough memory
   pointer allocate(size_type count, cvoid_pointer hint = 0);

   //!Deallocate allocated memory.
   //!Never throws
   //!The program terminates if the segment or the pool can not be locked.
   void deallocate(const pointer &ptr, size_type count) BOOST_NOEXCEPT;

   //!Deallocates all free blocks
   //!of the pool
   void deallocate_free_blocks();

   //!Swaps allocators. Does not throw. If each allocator is placed in a
   //!different memory segment, the result is undefined.
   friend void swap(self_t &alloc1, self_t &alloc2) BOOST_NOEXCEPT;

   //!Returns address of mutable object.
   //!Never throws
   //!This function is deprecated and will be removed in the future
   pointer address(reference value) const BOOST_NOEXCEPT;

   //!Returns address of non mutable object.
   //!Never throws
   //!This function is deprecated and will be removed in the future
   const_pointer address(const_reference value) const BOOST_NOEXCEPT;

   //! <b>Requires</b>: Uses-allocator construction of T with allocator argument
   //!   `uses_segment_manager_t` and additional constructor arguments `std::forward<Args>(args)...`
   //!   is well-formed. [Note: uses-allocator construction is always well formed for
   //!   types that do not use allocators. - end note]
   //!
   //! <b>Effects</b>: Construct a T object at p by uses-allocator construction with allocator
   //!   argument constructible from `segment_manager*`
   //!  and constructor arguments `std::forward<Args>(args)...`.
   //!
   //! <b>Throws</b>: Nothing unless the constructor for T throws.
   template <typename U, class ...Args>
   void construct(U* p, Args&& ...args);

   //!Returns maximum the number of objects the previously allocated memory
   //!pointed by p can hold. This size only works for memory allocated with
   //!allocate, allocation_command and allocate_many.
   //!This function is deprecated and will be removed in the future
   size_type size(const pointer &p) const BOOST_NOEXCEPT;

   pointer allocation_command(boost::interprocess::allocation_type command,
                         size_type limit_size, size_type &prefer_in_recvd_out_size, pointer &reuse);

   //!Allocates num_elements buffers. Each buffer has room for elem_size
   //!objects of type T. The buffers are linked in chain.
   //!Deallocate them with deallocate_many(...).
   //!Throws boost::interprocess::bad_alloc if there is not enough memory.
   //!This function is deprecated and will be removed in the future
   void allocate_many(size_type elem_size, size_type num_elements, multiallocation_chain &chain);

   //!Allocates n_elements buffers. Buffer i has room for elem_sizes[i]
   //!objects of type T. The buffers are linked in chain.
   //!Deallocate them with deallocate_many(...).
   //!Throws boost::interprocess::bad_alloc if there is not enough memory.
   //!This function is deprecated and will be removed in the future
   void allocate_many(const size_type *elem_sizes, size_type n_elements, multiallocation_chain &chain);

   //!Deallocates all the buffers linked in chain. The buffers must be
   //!allocated with allocate_many(...). Never throws.
   //!The program terminates if the segment or the pool can not be locked.
   //!This function is deprecated and will be removed in the future
   void deallocate_many(multiallocation_chain &chain) BOOST_NOEXCEPT;

   //!Allocates just one object. Memory allocated with this function
   //!must be deallocated only with deallocate_one().
   //!Throws boost::interprocess::bad_alloc if there is no enough memory
   pointer allocate_one();

   //!Allocates num_elements objects of type T and links them in chain.
   //!Deallocate them with deallocate_one() or deallocate_individual().
   //!Throws boost::interprocess::bad_alloc if there is not enough memory.
   void allocate_individual(size_type num_elements, multiallocation_chain &chain);

   //!Deallocates memory previously allocated with allocate_one().
   //!You should never use deallocate_one to deallocate memory allocated
   //!with other functions different from allocate_one(). Never throws
   //!The program terminates if the segment or the pool can not be locked.
   void deallocate_one(const pointer &p) BOOST_NOEXCEPT;

   //!Deallocates all the objects linked in chain. The objects must be
   //!allocated with allocate_one() or allocate_individual(). Never throws.
   //!The program terminates if the segment or the pool can not be locked.
   void deallocate_individual(multiallocation_chain &chain) BOOST_NOEXCEPT;
   //!Sets the new max cached nodes value. This can provoke deallocations
   //!if "newmax" is less than current cached nodes. Never throws
   //!The program terminates if the segment or the pool can not be locked.
   void set_max_cached_nodes(size_type newmax) BOOST_NOEXCEPT;

   //!Returns the max cached nodes parameter.
   //!Never throws
   size_type get_max_cached_nodes() const BOOST_NOEXCEPT;
   #endif
};

#ifdef BOOST_INTERPROCESS_DOXYGEN_INVOKED

//!Equality test for same type
//!of cached_adaptive_pool
template<class T, class S, std::size_t NodesPerBlock, std::size_t F, std::size_t OP> inline
bool operator==(const cached_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc1,
                const cached_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

//!Inequality test for same type
//!of cached_adaptive_pool
template<class T, class S, std::size_t NodesPerBlock, std::size_t F, std::size_t OP> inline
bool operator!=(const cached_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc1,
                const cached_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

#endif

//!Equality test for cached_adaptive_pool with different value types.
//!Allocators are equal if the segment managers are equal.
template<class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator==(const cached_adaptive_pool<T1, S, NodesPerBlock, F, OP> &alloc1,
                const cached_adaptive_pool<T2, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT
   {  return alloc1.get_segment_manager() == alloc2.get_segment_manager(); }

//!Inequality test for cached_adaptive_pool with different value types.
//!Allocators are unequal if the segment managers are unequal.
template<class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator!=(const cached_adaptive_pool<T1, S, NodesPerBlock, F, OP> &alloc1,
                const cached_adaptive_pool<T2, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT
   {  return alloc1.get_segment_manager() != alloc2.get_segment_manager(); }

}  //namespace interprocess {

#if defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace container {
namespace dtl {

template<class T, class SegmentManager, std::size_t NodesPerBlock, std::size_t F, unsigned char OP, class Arg>
struct is_nothrow_allocator_construct
   <boost::interprocess::cached_adaptive_pool<T, SegmentManager, NodesPerBlock, F, OP>, T, Arg>
   : boost::interprocess::dtl::is_nothrow_segment_manager_construct<T, SegmentManager, Arg>
{};

}  //namespace dtl {
}  //namespace container {

#endif   //#if defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

}  //namespace boost {


#include <boost/interprocess/detail/config_end.hpp>

#endif   //#ifndef BOOST_INTERPROCESS_CACHED_ADAPTIVE_POOL_HPP

