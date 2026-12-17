//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

// Tests that the state of native synchronization objects has the lifetime of
// the shared memory, not the lifetime of the handles of the kernel objects.
#define BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION 1

#include <boost/interprocess/detail/workaround.hpp>

#ifdef BOOST_INTERPROCESS_WINDOWS

#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/sync/interprocess_condition.hpp>
#include <boost/interprocess/sync/interprocess_mutex.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/sync/interprocess_semaphore.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include "boost_interprocess_check.hpp"
#include "get_process_id_name.hpp"
#include "util.hpp"
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

using namespace boost::interprocess;

typedef interprocess_semaphore sem_t_;

//Condition, its mutex and the value that the condition protects
struct cond_data
{
   cond_data()
      : value(0)
   {}

   interprocess_mutex     mtx;
   interprocess_condition cond;
   int                    value;
};

//Waits until the value is not zero, returns false on timeout
template<class TimePoint>
bool wait_value_until(cond_data &data, const TimePoint &abs_time)
{
   scoped_lock<interprocess_mutex> lock(data.mtx);
   while(!data.value){
      if(!data.cond.timed_wait(lock, abs_time))
         return data.value != 0;
   }
   return true;
}

bool wait_value(cond_data &data, unsigned ms)
{  return wait_value_until(data, test::ptime_delay_ms(ms));  }

void notify_value(cond_data &data)
{
   scoped_lock<interprocess_mutex> lock(data.mtx);
   data.value = 1;
   data.cond.notify_one();
}

static const char *exe_name;

template<class T>
T *get(const mapped_region &region, std::size_t pos = 0)
{  return static_cast<T*>(region.get_address()) + pos;  }

//The object under test is at the start of the memory, and the semaphore that
//tells that a child process started is at the end
static const std::size_t MemSize = 4096;

sem_t_ *ready_sem(const mapped_region &region)
{  return reinterpret_cast<sem_t_*>(static_cast<char*>(region.get_address()) + MemSize - sizeof(sem_t_));  }

unsigned take_all(sem_t_ &sem)
{
   unsigned n = 0;
   while(sem.try_wait())
      ++n;
   return n;
}

//Runs this program again and returns its exit code
int run_child(const char *command)
{
   std::string line("\"\"");
   line += exe_name;
   line += "\" ";
   line += command;
   line += " ";
   line += test::get_process_id_name();
   line += "\"";
   return std::system(line.c_str());
}

int child_main(const char *command, const char *shm_name)
{
   shared_memory_object shm(open_only, shm_name, read_write);
   mapped_region region(shm, read_write);
   if(std::strcmp(command, "create") == 0){
      sem_t_ * const sem = ::new(region.get_address()) sem_t_(3);
      sem->wait();
      sem->wait();
   }
   else if(std::strcmp(command, "recreate") == 0){
      get<sem_t_>(region)->~sem_t_();
      ::new(region.get_address()) sem_t_(5);
   }
   else if(std::strcmp(command, "create_cond") == 0){
      cond_data * const data = ::new(region.get_address()) cond_data;
      //Leave the internal semaphores with counts and waiters
      if(wait_value(*data, 10))
         return 1;
   }
   else if(std::strcmp(command, "wait_cond") == 0){
      //Tell the parent that this process starts, then block
      ready_sem(region)->post();
      if(!wait_value(*get<cond_data>(region), 30000))
         return 1;
   }
   else if(std::strcmp(command, "wait") == 0){
      //Tell the parent that this process starts, then block
      ready_sem(region)->post();
      if(!get<sem_t_>(region)->timed_wait(test::ptime_delay_ms(30000)))
         return 1;
   }
   return 0;
}

void test_unmapped_and_mapped_again(shared_memory_object &shm)
{
   {
      mapped_region region(shm, read_write);
      sem_t_ * const sem = ::new(region.get_address()) sem_t_(3);
      sem->wait();
      sem->wait();
   }
   mapped_region region(shm, read_write);
   BOOST_INTERPROCESS_CHECK(take_all(*get<sem_t_>(region)) == 1u);
}

void test_two_mappings(shared_memory_object &shm)
{
   mapped_region region2(shm, read_write);
   sem_t_ * const sem2 = get<sem_t_>(region2);
   {
      mapped_region region1(shm, read_write);
      sem_t_ * const sem1 = ::new(region1.get_address()) sem_t_(3);
      sem1->wait();
      sem2->wait();
   }
   BOOST_INTERPROCESS_CHECK(take_all(*sem2) == 1u);
}

