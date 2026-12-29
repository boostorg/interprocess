//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2004-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/detail/workaround.hpp>

#ifdef BOOST_INTERPROCESS_WINDOWS
#include <boost/interprocess/sync/windows/named_semaphore.hpp>
#include <boost/interprocess/sync/windows/winapi_mutex_wrapper.hpp>
#include <boost/interprocess/sync/windows/winapi_semaphore_wrapper.hpp>
#include "named_semaphore_test_helpers.hpp"
#include <string>
#include <boost/interprocess/detail/shared_dir_helpers.hpp>
#include <boost/interprocess/detail/os_file_functions.hpp>

using namespace boost::interprocess;

//The wrapper must report that Windows can't create or open a semaphore
static bool test_wrapper_failure()
{
   const std::string name(test::add_to_process_id_name("_semfail"));

   //Open a semaphore that does not exist
   dtl::winapi_semaphore_wrapper sem;
   if(sem.open_semaphore(name.c_str()) || sem.handle())
      return false;

   //Create a semaphore with the name of an existing mutex
   dtl::winapi_mutex_wrapper mut;
   if(!mut.open_or_create(name.c_str(), permissions()))
      return false;
   bool created = true;
   if(sem.open_or_create(name.c_str(), 0, dtl::winapi_semaphore_wrapper::MaxCount, permissions(), created)
      || created || sem.handle())
      return false;
   mut.close();

   //After a failure, the same wrapper can create a semaphore
   if(!sem.open_or_create(name.c_str(), 1, dtl::winapi_semaphore_wrapper::MaxCount, permissions(), created)
      || !created || !sem.handle())
      return false;

   //Now the semaphore exists, so it can be opened
   dtl::winapi_semaphore_wrapper sem2;
   return sem2.open_semaphore(name.c_str()) && sem2.try_wait() && !sem.try_wait();
}

//The constructor must throw if Windows can't create the semaphore
static bool test_constructor_failure()
{
   typedef dtl::winapi_named_semaphore semaphore_t;
   const std::string name(test::add_to_process_id_name("_semctor"));
   semaphore_t::remove(name.c_str());

   bool thrown = false;
   BOOST_INTERPROCESS_TRY{
      //This count is bigger than the maximum count of a Windows semaphore
      const semaphore_t sem(create_only, name.c_str(), 0x80000000u);
      (void)sem;
   }
   BOOST_INTERPROCESS_CATCH(interprocess_exception &){
      thrown = true;
   } BOOST_INTERPROCESS_CATCH_END
   semaphore_t::remove(name.c_str());
   return thrown;
}

//A file that the creator has not initialized yet (size 0): open_only must
//not initialize it with default values
int test_open_uninitialized()
{
   const char *const name = test::get_process_id_name();
   dtl::winapi_named_semaphore::remove(name);
   std::string path;
   dtl::create_shared_dir_cleaning_old_and_get_filepath(name, path);
   file_handle_t hnd = dtl::create_new_file(path.c_str(), read_write);
   if(hnd == dtl::invalid_file())
      return 1;
   dtl::close_file(hnd);
   bool thrown = false;
   BOOST_INTERPROCESS_TRY{
      dtl::winapi_named_semaphore sem(open_only, name);
   }
   BOOST_INTERPROCESS_CATCH(interprocess_exception &){
      thrown = true;
   } BOOST_INTERPROCESS_CATCH_END
   dtl::winapi_named_semaphore::remove(name);
   return thrown ? 0 : 1;
}

int main()
{
   if(!test_wrapper_failure())
      return 1;
   if(!test_constructor_failure())
      return 2;
   if(0 != test_open_uninitialized())
      return 3;
   return test::test_named_semaphore<dtl::winapi_named_semaphore>();
}

#else

int main()
{
   return 0;
}

#endif
