//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

//On Windows, mapped_region closes the handles of the synchronization
//objects of the region only with the native emulation
#if (defined(_WIN32) || defined(__WIN32__) || defined(WIN32)) && !defined(__CYGWIN__)

#define BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION

#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/core/lightweight_test.hpp>
#include "get_process_id_name.hpp"

using namespace boost::interprocess;

//The destructor must close the handles of all the synchronization objects of the region
void test_destroy_sync_handles(const shared_memory_object &mapping, offset_t offset, std::size_t size)
{
   dtl::sync_handles &handles = dtl::windows_intermodule_singleton<dtl::sync_handles>::get();
   const dtl::sync_id first_id, last_id;
   const void *first, *last;
   bool created = false;
   {
      mapped_region region(mapping, read_write, offset, size);
      first = region.get_address();
      last  = static_cast<const char*>(first) + region.get_size() - 1;
      handles.obtain_semaphore(first_id, first, &created);
      BOOST_TEST(created);
      handles.obtain_semaphore(last_id, last, &created);
      BOOST_TEST(created);
   }
   //New handles are created only if the old ones were closed
   handles.obtain_semaphore(first_id, first, &created);
   BOOST_TEST(created);
   handles.destroy_handle(first);
   handles.obtain_semaphore(last_id, last, &created);
   BOOST_TEST(created);
   handles.destroy_handle(last);
}

int main()
{
   const char *const name = test::get_process_id_name();
   shared_memory_object::remove(name);
   remove_shared_memory_on_destroy remover(name);
   shared_memory_object mapping(create_only, name, read_write);
   mapping.truncate(65536);
   test_destroy_sync_handles(mapping, 0, 4096);
   //The offset is not page aligned
   test_destroy_sync_handles(mapping, 1024, 4096);
   //The region is smaller than the distance from the start of the page
   test_destroy_sync_handles(mapping, 1024, 100);
   return boost::report_errors();
}

#else

int main()
{
   return 0;
}

#endif
