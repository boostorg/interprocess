//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

// Stress test of named conditions: notify_one, notify_all and waits with and
// without timeouts. If a wake-up is lost, the test hangs. On Windows, the
// test also runs the native named condition, that uses algorithm 8a.

#include <boost/interprocess/sync/named_condition.hpp>
#include <boost/interprocess/sync/named_mutex.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include "boost_interprocess_check.hpp"
#include "get_process_id_name.hpp"
#include "util.hpp"
#include <string>

#ifdef BOOST_INTERPROCESS_WINDOWS
#include <boost/interprocess/sync/windows/named_condition.hpp>
#include <boost/interprocess/sync/windows/named_mutex.hpp>
#endif

using namespace boost::interprocess;

static const unsigned NumThreads = 8;
static const unsigned NumItems   = 5000;
static const unsigned NumRounds  = 500;
static const unsigned MaxItems   = 3;

static std::string object_name(const char *suffix)
{  return std::string(test::add_to_process_id_name(suffix));  }

template<class Cond, class Mutex>
struct object_names
{
   object_names()
      : mtx(object_name("_stress_mtx"))
      , items(object_name("_stress_items"))
      , space(object_name("_stress_space"))
      , round(object_name("_stress_round"))
   {  this->remove();  }

   ~object_names()
   {  this->remove();  }

   void remove() const
   {
      Mutex::remove(mtx.c_str());
      Cond::remove(items.c_str());
      Cond::remove(space.c_str());
      Cond::remove(round.c_str());
   }

   const std::string mtx, items, space, round;
};

template<class Cond, class Mutex>
struct shared_data
{
   typedef scoped_lock<Mutex> lock_t;

   explicit shared_data(const object_names<Cond, Mutex> &names)
      : mtx(create_only, names.mtx.c_str())
      , items_cond(create_only, names.items.c_str())
      , space_cond(create_only, names.space.c_str())
      , round_cond(create_only, names.round.c_str())
      , items(0), consumed(0), round(0), arrived(0)
   {}

   Mutex mtx;
   Cond  items_cond;
   Cond  space_cond;
   Cond  round_cond;
   unsigned items;
   unsigned consumed;
   unsigned round;
   unsigned arrived;
};

//Odd consumers wait with timeouts of 0 and 1 ms, even consumers without
template<class Data>
struct consumer
{
   typedef typename Data::lock_t lock_t;

   consumer(Data &data, unsigned id)
      : m_pdata(&data), m_id(id)
   {}

   void operator()() const
   {
      Data &d = *m_pdata;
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

   Data *m_pdata;
   unsigned m_id;
};

//All threads wait until the last one arrives, that calls notify_all
template<class Data>
struct barrier_user
{
   typedef typename Data::lock_t lock_t;

   explicit barrier_user(Data &data)
      : m_pdata(&data)
   {}

   void operator()() const
   {
      Data &d = *m_pdata;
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

   Data *m_pdata;
};

template<class Cond, class Mutex>
void test_stress()
{
   typedef shared_data<Cond, Mutex> data_t;
   typedef typename data_t::lock_t lock_t;

   const object_names<Cond, Mutex> names;
   data_t data(names);
   ipcdetail::OS_thread_t threads[NumThreads];

   //Producer with a bounded queue
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_launch(threads[i], consumer<data_t>(data, i));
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
      ipcdetail::thread_launch(threads[i], barrier_user<data_t>(data));
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_join(threads[i]);
   BOOST_INTERPROCESS_CHECK(data.round == NumRounds);
}

int main()
{
   test_stress<named_condition, named_mutex>();
   #ifdef BOOST_INTERPROCESS_WINDOWS
   test_stress<ipcdetail::winapi_named_condition, ipcdetail::winapi_named_mutex>();
   #endif
   return 0;
}