void test_creator_process_exits(shared_memory_object &shm)
{
   mapped_region region(shm, read_write);
   BOOST_INTERPROCESS_CHECK(run_child("create") == 0);
   BOOST_INTERPROCESS_CHECK(take_all(*get<sem_t_>(region)) == 1u);
}

//The handle that this process has for the address is of the old semaphore
void test_recreated_by_other_process(shared_memory_object &shm)
{
   mapped_region region(shm, read_write);
   sem_t_ * const sem = ::new(region.get_address()) sem_t_(0);
   ::new(ready_sem(region)) sem_t_(0);
   BOOST_INTERPROCESS_CHECK(run_child("recreate") == 0);
   BOOST_INTERPROCESS_CHECK(take_all(*sem) == 5u);
   //Block to use the handle
   BOOST_INTERPROCESS_CHECK(!sem->timed_wait(test::ptime_delay_ms(10)));
   sem->~sem_t_();
   ready_sem(region)->~sem_t_();
}

struct child_launcher
{
   child_launcher(const char *command, int &result)
      : m_command(command), m_presult(&result)
   {}

   void operator()() const
   {  *m_presult = run_child(m_command);  }

   const char *m_command;
   int *m_presult;
};

void test_wake_other_process(shared_memory_object &shm)
{
   mapped_region region(shm, read_write);
   sem_t_ * const sem   = ::new(region.get_address()) sem_t_(0);
   sem_t_ * const ready = ::new(ready_sem(region)) sem_t_(0);

   int result = -1;
   ipcdetail::OS_thread_t thread;
   ipcdetail::thread_launch(thread, child_launcher("wait", result));
   ready->wait();
   ipcdetail::thread_sleep_ms(200);
   sem->post();
   ipcdetail::thread_join(thread);
   BOOST_INTERPROCESS_CHECK(result == 0);
   sem->~sem_t_();
   ready->~sem_t_();
}

void test_condition_wake_other_process(shared_memory_object &shm)
{
   mapped_region region(shm, read_write);
   cond_data * const data = ::new(region.get_address()) cond_data;
   sem_t_ * const ready = ::new(ready_sem(region)) sem_t_(0);

   int result = -1;
   ipcdetail::OS_thread_t thread;
   ipcdetail::thread_launch(thread, child_launcher("wait_cond", result));
   ready->wait();
   ipcdetail::thread_sleep_ms(200);
   notify_value(*data);
   ipcdetail::thread_join(thread);
   BOOST_INTERPROCESS_CHECK(result == 0);
   data->~cond_data();
   ready->~sem_t_();
}

void test_condition_creator_process_exits(shared_memory_object &shm)
{
   mapped_region region(shm, read_write);
   BOOST_INTERPROCESS_CHECK(run_child("create_cond") == 0);
   cond_data * const data = get<cond_data>(region);
   BOOST_INTERPROCESS_CHECK(!wait_value(*data, 10));
   notify_value(*data);
   BOOST_INTERPROCESS_CHECK(wait_value(*data, 10));
   data->~cond_data();
}

struct value_waiter
{
   value_waiter(cond_data &data, bool &result)
      : m_pdata(&data), m_presult(&result)
   {}

   void operator()() const
   {  *m_presult = wait_value(*m_pdata, 5000);  }

   cond_data *m_pdata;
   bool *m_presult;
};

//A thread waits through one mapping, the other mapping is removed
void test_condition_two_mappings(shared_memory_object &shm)
{
   mapped_region region2(shm, read_write);
   cond_data * const data2 = get<cond_data>(region2);
   bool result = false;
   ipcdetail::OS_thread_t thread;
   {
      mapped_region region1(shm, read_write);
      cond_data * const data1 = ::new(region1.get_address()) cond_data;
      //Use the condition through the first mapping
      BOOST_INTERPROCESS_CHECK(!wait_value(*data1, 10));
      ipcdetail::thread_launch(thread, value_waiter(*data2, result));
      ipcdetail::thread_sleep_ms(200);
   }
   notify_value(*data2);
   ipcdetail::thread_join(thread);
   BOOST_INTERPROCESS_CHECK(result);
   data2->~cond_data();
}

struct try_locker
{
   try_locker(interprocess_mutex &mtx, bool &locked)
      : m_pmtx(&mtx), m_plocked(&locked)
   {}

