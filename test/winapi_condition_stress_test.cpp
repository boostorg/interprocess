//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

// Stress test of the native condition variable: notify_one, notify_all and
// waits with and without timeouts. If a wake-up is lost, the test hangs.
#define BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION 1

#include <boost/interprocess/detail/workaround.hpp>

#ifdef BOOST_INTERPROCESS_WINDOWS

#include <boost/interprocess/sync/interprocess_condition.hpp>
#include <boost/interprocess/sync/interprocess_mutex.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include "boost_interprocess_check.hpp"
#include "util.hpp"

using namespace boost::interprocess;

typedef scoped_lock<interprocess_mutex> lock_t;

static const unsigned NumThreads = 8;
static const unsigned NumItems   = 20000;
static const unsigned NumRounds  = 2000;
static const unsigned MaxItems   = 3;

struct shared_data
{
   shared_data()
      : items(0), consumed(0), round(0), arrived(0)
   {}

   interprocess_mutex     mtx;
   interprocess_condition items_cond;
   interprocess_condition space_cond;
   interprocess_condition round_cond;
   unsigned items;
   unsigned consumed;
   unsigned round;
   unsigned arrived;
};

//Odd consumers wait with timeouts of 0 and 1 ms, even consumers without
struct consumer
{
   consumer(shared_data &data, unsigned id)
      : m_pdata(&data), m_id(id)
   {}

   void operator()() const
   {
      shared_data &d = *m_pdata;
      for(;;){
         lock_t lock(d.mtx);
         while(!d.items && d.consumed != NumThreads*NumItems){
            if(m_id % 2u)
               d.items_cond.timed_wait(lock, test::ptime_delay_ms(m_id % 4u == 1u ? 0u : 1u));
            else
               d.items_cond.wait(lock);
         }
         if(d.consumed == NumThreads*NumItems)
            return;
         --d.items;
         ++d.consumed;
         d.space_cond.notify_one();
         if(d.consumed == NumThreads*NumItems)
            d.items_cond.notify_all();
      }
   }

   shared_data *m_pdata;
   unsigned m_id;
};

//All threads wait until the last one arrives, that calls notify_all
struct barrier_user
{
   explicit barrier_user(shared_data &data)
      : m_pdata(&data)
   {}

   void operator()() const
   {
      shared_data &d = *m_pdata;
      for(unsigned r = 1; r <= NumRounds; ++r){
         lock_t lock(d.mtx);
         if(++d.arrived == NumThreads*r){
            d.round = r;
            d.round_cond.notify_all();
         }
         else{
            while(d.round != r)
               d.round_cond.wait(lock);
         }
      }
   }

   shared_data *m_pdata;
};

int main()
{
   shared_data data;
   ipcdetail::OS_thread_t threads[NumThreads];

   //Producer with a bounded queue
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_launch(threads[i], consumer(data, i));
   for(unsigned i = 0; i != NumThreads*NumItems; ++i){
      lock_t lock(data.mtx);
      while(data.items >= MaxItems)
         data.space_cond.wait(lock);
      ++data.items;
      if(i % 7u == 0u)
         data.items_cond.notify_all();
      else
         data.items_cond.notify_one();
   }
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_join(threads[i]);
   BOOST_INTERPROCESS_CHECK(data.consumed == NumThreads*NumItems);

   //Barrier
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_launch(threads[i], barrier_user(data));
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_join(threads[i]);
   BOOST_INTERPROCESS_CHECK(data.round == NumRounds);
   return 0;
}

#else

int main()
{
   return 0;
}

#endif
