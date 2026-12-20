//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2004-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

// enable timeout feature
#define BOOST_INTERPROCESS_TIMEOUT_WHEN_LOCKING_DURATION_MS boost::interprocess::test::FailTimeoutMs
#define BOOST_INTERPROCESS_ENABLE_TIMEOUT_WHEN_LOCKING

#include "util.hpp"
#include <boost/assert.hpp>
#include <boost/interprocess/sync/interprocess_mutex.hpp>
#include <boost/interprocess/sync/interprocess_recursive_mutex.hpp>
#include <boost/interprocess/sync/spin/mutex.hpp>
#include <boost/interprocess/sync/interprocess_semaphore.hpp>
#include <boost/interprocess/exceptions.hpp>
#include "mutex_test_template.hpp"

//A semaphore wait that nobody posts must fail with timeout_when_waiting_error
//after the library timeout
void test_semaphore_wait_timeout()
{
   using namespace boost::interprocess;
   interprocess_semaphore sem(0u);

   //Wait on a semaphore with a count of zero
   const boost::uint64_t start_us = test::elapsed_now_us();
   error_code_t err = no_error;
   BOOST_INTERPROCESS_TRY{
      sem.wait();
   }
   BOOST_INTERPROCESS_CATCH(interprocess_exception &e){
      err = e.get_error_code();
   } BOOST_INTERPROCESS_CATCH_END
   const boost::uint64_t elapsed_us = test::elapsed_now_us() - start_us;

   //The error must come from waiting for the timeout
   BOOST_INTERPROCESS_CHECK(err == timeout_when_waiting_error);
   BOOST_INTERPROCESS_CHECK(test::waited_at_least(elapsed_us, test::FailTimeoutMs));
}

int main ()
{
   using namespace boost::interprocess;
   test::test_mutex_lock_timeout<interprocess_mutex>();
   test::test_mutex_lock_timeout<interprocess_recursive_mutex>();
   test::test_mutex_lock_timeout<dtl::spin_mutex>();
   test_semaphore_wait_timeout();

   return 0;
}