   void operator()() const
   {
      *m_plocked = m_pmtx->try_lock();
      if(*m_plocked)
         m_pmtx->unlock();
   }

   interprocess_mutex *m_pmtx;
   bool *m_plocked;
};

void test_locked_mutex_two_mappings(shared_memory_object &shm)
{
   mapped_region region2(shm, read_write);
   interprocess_mutex * const mtx2 = get<interprocess_mutex>(region2);
   {
      mapped_region region1(shm, read_write);
      interprocess_mutex * const mtx1 = ::new(region1.get_address()) interprocess_mutex;
      //Use both mappings, leave it locked
      mtx2->lock();
      mtx2->unlock();
      mtx1->lock();
   }
   for(int i = 0; i != 2; ++i){
      bool locked = false;
      ipcdetail::OS_thread_t thread;
      ipcdetail::thread_launch(thread, try_locker(*mtx2, locked));
      ipcdetail::thread_join(thread);
      //Locked in the first iteration, free in the second one
      BOOST_INTERPROCESS_CHECK(locked == (i == 1));
      if(i == 0)
         mtx2->unlock();
   }
   mtx2->~interprocess_mutex();
}

//Threads wait with and without timeouts. If a wake-up is lost the test hangs.
static const unsigned NumThreads = 8;
static const unsigned NumItems   = 20000;

struct consumer
{
   consumer(ipcdetail::winapi_semaphore &sem, bool timed)
      : m_psem(&sem), m_timed(timed)
   {}

   void operator()() const
   {
      for(unsigned i = 0; i != NumItems; ++i){
         if(m_timed)
            while(!m_psem->timed_wait(test::ptime_delay_ms(i % 2u))){}
         else
            m_psem->wait();
      }
   }

   ipcdetail::winapi_semaphore *m_psem;
   bool m_timed;
};

void test_no_lost_wakeups()
{
   ipcdetail::winapi_semaphore sem(0);
   ipcdetail::OS_thread_t threads[NumThreads];
   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_launch(threads[i], consumer(sem, i % 2u != 0u));

   //Post different amounts
   unsigned pending = NumThreads*NumItems;
   for(unsigned i = 0; pending; ++i){
      const unsigned n = 1u + i % 5u;
      const unsigned count = n < pending ? n : pending;
      sem.post(count);
      pending -= count;
      if(i % 64u == 0u)
         ipcdetail::thread_yield();
   }

   for(unsigned i = 0; i != NumThreads; ++i)
      ipcdetail::thread_join(threads[i]);
   BOOST_INTERPROCESS_CHECK(!sem.try_wait());
}

//A thread that takes the count can destroy the semaphore at once
struct poster
{
   explicit poster(sem_t_ * volatile &next)
      : m_pnext(&next)
   {}

   void operator()() const
   {
      for(unsigned i = 0; i != NumItems; ++i){
         while(!*m_pnext)
            ipcdetail::thread_yield();
         sem_t_ * const sem = *m_pnext;
         *m_pnext = 0;
         sem->post();
      }
   }

   sem_t_ * volatile *m_pnext;
};

void test_destroy_after_wait()
{
   sem_t_ * volatile next = 0;
   ipcdetail::OS_thread_t thread;
   ipcdetail::thread_launch(thread, poster(next));
   for(unsigned i = 0; i != NumItems; ++i){
      sem_t_ * const sem = new sem_t_(0);
      next = sem;
      sem->wait();
      delete sem;
   }
   ipcdetail::thread_join(thread);
}

int main(int argc, char **argv)
{
   if(argc == 3)
      return child_main(argv[1], argv[2]);

   exe_name = argv[0];
   const char * const shm_name = test::get_process_id_name();
   shared_memory_object::remove(shm_name);
   {
      shared_memory_object shm(create_only, shm_name, read_write);
      shm.truncate(MemSize);
      test_unmapped_and_mapped_again(shm);
      test_two_mappings(shm);
      test_creator_process_exits(shm);
      test_recreated_by_other_process(shm);
      test_wake_other_process(shm);
      test_locked_mutex_two_mappings(shm);
      test_condition_wake_other_process(shm);
      test_condition_creator_process_exits(shm);
      test_condition_two_mappings(shm);
   }
   shared_memory_object::remove(shm_name);
   test_no_lost_wakeups();
   test_destroy_after_wait();
   return 0;
}

#else

int main()
{
   return 0;
}

#endif
