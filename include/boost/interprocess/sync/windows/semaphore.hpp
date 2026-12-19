//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_WINDOWS_SEMAPHORE_HPP
#define BOOST_INTERPROCESS_DETAIL_WINDOWS_SEMAPHORE_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/detail/win32_api.hpp>
#include <boost/interprocess/detail/windows_intermodule_singleton.hpp>
#include <boost/interprocess/sync/windows/sync_utils.hpp>
#include <boost/interprocess/sync/windows/winapi_semaphore_wrapper.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/assert.hpp>
#include <boost/cstdint.hpp>


namespace boost {
namespace interprocess {
namespace ipcdetail {

//!Semaphore that can be placed in shared memory.
//!
//!The kernel semaphore of a synchronization object exists only while a
//!process has a handle to it, and a process opens it only when it uses the
//!object. So the kernel semaphore can't store the count: the count is in
//!shared memory, and the kernel semaphore is only used to block threads and
//!to wake them.
//!
//!State:
//!
//!m_state is a 64 bit value with two 32 bit parts. Every change to m_state is
//!one compare and swap, so the two parts always change together:
//!
//! - Low part, the count.
//! - High part, the registered waiters: the threads that found a zero count
//!   and that no post has selected yet.
//!
//!The kernel semaphore starts at zero. Its count is the number of wake-ups
//!that posts released and that no thread has consumed yet.
//!
//!Operations:
//!
//! - try_wait: if the count is not zero, decrements it. It never blocks and
//!   never uses the kernel semaphore.
//!
//! - wait and timed_wait: first call try_wait. If it fails, open the handle of
//!   the kernel semaphore, then, in one step, decrement the count or, if the
//!   count is zero, register (increment the waiters). A registered thread
//!   blocks on the kernel semaphore. When it wakes up, it is not registered,
//!   so it does the same step again: take the count or register again.
//!
//! - post(n): in one step, add n to the count and select
//!   k = min(n, waiters) registered waiters (decrement the waiters by k).
//!   Then release the kernel semaphore k times. If there are no waiters,
//!   post doesn't use the kernel semaphore.
//!
//! - Timeout: the thread unregisters (decrements the waiters). If the waiters
//!   are zero, a post has already selected the thread, and the wake-up is in
//!   the kernel semaphore or will be there soon. The thread consumes it
//!   without blocking if it is there. Then it calls try_wait, so it returns
//!   true if there is a count.
//!
//!Why no wake-up is lost:
//!
//!A thread registers only if the count is zero in the same step. A post that
//!comes after that step sees the registration and selects a waiter. A thread
//!opens its handle before it registers, so the kernel semaphore exists when a
//!post releases it.
//!
//!A post can select a waiter and a different blocked thread can consume the
//!wake-up. That is correct: the threads are not distinguishable. The total of
//!registered waiters plus wake-ups that are not consumed is never less than
//!the number of blocked threads. If the count is not zero, a blocked thread
//!can't stay blocked: there is a wake-up for it, or a thread that will check
//!the count again.
//!
//!Additional wake-ups:
//!
//!The total above can be more than the number of blocked threads. Then a
//!thread can wake up and find a zero count. That is not an error: the thread
//!registers and blocks again, and wait and timed_wait return only when they
//!take a count. The causes are:
//!
//! - A thread that times out after a post selected it, but before the wake-up
//!   is in the kernel semaphore.
//! - A waiting thread that throws, or whose process is killed.
//!
//!Each cause adds one registration or one wake-up that is not consumed, and
//!it stays until a thread consumes it. A post releases at most one wake-up for
//!each count that it adds, so the additional wake-ups are never more than the
//!counts posted.
//!
//!Destruction:
//!
//!A thread that takes a count can destroy the semaphore at once, or another
//!process can reuse its memory. So post doesn't touch the shared memory after
//!the step that adds the count. Before that step, post marks the handle of
//!this process as used, so no thread of this process can close it before the
//!release. The handles are not locked during the release.
class winapi_semaphore
{
   winapi_semaphore(const winapi_semaphore &);
   winapi_semaphore &operator=(const winapi_semaphore &);
   public:

