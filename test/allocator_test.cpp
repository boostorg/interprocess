//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////
#include <boost/interprocess/managed_shared_memory.hpp>
#include <boost/container/list.hpp>
#include <boost/container/vector.hpp>
#include <boost/interprocess/allocators/allocator.hpp>
#include "allocator_v1.hpp"
#include "movable_int.hpp"
#include "list_test.hpp"
#include "vector_test.hpp"
#include "allocator_test_utils.hpp"

using namespace boost::interprocess;

typedef test::overaligned_copyable_int oint_t;

//Alias an allocator that allocates ints
typedef allocator
   <int, managed_shared_memory::segment_manager> shmem_allocator_t;
typedef test::allocator_v1
   <int, managed_shared_memory::segment_manager> shmem_allocator_v1_t;
typedef allocator
   < oint_t, managed_shared_memory::segment_manager> shmem_oallocator_t;
typedef test::allocator_v1
   < oint_t, managed_shared_memory::segment_manager> shmem_oallocator_v1_t;

namespace boost {
namespace interprocess {

//Explicit instantiations to catch compilation errors
template class allocator<int, managed_shared_memory::segment_manager>;
template class allocator<oint_t, managed_shared_memory::segment_manager>;
template class allocator<void, managed_shared_memory::segment_manager>;

namespace test {

template class test::allocator_v1<int, managed_shared_memory::segment_manager>;
template class test::allocator_v1<oint_t, managed_shared_memory::segment_manager>;

}}}

//Alias list types
typedef boost::container::list<int, shmem_allocator_t>    MyShmList;
typedef boost::container::list<int, shmem_allocator_v1_t> MyShmListV1;
typedef boost::container::list<oint_t, shmem_oallocator_t>    MyOShmList;
typedef boost::container::list<oint_t, shmem_oallocator_v1_t> MyOShmListV1;

//Alias vector types
typedef boost::container::vector<int, shmem_allocator_t>    MyShmVector;
typedef boost::container::vector<int, shmem_allocator_v1_t> MyShmVectorV1;
typedef boost::container::vector<oint_t, shmem_oallocator_t>    MyOShmVector;
typedef boost::container::vector<oint_t, shmem_oallocator_v1_t> MyOShmVectorV1;

#if !defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES)

template<class T, class ...Args>
struct is_nothrow_construct
{
   typedef allocator<T, managed_shared_memory::segment_manager> allocator_t;
   static const bool value = noexcept
      (boost::move_detail::declval<allocator_t&>().construct((T*)0, boost::move_detail::declval<Args>()...));
};

//construct is noexcept if the selected constructor is noexcept
void test_construct_noexcept()
{
   typedef std::pair<const int, MyShmVector> pair_t;
   BOOST_INTERPROCESS_STATIC_ASSERT((is_nothrow_construct<int>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((is_nothrow_construct<int, const int &>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((is_nothrow_construct<MyShmVector>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((!is_nothrow_construct<MyShmVector, MyShmVector>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((!is_nothrow_construct<MyShmVector, const MyShmVector &>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((is_nothrow_construct<pair_t>::value));
   BOOST_INTERPROCESS_STATIC_ASSERT((!is_nothrow_construct<pair_t, pair_t>::value));
}

#endif

#if !defined(BOOST_NO_CXX11_NOEXCEPT)

//The operations that never throw
void test_operations_noexcept()
{
   using boost::move_detail::declval;
   typedef managed_shared_memory::segment_manager  segment_manager_t;
   typedef allocator<int, segment_manager_t>       alloc_t;
   typedef allocator<char, segment_manager_t>      related_alloc_t;
   typedef alloc_t::uses_segment_manager_t         uses_segment_manager_t;
   typedef alloc_t::multiallocation_chain          multiallocation_chain;
   typedef alloc_t::pointer                        pointer;

   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(uses_segment_manager_t(declval<segment_manager_t*>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const uses_segment_manager_t&>().get_segment_manager())));

   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(alloc_t(declval<segment_manager_t*>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(alloc_t(declval<uses_segment_manager_t>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(alloc_t(declval<const alloc_t&>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(alloc_t(declval<alloc_t>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(alloc_t(declval<const related_alloc_t&>()))));

   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>().get_segment_manager())));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>().max_size())));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(swap(declval<alloc_t&>(), declval<alloc_t&>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>() == declval<const alloc_t&>())));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>() != declval<const alloc_t&>())));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>() == declval<const related_alloc_t&>())));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<const alloc_t&>() != declval<const related_alloc_t&>())));

   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<alloc_t&>().deallocate(declval<const pointer&>(), 1))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<alloc_t&>().deallocate_one(declval<const pointer&>()))));
   BOOST_INTERPROCESS_STATIC_ASSERT((noexcept(declval<alloc_t&>().deallocate_individual(declval<multiallocation_chain&>()))));

   BOOST_INTERPROCESS_STATIC_ASSERT((!noexcept(declval<alloc_t&>().allocate(1))));
   BOOST_INTERPROCESS_STATIC_ASSERT((!noexcept(declval<alloc_t&>().allocate_one())));
}

