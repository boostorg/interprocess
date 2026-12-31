//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2004-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/managed_shared_memory.hpp>
#include <boost/container/list.hpp>
#include <boost/container/vector.hpp>
#include <boost/interprocess/allocators/private_node_allocator.hpp>
#include "movable_int.hpp"
#include "list_test.hpp"
#include "vector_test.hpp"
#include "allocator_test_utils.hpp"

using namespace boost::interprocess;

typedef test::overaligned_copyable_int oint_t;

//We will work with wide characters for shared memory objects
//Alias an integer node allocator type
typedef private_node_allocator
   <int, managed_shared_memory::segment_manager> priv_node_allocator_t;
typedef dtl::private_node_allocator_v1
   <int, managed_shared_memory::segment_manager> priv_node_allocator_v1_t;
typedef private_node_allocator
   < oint_t, managed_shared_memory::segment_manager> shmem_onode_allocator_t;
typedef dtl::private_node_allocator_v1
   < oint_t, managed_shared_memory::segment_manager> shmem_onode_allocator_v1_t;

namespace boost {
namespace interprocess {

//Explicit instantiations to catch compilation errors
template class private_node_allocator<int, managed_shared_memory::segment_manager>;
template class private_node_allocator<oint_t, managed_shared_memory::segment_manager>;
template class private_node_allocator<void, managed_shared_memory::segment_manager>;

namespace dtl {

template class dtl::private_node_allocator_v1<int, managed_shared_memory::segment_manager>;
template class dtl::private_node_allocator_v1<oint_t, managed_shared_memory::segment_manager>;
template class dtl::private_node_allocator_v1<void, managed_shared_memory::segment_manager>;

}}}

//Alias list types
typedef boost::container::list<int, priv_node_allocator_t>     MyShmList;
typedef boost::container::list<int, priv_node_allocator_v1_t>  MyShmListV1;
typedef boost::container::list<oint_t, shmem_onode_allocator_t>    MyOShmList;
typedef boost::container::list<oint_t, shmem_onode_allocator_v1_t> MyOShmListV1;

//Alias vector types
typedef boost::container::vector<int, priv_node_allocator_t>     MyShmVector;
typedef boost::container::vector<int, priv_node_allocator_v1_t>  MyShmVectorV1;
typedef boost::container::vector<oint_t, shmem_onode_allocator_t>    MyOShmVector;
typedef boost::container::vector<oint_t, shmem_onode_allocator_v1_t> MyOShmVectorV1;

int main ()
{
   if(test::list_test<managed_shared_memory, MyShmList, true>(false))
      return 1;
   if(test::list_test<managed_shared_memory, MyShmListV1, true>(false))
      return 1;

   if(test::list_test<managed_shared_memory, MyOShmList, true>(false))
      return 1;
   if(test::list_test<managed_shared_memory, MyOShmListV1, true>(false))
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
         , boost::container::list<int, private_node_allocator<int, test::managed_shared_memory_32::segment_manager> >, true>(false))
      return 1;
   if(test::vector_test<test::managed_shared_memory_32
         , boost::container::vector<int, private_node_allocator<int, test::managed_shared_memory_32::segment_manager> > >())
      return 1;
   #endif   //BOOST_INTERPROCESS_64_BIT_POINTERS

   //Tests for the allocator interface
   {
      typedef managed_heap_memory::segment_manager heap_sm_t;
      //Each copy has its own pool, so the allocator moves with the nodes
      test::propagation_traits_test< private_node_allocator<int, heap_sm_t>, false, true, true, false>();
      if(test::allocator_compare_test< private_node_allocator<int, heap_sm_t> >(false))
         return 1;
      if(test::void_allocator_test< private_node_allocator<void, heap_sm_t> >(false))
         return 1;
      if(test::container_transfer_test< private_node_allocator<int, heap_sm_t> >())
         return 1;
      if(test::private_allocator_move_test< private_node_allocator<int, heap_sm_t> >())
         return 1;
      if(test::allocate_throws_bad_alloc_test< private_node_allocator<int, heap_sm_t> >())
         return 1;
      if(test::extended_pool_allocator_test< private_node_allocator<int, heap_sm_t> >("private_node_allocator<int>"))
         return 1;
      if(test::extended_pool_allocator_test< private_node_allocator<double, heap_sm_t> >("private_node_allocator<double>"))
         return 1;
      if(test::extended_pool_allocator_test< private_node_allocator<oint_t, heap_sm_t> >("private_node_allocator<overaligned>"))
         return 1;
      test::pool_allocator_noexcept_test< private_node_allocator<int, heap_sm_t>, true>();
      test::pool_allocator_noexcept_test< dtl::private_node_allocator_v1<int, heap_sm_t>, true>();
      test::related_allocator_compare_noexcept_test< private_node_allocator<int, heap_sm_t> >();
      test::allocator_assignment_noexcept_test< private_node_allocator<int, heap_sm_t> >();
      test::allocator_assignment_noexcept_test< dtl::private_node_allocator_v1<int, heap_sm_t> >();
      test::vector_expands_backwards_test< private_node_allocator<int, heap_sm_t> >();
   }

   return 0;
}