   winapi_semaphore(unsigned int initialCount);
   ~winapi_semaphore();

   void post(unsigned int release_count = 1);
   void wait();
   bool try_wait();
   template<class TimePoint> bool timed_wait(const TimePoint &abs_time);

   private:
   static boost::uint32_t count(boost::uint64_t state)
   {  return static_cast<boost::uint32_t>(state);  }

   static boost::uint32_t waiters(boost::uint64_t state)
   {  return static_cast<boost::uint32_t>(state >> 32u);  }

   static boost::uint64_t make_state(boost::uint32_t nwaiters, boost::uint32_t ncount)
   {  return (static_cast<boost::uint64_t>(nwaiters) << 32u) | ncount;  }

   boost::uint64_t read_state();

   bool cas_state(boost::uint64_t &expected, boost::uint64_t desired);

   bool take_or_register();
   bool unregister();
   bool after_timeout(winapi_semaphore_functions &sem);
   template<class Blocker> bool priv_wait(const Blocker &blocker);

   struct infinite_blocker
   {
      bool operator()(winapi_semaphore_functions &sem) const
      {  sem.wait(); return true;  }
   };

   template<class TimePoint>
   struct timed_blocker
   {
      explicit timed_blocker(const TimePoint &abs_time)
         : m_abs_time(abs_time)
      {}

      bool operator()(winapi_semaphore_functions &sem) const
      {  return sem.timed_wait(m_abs_time);  }

      private:
      timed_blocker &operator=(const timed_blocker &);
      const TimePoint &m_abs_time;
   };

   //Ends the use of the handle that use_semaphore returned
   struct semaphore_use
   {
      explicit semaphore_use(volatile boost::uint32_t *uses)
         : m_uses(uses)
      {}

      ~semaphore_use()
      {  sync_handles::end_use_semaphore(m_uses);  }

      private:
      semaphore_use(const semaphore_use &);
      semaphore_use &operator=(const semaphore_use &);
      volatile boost::uint32_t * const m_uses;
   };

   //Unregisters the waiter if the wait throws. If a post has already selected
   //the thread, its wake-up is not consumed: that needs a check of the count
   //(see after_timeout) and the wait can't take the count if it throws.
   struct registration
   {
      explicit registration(winapi_semaphore &sem)
         : m_psem(&sem)
      {}

      ~registration()
      {  if(m_psem) (void)m_psem->unregister();  }

      void release()
      {  m_psem = 0;  }

      private:
      registration(const registration &);
      registration &operator=(const registration &);
      winapi_semaphore *m_psem;
   };

