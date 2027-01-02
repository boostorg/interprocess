//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2007-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////
#define BOOST_CONTAINER_ADAPTIVE_NODE_POOL_CHECK_INVARIANTS
#include "node_pool_test.hpp"
#include <boost/interprocess/allocators/detail/adaptive_node_pool.hpp>
#include <boost/interprocess/managed_external_buffer.hpp>
#include <boost/interprocess/managed_heap_memory.hpp>
#include <cstddef>
#include <cstring>
#include <vector>

using namespace boost::interprocess;
typedef managed_shared_memory::segment_manager segment_manager_t;

//Pools with a different limit of the block alignment, like pools created by different
//versions of the library, can transfer their blocks.
bool different_block_alignment_test()
{
   typedef managed_heap_memory::segment_manager heap_segment_manager_t;
   typedef dtl::private_adaptive_node_pool
      <heap_segment_manager_t, 1024u, 64, 2, 5, 0> node_pool_t;
   //Same pool without the limit
   typedef boost::container::dtl::private_adaptive_node_pool_impl_rt
      < heap_segment_manager_t::segment_manager_base_type
      , ::boost::container::adaptive_pool_flag::size_ordered |
        ::boost::container::adaptive_pool_flag::address_ordered
      > pool_t;

   managed_heap_memory segment(4u*1024u*1024u);
   heap_segment_manager_t *const mngr = segment.get_segment_manager();
   const std::size_t free_memory = segment.get_free_memory();
   {
      pool_t limited  (mngr, 1024u, 64u, 2u, 5u, 1u, 4096u);
      pool_t unlimited(mngr, 1024u, 64u, 2u, 5u, 1u);
      if(limited.get_real_num_node() == unlimited.get_real_num_node())
         return false;

      std::vector<void*> limited_nodes, unlimited_nodes;
      for(std::size_t i = 0; i != 200u; ++i){
         limited_nodes.push_back(limited.allocate_node());
         unlimited_nodes.push_back(unlimited.allocate_node());
      }

      //Each pool takes the nodes of the other
      limited.swap(unlimited);
      for(std::size_t i = 0; i != 200u; ++i){
         unlimited.deallocate_node(limited_nodes[i]);
         if(i % 2u)
            limited.deallocate_node(unlimited_nodes[i]);
      }

      //Now "unlimited" has no nodes, and takes the remaining nodes of "limited"
      unlimited = boost::move(limited);
      for(std::size_t i = 0; i != 200u; i += 2u)
         unlimited.deallocate_node(unlimited_nodes[i]);

      //The source can be used again
      limited.deallocate_node(limited.allocate_node());
   }
   //All the memory was returned
   if(!segment.check_sanity() || segment.get_free_memory() != free_memory)
      return false;

   //The pools of Interprocess use the limit
   node_pool_t pool(mngr);
   pool_t same_pool(mngr, 1024u, 64u, 2u, 5u, 1u, dtl::adaptive_pool_max_block_alignment);
   return pool.get_real_num_node() == same_pool.get_real_num_node();
}

//The same segment in two addresses that have only the alignment that the
//operating system guarantees. A copy of a buffer simulates the second mapping.
template<std::size_t NodeSize>
bool segment_in_other_address_test()
{
   typedef dtl::shared_adaptive_node_pool
      <managed_external_buffer::segment_manager, NodeSize, 64, 2, 5, 0>    node_pool_t;
   typedef managed_external_buffer::handle_t                               handle_t;

   const std::size_t map_align    = dtl::adaptive_pool_max_block_alignment;
   const std::size_t segment_size = 256u*map_align;
   const std::size_t num_nodes    = 100u;

   //The first address is a multiple of big_align, the second is only a multiple of map_align
   const std::size_t big_align = 64u*map_align;
   std::vector<char> memory(2u*segment_size + 2u*big_align);
   const std::size_t misalignment = reinterpret_cast<std::size_t>(&memory[0]) % big_align;
   char *const first  = &memory[0] + (big_align - misalignment);
   char *const second = first + segment_size + map_align;

   //Allocate in the first address
   managed_external_buffer segment1(create_only, first, segment_size);
   const std::size_t free_memory = segment1.get_free_memory();
   node_pool_t *const pool1 = segment1.construct<node_pool_t>("pool")(segment1.get_segment_manager());
   std::vector<handle_t> handles;
   for(std::size_t i = 0; i != num_nodes; ++i){
      void *const node = pool1->allocate_node();
      std::memset(node, int(i), NodeSize);
      handles.push_back(segment1.get_handle_from_address(node));
   }

   //Check and deallocate in the second address
   std::memcpy(second, first, segment_size);
   managed_external_buffer segment2(open_only, second, segment_size);
   node_pool_t *const pool2 = segment2.find<node_pool_t>("pool").first;
   if(!pool2)
      return false;

   for(std::size_t i = 0; i != num_nodes; ++i){
      char *const node = static_cast<char*>(segment2.get_address_from_handle(handles[i]));
      if(node[0] != char(i) || node[NodeSize-1u] != char(i))
         return false;
      pool2->deallocate_node(node);
   }
   segment2.destroy_ptr(pool2);

   //All the memory was returned
   return segment2.check_sanity() && segment2.get_free_memory() == free_memory;
}

bool segments_in_other_address_test()
{
   const std::size_t limit = dtl::adaptive_pool_max_block_alignment;
   return segment_in_other_address_test<48u>()
      &&  segment_in_other_address_test<limit/16u>()
      &&  segment_in_other_address_test<limit/8u>()
      &&  segment_in_other_address_test<limit/4u - 24u>()
      &&  segment_in_other_address_test<limit/4u>()
      &&  segment_in_other_address_test<limit/2u>()
      &&  segment_in_other_address_test<limit - 128u>();
}

int main ()
{
   {  //Private, normal alignment, small data
      typedef dtl::private_adaptive_node_pool
         <segment_manager_t, 1u, 64, 64, 5, 0> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }
   {  //Private, small alignment, small data
      typedef dtl::private_adaptive_node_pool
         <segment_manager_t, 1u, 64, 64, 5, 2> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }
   {  //Private, normal alignment
      typedef dtl::private_adaptive_node_pool
         <segment_manager_t, sizeof(void*), 64, 64, 5, 0> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }
   {  //Private, overaligned
      typedef dtl::private_adaptive_node_pool
         <segment_manager_t, sizeof(void*), 64, 64, 5, sizeof(void*)*4U> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }

   {  //Shared, normal alignment
      typedef dtl::shared_adaptive_node_pool
         <segment_manager_t, 4u, 64, 64, 5, 0> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }
   {  //Shared, overaligned
      typedef dtl::shared_adaptive_node_pool
         <segment_manager_t, sizeof(void*), 64, 64, 5, sizeof(void*) * 4u> node_pool_t;

      if (!test::test_all_node_pool<node_pool_t>())
         return 1;
   }

   if (!different_block_alignment_test())
      return 1;

   if (!segments_in_other_address_test())
      return 1;

   return 0;
}