#endif

int main ()
{
   if(test::list_test<managed_shared_memory, MyShmList, true>())
      return 1;
   if(test::list_test<managed_shared_memory, MyShmListV1, true>())
      return 1;

   if(test::list_test<managed_shared_memory, MyOShmList, true>())
      return 1;
   if(test::list_test<managed_shared_memory, MyOShmListV1, true>())
      return 1;

   if(test::vector_test<managed_shared_memory, MyShmVector>())
      return 1;
   if(test::vector_test<managed_shared_memory, MyShmVectorV1>())
      return 1;

   if(test::vector_test<managed_shared_memory, MyOShmVector>())
      return 1;
   if(test::vector_test<managed_shared_memory, MyOShmVectorV1>())
      return 1;

   #if defined(BOOST_INTERPROCESS_64_BIT_POINTERS)
   //size_type is smaller than std::size_t
   if(test::list_test<test::managed_shared_memory_32
         , boost::container::list<int, allocator<int, test::managed_shared_memory_32::segment_manager> >, true>())
      return 1;
   if(test::vector_test<test::managed_shared_memory_32
         , boost::container::vector<int, allocator<int, test::managed_shared_memory_32::segment_manager> > >())
      return 1;
   #endif   //BOOST_INTERPROCESS_64_BIT_POINTERS

   //allocator<void> is used as a type erased allocator: it must convert
   //to and from allocators of other value types and compare with them
   {
      typedef allocator<void, managed_heap_memory::segment_manager> void_alloc_t;
      typedef allocator<int, managed_heap_memory::segment_manager>  int_alloc_t;
      managed_heap_memory heap(1024*1024);
      const void_alloc_t va(heap.get_segment_manager());
      const int_alloc_t ia(va);
      const void_alloc_t va2(ia);
      if(!(ia == va) || !(va == ia) || ia != va || va != ia)
         return 1;
      if(!(va2 == va) || va2 != va)
         return 1;
      boost::container::vector<int, int_alloc_t> v(va);
      v.push_back(1);
      if(v.get_allocator() != va)
         return 1;
   }

   //Tests for the allocator interface
   {
      typedef managed_heap_memory::segment_manager heap_sm_t;
      //Copies share the pool of the segment, so nothing propagates
      test::propagation_traits_test< allocator<int, heap_sm_t>, false, false, false, false>();
      if(test::allocator_compare_test< allocator<int, heap_sm_t> >())
         return 1;
      if(test::void_allocator_test< allocator<void, heap_sm_t> >())
         return 1;
      if(test::container_transfer_test< allocator<int, heap_sm_t> >())
         return 1;
      if(test::allocate_throws_bad_alloc_test< allocator<int, heap_sm_t> >())
         return 1;
      if(test::extended_allocator_test< allocator<int, heap_sm_t> >("allocator<int>"))
         return 1;
      if(test::extended_allocator_test< allocator<double, heap_sm_t> >("allocator<double>"))
         return 1;
      if(test::extended_allocator_test< allocator<oint_t, heap_sm_t> >("allocator<overaligned>"))
         return 1;
   }

   #if !defined(BOOST_NO_CXX11_NOEXCEPT) && !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES)
   test_construct_noexcept();
   #endif
   #if !defined(BOOST_NO_CXX11_NOEXCEPT)
   test_operations_noexcept();
   #endif
   test::vector_expands_backwards_test<shmem_allocator_t>();

   return 0;
}
