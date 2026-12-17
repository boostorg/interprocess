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

using namespace boost::interprocess;

//The wrapper must report that Windows can't create or open a semaphore
static bool test_wrapper_failure()
{
   const std::string name(test::add_to_process_id_name("_semfail"));

   //Open a semaphore that does not exist
   ipcdetail::winapi_semaphore_wrapper sem;
   if(sem.open_semaphore(name.c_str()) || sem.handle())
      return false;

   //Create a semaphore with the name of an existing mutex
   ipcdetail::winapi_mutex_wrapper mut;
   if(!mut.open_or_create(name.c_str(), permissions()))
      return false;
   bool created = true;
   if(sem.open_or_create(name.c_str(), 0, ipcdetail::winapi_semaphore_wrapper::MaxCount, permissions(), created)
      || created || sem.handle())
      return false;
   mut.close();

   //After a failure, the same wrapper can create a semaphore
   if(!sem.open_or_create(name.c_str(), 1, ipcdetail::winapi_semaphore_wrapper::MaxCount, permissions(), created)
      || !created || !sem.handle())
      return false;

   //Now the semaphore exists, so it can be opened
   ipcdetail::winapi_semaphore_wrapper sem2;
   return sem2.open_semaphore(name.c_str()) && sem2.try_wait() && !sem.try_wait();
}

//The constructor must throw if Windows can't create the semaphore
static bool test_constructor_failure()
{
   typedef ipcdetail::winapi_named_semaphore semaphore_t;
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

int main()
{
   if(!test_wrapper_failure())
      return 1;
   if(!test_constructor_failure())
      return 2;
   return test::test_named_semaphore<ipcdetail::winapi_named_semaphore>();
}

#else

int main()
{
   return 0;
}

#endif