   const sync_id id_;
   volatile __int64 m_state;
};

inline winapi_semaphore::winapi_semaphore(unsigned int initialCount)
   : id_(), m_state(static_cast<__int64>(make_state(0u, initialCount)))
{
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   //Create the kernel semaphore now to report errors in the constructor
   bool open_or_created;
   handles.obtain_semaphore(this->id_, this, &open_or_created);
   //The semaphore must be created, never opened
   BOOST_ASSERT(open_or_created);
   BOOST_ASSERT(open_or_created && winapi::get_last_error() != winapi::error_already_exists);
   (void)open_or_created;
}

inline winapi_semaphore::~winapi_semaphore()
{
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   handles.destroy_handle(this);
}

inline boost::uint64_t winapi_semaphore::read_state()
{
   //Every caller checks the value with a compare and swap, so the read needs
   //no ordering: it only must not see a half-written value. An aligned 64 bit
   //read is atomic in 64 bit platforms, but not in 32 bit platforms.
   #if defined(_WIN64)
   return static_cast<boost::uint64_t>(m_state);
   #else
   return static_cast<boost::uint64_t>(winapi::interlocked_compare_exchange64(&m_state, 0, 0));
   #endif
}

//If it fails, "expected" is updated with the current state
inline bool winapi_semaphore::cas_state(boost::uint64_t &expected, boost::uint64_t desired)
{
   const boost::uint64_t prev = static_cast<boost::uint64_t>
      (winapi::interlocked_compare_exchange64
         (&m_state, static_cast<__int64>(desired), static_cast<__int64>(expected)));
   const bool swapped = prev == expected;
   expected = prev;
   return swapped;
}

//Takes one count and returns true or, if there is none, registers this thread
//as a waiter and returns false
inline bool winapi_semaphore::take_or_register()
{
   boost::uint64_t state = this->read_state();
   for(;;){
      const bool take = count(state) != 0u;
      const boost::uint64_t desired = take
         ? make_state(waiters(state), count(state) - 1u)
         : make_state(waiters(state) + 1u, 0u);
      if(this->cas_state(state, desired)){
         return take;
      }
   }
}

//Returns false if there are no registered waiters: then a post has already
//selected this thread
inline bool winapi_semaphore::unregister()
{
   boost::uint64_t state = this->read_state();
   while(waiters(state) != 0u){
      if(this->cas_state(state, make_state(waiters(state) - 1u, count(state)))){
         return true;
      }
   }
   return false;
}

inline bool winapi_semaphore::after_timeout(winapi_semaphore_functions &sem)
{
   if(!this->unregister()){
      //Consume the wake-up of this thread, if it was released. After that, the
      //count must be checked (try_wait below): the count that the wake-up is
      //for can't be left in the semaphore with no wake-up for other threads.
      (void)sem.try_wait();   //This can throw
   }
   return this->try_wait();
}

inline bool winapi_semaphore::try_wait()
{
   boost::uint64_t state = this->read_state();
   while(count(state) != 0u){
      if(this->cas_state(state, make_state(waiters(state), count(state) - 1u))){
         return true;
      }
   }
   return false;
}

template<class Blocker>
inline bool winapi_semaphore::priv_wait(const Blocker &blocker)
{
   if(this->try_wait()){
      return true;
   }

   //Open the handle before registering: the kernel semaphore must exist when a
   //post releases it. This can throw
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   winapi_semaphore_functions sem(handles.obtain_semaphore(this->id_, this));

   while(!this->take_or_register()){
      registration reg(*this);
      const bool woken = blocker(sem);   //This can throw
      reg.release();
      if(!woken){
         return this->after_timeout(sem);
      }
   }
   return true;
}

inline void winapi_semaphore::wait()
{  (void)this->priv_wait(infinite_blocker());  }

template<class TimePoint>
inline bool winapi_semaphore::timed_wait(const TimePoint &abs_time)
{  return this->priv_wait(timed_blocker<TimePoint>(abs_time));  }

inline void winapi_semaphore::post(unsigned release_count)
{
   //If there are no waiters the kernel semaphore is not needed
   boost::uint64_t state = this->read_state();
   while(waiters(state) == 0u){
      if(this->cas_state(state, make_state(0u, count(state) + release_count))){
         return;
      }
   }

   //A thread that takes the count can destroy the semaphore or unmap it before
   //the kernel semaphore is released, so prevent that this process closes the
   //handle until the release. This can throw.
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   volatile boost::uint32_t *uses;
   winapi_semaphore_functions sem(handles.use_semaphore(this->id_, this, uses));
   const semaphore_use use(uses);

   boost::uint32_t to_wake;
   do{
      const boost::uint32_t w = waiters(state);
      to_wake = w < release_count ? w : release_count;
   } while(!this->cas_state(state, make_state(waiters(state) - to_wake, count(state) + release_count)));

   //The semaphore must not be accessed from here
   if(to_wake){
      sem.post(static_cast<long>(to_wake));
   }
}


}  //namespace ipcdetail {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_WINDOWS_SEMAPHORE_HPP
