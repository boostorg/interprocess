//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/sync/spin/wait.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include "boost_interprocess_check.hpp"

using namespace boost::interprocess;

//busy_yield must do busy_limit steps in a system with more than one core and
//none in a system with one core. Then it must return false and do nothing.
void test_busy_yield(spin_wait &swait)
{
   const unsigned int expected =
      ipcdetail::get_num_cores() > 1u ? swait.busy_limit() : 0u;

   //Count the busy steps
   unsigned int steps = 0u;
   while(swait.busy_yield()){
      ++steps;
      BOOST_INTERPROCESS_CHECK(steps <= swait.busy_limit());
   }
   BOOST_INTERPROCESS_CHECK(steps == expected);

   //The busy steps are exhausted
   BOOST_INTERPROCESS_CHECK(!swait.busy_yield());
   BOOST_INTERPROCESS_CHECK(!swait.busy_yield());

   //yield continues with the yield and sleep steps
   const unsigned int count = swait.count();
   for(unsigned int i = 0u; i != 4u; ++i){
      swait.yield();
   }
   BOOST_INTERPROCESS_CHECK(swait.count() >= count + 4u);

   //After a reset, the busy steps start again
   swait.reset();
   steps = 0u;
   while(swait.busy_yield()){
      ++steps;
   }
   BOOST_INTERPROCESS_CHECK(steps == expected);
}

int main()
{
   //Default busy steps
   {
      spin_wait swait;
      BOOST_INTERPROCESS_CHECK(swait.busy_limit() == spin_wait::nop_pause_limit);
      test_busy_yield(swait);
   }

   //Other busy steps
   {
      spin_wait swait(128u);
      BOOST_INTERPROCESS_CHECK(swait.busy_limit() == 128u);
      test_busy_yield(swait);
   }

   //No busy steps
   {
      spin_wait swait(0u);
      BOOST_INTERPROCESS_CHECK(!swait.busy_yield());
      swait.yield();
      BOOST_INTERPROCESS_CHECK(swait.count() != 0u);
   }

   //yield must do the busy steps first, then continue
   {
      spin_wait swait(8u);
      for(unsigned int i = 0u; i != 8u; ++i){
         swait.yield();
      }
      BOOST_INTERPROCESS_CHECK(!swait.busy_yield());
      swait.yield();
   }
   return 0;
}
