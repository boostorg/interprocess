//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_PRIVATE_ADAPTIVE_POOL_HPP
#define BOOST_INTERPROCESS_PRIVATE_ADAPTIVE_POOL_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>

#include <boost/intrusive/pointer_traits.hpp>

#include <boost/interprocess/interprocess_fwd.hpp>
#include <boost/assert.hpp>
#include <boost/container/detail/addressof.hpp>
#include <boost/interprocess/allocators/detail/adaptive_node_pool.hpp>
#include <boost/interprocess/containers/version_type.hpp>
#include <boost/container/detail/multiallocation_chain.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/interprocess/detail/utilities.hpp>
#include <boost/interprocess/detail/mpl.hpp>

#include <boost/container/uses_allocator_construction.hpp>

#include <boost/move/adl_move_swap.hpp>
#include <boost/move/utility_core.hpp>
#include <cstddef>

//!\file
//!Describes private_adaptive_pool_base pooled shared memory STL compatible allocator

namespace boost {
namespace interprocess {

#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace dtl {

template < unsigned int Version
         , class T
         , class SegmentManager
         , std::size_t NodesPerBlock
         , std::size_t MaxFreeBlocks
         , unsigned char OverheadPercent
         >
class private_adaptive_pool_base
   : public node_pool_allocation_impl
   < private_adaptive_pool_base < Version, T, SegmentManager, NodesPerBlock
                                , MaxFreeBlocks, OverheadPercent>
   , Version
   , T
   , SegmentManager
   >
{
   public:
   //Segment manager
   typedef SegmentManager                                segment_manager;
   typedef typename SegmentManager::void_pointer         void_pointer;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef private_adaptive_pool_base
      < Version, T, SegmentManager, NodesPerBlock
      , MaxFreeBlocks, OverheadPercent>                  self_t;
   typedef dtl::private_adaptive_node_pool
      <SegmentManager
      , sizeof_value<T>::value
      , NodesPerBlock
      , MaxFreeBlocks
      , OverheadPercent
      , alignof_value<T>::value
      > node_pool_t;

   BOOST_INTERPROCESS_STATIC_ASSERT((Version <=2));

   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   typedef typename boost::intrusive::
      pointer_traits<void_pointer>::template
         rebind_pointer<T>::type                         pointer;
   typedef typename boost::intrusive::
      pointer_traits<void_pointer>::template
         rebind_pointer<const T>::type                   const_pointer;
   typedef T                                             value_type;
   typedef typename dtl::add_reference
                     <value_type>::type                  reference;
   typedef typename dtl::add_reference
                     <const value_type>::type            const_reference;
   typedef typename segment_manager::size_type           size_type;
   typedef typename segment_manager::difference_type     difference_type;
   typedef boost::interprocess::version_type
      <private_adaptive_pool_base, Version>              version;
   typedef boost::container::dtl::transform_multiallocation_chain
      <typename SegmentManager::multiallocation_chain, T>multiallocation_chain;
   //!Each copy of the allocator has its own pool, and the nodes must be deallocated
   //!with the pool that allocated them. So the allocator moves with the nodes
   //!when containers are move assigned or swapped.
   typedef dtl::false_type                         propagate_on_container_copy_assignment;
   typedef dtl::true_type                          propagate_on_container_move_assignment;
   typedef dtl::true_type                          propagate_on_container_swap;
   typedef dtl::false_type                         is_always_equal;
   typedef uses_segment_manager<SegmentManager>          uses_segment_manager_t;

   //!Obtains node_allocator from other node_allocator
   template<class T2>
   struct rebind
   {
      typedef private_adaptive_pool_base
         <Version, T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent>   other;
   };

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

   template <int dummy>
   struct node_pool
   {
      typedef dtl::private_adaptive_node_pool
      <SegmentManager
      , sizeof_value<T>::value
      , NodesPerBlock
      , MaxFreeBlocks
      , OverheadPercent
      , alignof_value<T>::value
      > type;

      static type *get(void *p)
      {  return static_cast<type*>(p);  }
   };

   private:

   BOOST_COPYABLE_AND_MOVABLE_ALT(private_adaptive_pool_base)

   //!Not assignable from related private_adaptive_pool_base
   template<unsigned int Version2, class T2, class MemoryAlgorithm2, std::size_t N2, std::size_t F2, unsigned char OP2>
   private_adaptive_pool_base& operator=
      (const private_adaptive_pool_base<Version2, T2, MemoryAlgorithm2, N2, F2, OP2>&);

   //!Not assignable from other private_adaptive_pool_base
   private_adaptive_pool_base& operator=(const private_adaptive_pool_base&);
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor from a segment manager
   private_adaptive_pool_base(segment_manager *segment_mngr) BOOST_NOEXCEPT
      : m_node_pool(segment_mngr)
   {}

   //!Copy constructor from other private_adaptive_pool_base. Never throws
   private_adaptive_pool_base(const private_adaptive_pool_base &other) BOOST_NOEXCEPT
      : m_node_pool(other.get_segment_manager())
   {}

   //!Copy constructor from other private_adaptive_pool_base. Never throws
   private_adaptive_pool_base(BOOST_RV_REF(private_adaptive_pool_base) other) BOOST_NOEXCEPT
      : m_node_pool(boost::move(BOOST_MOVE_TO_LV(other).m_node_pool))
   {}

   //!Move assignment: *this takes the pool of other. The nodes of the pool of *this
   //!must be deallocated before (containers do it before they move assign the
   //!allocator). Never throws
   //!The program terminates if the segment can not be locked.
   private_adaptive_pool_base& operator=(BOOST_RV_REF(private_adaptive_pool_base) other) BOOST_NOEXCEPT
   {
      m_node_pool = boost::move(BOOST_MOVE_TO_LV(other).m_node_pool);
      return *this;
   }

   //!Move constructor from related private_adaptive_pool_base. Never throws.
   template<class T2>
   private_adaptive_pool_base
      (const private_adaptive_pool_base
         <Version, T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other) BOOST_NOEXCEPT
      : m_node_pool(other.get_segment_manager())
   {}

   //!Destructor, frees all used memory. Never throws
   ~private_adaptive_pool_base()
   {}

   //!Returns the segment manager. Never throws
   segment_manager* get_segment_manager()const BOOST_NOEXCEPT
   {  return m_node_pool.get_segment_manager(); }

   #if !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES) || defined(BOOST_CONTAINER_DOXYGEN_INVOKED)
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
   template < typename U, class ...Args>
   inline void construct(U* p, Args&& ...args)
      BOOST_NOEXCEPT_IF(BOOST_NOEXCEPT_EXPR(boost::container::uninitialized_construct_using_allocator
         ( ::boost::move_detail::declval<U*>(), ::boost::move_detail::declval<uses_segment_manager_t>()
         , ::boost::move_detail::declval<Args>()...)))
   {
      boost::container::uninitialized_construct_using_allocator
         (p, uses_segment_manager_t(this->get_segment_manager()), ::boost::forward<Args>(args)...);
   }

   #else // #if !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES) || defined(BOOST_CONTAINER_DOXYGEN_INVOKED)

   #define BOOST_CONTAINER_ALLOCATORS_PRIVATE_ADAPTIVE_POOL_CONSTRUCT_CODE(N) \
   template < typename U BOOST_MOVE_I##N BOOST_MOVE_CLASSQ##N >\
   void construct(U* p BOOST_MOVE_I##N BOOST_MOVE_UREFQ##N)\
   {\
      boost::container::uninitialized_construct_using_allocator\
         (p, uses_segment_manager_t(this->get_segment_manager()) BOOST_MOVE_I##N BOOST_MOVE_FWDQ##N);\
   }\
   //
   BOOST_MOVE_ITERATE_0TO9(BOOST_CONTAINER_ALLOCATORS_PRIVATE_ADAPTIVE_POOL_CONSTRUCT_CODE)
   #undef BOOST_CONTAINER_ALLOCATORS_PRIVATE_ADAPTIVE_POOL_CONSTRUCT_CODE

   #endif   //#if !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES) || defined(BOOST_CONTAINER_DOXYGEN_INVOKED)

   //!Returns the internal node pool. Never throws
   node_pool_t* get_node_pool() const BOOST_NOEXCEPT
   {  return const_cast<node_pool_t*>(&m_node_pool); }

   //!Swaps allocators. Does not throw. If each allocator is placed in a
   //!different shared memory segments, the result is undefined.
   friend void swap(self_t &alloc1,self_t &alloc2) BOOST_NOEXCEPT
   {  alloc1.m_node_pool.swap(alloc2.m_node_pool);  }

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   node_pool_t m_node_pool;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
};

//!Equality test for same type of private_adaptive_pool_base
template<unsigned int V, class T, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator==(const private_adaptive_pool_base<V, T, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool_base<V, T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT
{  return &alloc1 == &alloc2; }

//!Inequality test for same type of private_adaptive_pool_base
template<unsigned int V, class T, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator!=(const private_adaptive_pool_base<V, T, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool_base<V, T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT
{  return &alloc1 != &alloc2; }

//!Equality test for private_adaptive_pool_base with different value types.
//!Always false: a rebound copy creates a new private pool, so memory
//!allocated by one allocator can not be deallocated by the other.
template<unsigned int V, class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator==(const private_adaptive_pool_base<V, T1, S, NodesPerBlock, F, OP> &,
                const private_adaptive_pool_base<V, T2, S, NodesPerBlock, F, OP> &) BOOST_NOEXCEPT
{  return false; }

//!Inequality test for private_adaptive_pool_base with different value types.
//!Always true.
template<unsigned int V, class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator!=(const private_adaptive_pool_base<V, T1, S, NodesPerBlock, F, OP> &,
                const private_adaptive_pool_base<V, T2, S, NodesPerBlock, F, OP> &) BOOST_NOEXCEPT
{  return true; }

template < class T
         , class SegmentManager
         , std::size_t NodesPerBlock = 64
         , std::size_t MaxFreeBlocks = 2
         , unsigned char OverheadPercent = 5
         >
class private_adaptive_pool_v1
   :  public private_adaptive_pool_base
         < 1
         , T
         , SegmentManager
         , NodesPerBlock
         , MaxFreeBlocks
         , OverheadPercent
         >
{
   BOOST_COPYABLE_AND_MOVABLE_ALT(private_adaptive_pool_v1)
   public:
   typedef dtl::private_adaptive_pool_base
         < 1, T, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> base_t;

   typedef uses_segment_manager<SegmentManager> uses_segment_manager_t;
   template<class T2>
   struct rebind
   {
      typedef private_adaptive_pool_v1<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent>  other;
   };

   private_adaptive_pool_v1(SegmentManager *segment_mngr) BOOST_NOEXCEPT
      : base_t(segment_mngr)
   {}

   private_adaptive_pool_v1(uses_segment_manager_t usm) BOOST_NOEXCEPT
      : base_t(usm.get_segment_manager())
   {}

   template<class T2>
   private_adaptive_pool_v1
      (const private_adaptive_pool_v1<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   private_adaptive_pool_v1(const private_adaptive_pool_v1 &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   private_adaptive_pool_v1(BOOST_RV_REF(private_adaptive_pool_v1) other) BOOST_NOEXCEPT
      : base_t(BOOST_MOVE_BASE(base_t, other))
   {}

   //!Move assignment: *this takes the pool of other. The nodes of the pool of *this
   //!must be deallocated before (containers do it before they move assign the
   //!allocator). Never throws
   //!The program terminates if the segment can not be locked.
   private_adaptive_pool_v1& operator=(BOOST_RV_REF(private_adaptive_pool_v1) other) BOOST_NOEXCEPT
   {
      base_t::operator=(BOOST_MOVE_BASE(base_t, other));
      return *this;
   }

   //!Swaps the pools. Never throws
   friend void swap(private_adaptive_pool_v1 &alloc1, private_adaptive_pool_v1 &alloc2) BOOST_NOEXCEPT
   {  swap(static_cast<base_t&>(alloc1), static_cast<base_t&>(alloc2));  }
};

}  //namespace dtl {

#endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

//!An STL node allocator that uses a segment manager as memory
//!source. The internal pointer type will of the same type (raw, smart) as
//!"typename SegmentManager::void_pointer" type. This allows
//!placing the allocator in shared memory, memory mapped-files, etc...
//!This allocator has its own node pool.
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
class private_adaptive_pool
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   :  public dtl::private_adaptive_pool_base
         < 2
         , T
         , SegmentManager
         , NodesPerBlock
         , MaxFreeBlocks
         , OverheadPercent
         >
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
{

   #ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
   typedef dtl::private_adaptive_pool_base
         < 2, T, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> base_t;

   BOOST_COPYABLE_AND_MOVABLE_ALT(private_adaptive_pool)
   public:
   typedef boost::interprocess::version_type<private_adaptive_pool, 2>  version;
   typedef uses_segment_manager<SegmentManager>                         uses_segment_manager_t;

   template<class T2>
   struct rebind
   {
      typedef private_adaptive_pool
         <T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent>  other;
   };

   private_adaptive_pool(SegmentManager *segment_mngr) BOOST_NOEXCEPT
      : base_t(segment_mngr)
   {}

   private_adaptive_pool(uses_segment_manager_t usm) BOOST_NOEXCEPT
      : base_t(usm.get_segment_manager())
   {}

   template<class T2>
   private_adaptive_pool
      (const private_adaptive_pool<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   private_adaptive_pool(const private_adaptive_pool &other) BOOST_NOEXCEPT
      : base_t(other)
   {}

   private_adaptive_pool(BOOST_RV_REF(private_adaptive_pool) other) BOOST_NOEXCEPT
      : base_t(BOOST_MOVE_BASE(base_t, other))
   {}

   //!Move assignment: *this takes the pool of other. The nodes of the pool of *this
   //!must be deallocated before (containers do it before they move assign the
   //!allocator). Never throws
   //!The program terminates if the segment can not be locked.
   private_adaptive_pool& operator=(BOOST_RV_REF(private_adaptive_pool) other) BOOST_NOEXCEPT
   {
      base_t::operator=(BOOST_MOVE_BASE(base_t, other));
      return *this;
   }

   //!Swaps the pools. Never throws
   friend void swap(private_adaptive_pool &alloc1, private_adaptive_pool &alloc2) BOOST_NOEXCEPT
   {  swap(static_cast<base_t&>(alloc1), static_cast<base_t&>(alloc2));  }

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

   //!Obtains private_adaptive_pool from
   //!private_adaptive_pool
   template<class T2>
   struct rebind
   {
      typedef private_adaptive_pool
         <T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> other;
   };

   private:
   //!Not assignable from
   //!related private_adaptive_pool
   template<class T2, class SegmentManager2, std::size_t N2, std::size_t F2, unsigned char OP2>
   private_adaptive_pool& operator=
      (const private_adaptive_pool<T2, SegmentManager2, N2, F2, OP2>&);

   //!Not assignable from
   //!other private_adaptive_pool
   private_adaptive_pool& operator=(const private_adaptive_pool&);

   public:
   //!Constructor from a segment manager. Constructs a private node pool
   //!that obtains memory from segment_mngr.
   private_adaptive_pool(segment_manager *segment_mngr) BOOST_NOEXCEPT;

   //!Copy constructor from other private_adaptive_pool. Constructs a new, empty
   //!private node pool that uses the segment manager of other. Never throws
   private_adaptive_pool(const private_adaptive_pool &other) BOOST_NOEXCEPT;

   //!Move constructor from other. *this takes the private node pool of other.
   //!Never throws
   private_adaptive_pool(private_adaptive_pool &&other) BOOST_NOEXCEPT;

   //!Copy constructor from related private_adaptive_pool. Constructs a new, empty
   //!private node pool that uses the segment manager of other. Never throws
   template<class T2>
   private_adaptive_pool
      (const private_adaptive_pool<T2, SegmentManager, NodesPerBlock, MaxFreeBlocks, OverheadPercent> &other) BOOST_NOEXCEPT;

   //!Destructor, destroys the private node pool and returns its
   //!memory to the segment manager. Never throws
   ~private_adaptive_pool();

   //!Move assignment: *this takes the private node pool of other. The nodes of
   //!the pool of *this must be deallocated before (containers do it before
   //!they move assign the allocator). Never throws
   //!The program terminates if the segment can not be locked.
   private_adaptive_pool& operator=(private_adaptive_pool &&other) BOOST_NOEXCEPT;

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
   //!The program terminates if the segment can not be locked.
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
   //!The program terminates if the segment can not be locked.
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
   //!The program terminates if the segment can not be locked.
   void deallocate_one(const pointer &p) BOOST_NOEXCEPT;

   //!Deallocates all the objects linked in chain. The objects must be
   //!allocated with allocate_one() or allocate_individual(). Never throws.
   //!The program terminates if the segment can not be locked.
   void deallocate_individual(multiallocation_chain &chain) BOOST_NOEXCEPT;
   #endif
};

#ifdef BOOST_INTERPROCESS_DOXYGEN_INVOKED

//!Equality test for same type
//!of private_adaptive_pool
template<class T, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator==(const private_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

//!Inequality test for same type
//!of private_adaptive_pool
template<class T, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator!=(const private_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool<T, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

//!Equality test for private_adaptive_pool with different value types.
//!Always false: a rebound copy creates a new private pool.
template<class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator==(const private_adaptive_pool<T1, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool<T2, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

//!Inequality test for private_adaptive_pool with different value types.
//!Always true.
template<class T1, class T2, class S, std::size_t NodesPerBlock, std::size_t F, unsigned char OP> inline
bool operator!=(const private_adaptive_pool<T1, S, NodesPerBlock, F, OP> &alloc1,
                const private_adaptive_pool<T2, S, NodesPerBlock, F, OP> &alloc2) BOOST_NOEXCEPT;

#endif

}  //namespace interprocess {

#if defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace container {
namespace dtl {

template<class T, class SegmentManager, std::size_t NodesPerBlock, std::size_t F, unsigned char OP, class Arg>
struct is_nothrow_allocator_construct
   <boost::interprocess::private_adaptive_pool<T, SegmentManager, NodesPerBlock, F, OP>, T, Arg>
   : boost::interprocess::dtl::is_nothrow_segment_manager_construct<T, SegmentManager, Arg>
{};

}  //namespace dtl {
}  //namespace container {

#endif   //#if defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //#ifndef BOOST_INTERPROCESS_PRIVATE_ADAPTIVE_POOL_HPP

