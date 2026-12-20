//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_WINDOWS_MUTEX_HPP
#define BOOST_INTERPROCESS_DETAIL_WINDOWS_MUTEX_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/detail/atomic.hpp>
#include <boost/interprocess/detail/win32_api.hpp>
#include <boost/interprocess/detail/windows_intermodule_singleton.hpp>
#include <boost/interprocess/sync/windows/sync_utils.hpp>
#include <boost/interprocess/sync/windows/winapi_semaphore_wrapper.hpp>
#include <boost/interprocess/sync/spin/wait.hpp>
#include <boost/interprocess/timed_utils.hpp>
#include <boost/assert.hpp>
#include <boost/cstdint.hpp>

#if !defined(BOOST_INTERPROCESS_WINAPI_MUTEX_SPIN_COUNT)
#  define BOOST_INTERPROCESS_WINAPI_MUTEX_SPIN_COUNT boost::interprocess::spin_wait::nop_pause_limit
#endif

namespace boost {
namespace interprocess {
namespace dtl {

//!Mutex that can be placed in shared memory.
//!
//!State:
//!
//!m_state is a 32 bit value. Every change to m_state is one compare and swap,
//!so both parts always change together:
//!
//! - Bit 0, the lock bit.
//! - Bits 1 to 31, the registered waiters: the threads that found the mutex
//!   locked and that no unlock has selected yet.
//!
//!A kernel semaphore (see sync_handles) blocks and wakes the threads. It starts
//!at zero and its count is the number of wake-ups that unlocks released and
//!that no thread has consumed yet.
//!
//!Operations:
//!
//! - try_lock: if the lock bit is clear, sets it. It never blocks and never
//!   uses the kernel semaphore.
//!
//! - lock and timed_lock: first call try_lock. If it fails, spin for the busy
//!   steps of a spin_wait (none in a system with one core) and take the lock
//!   if the lock bit is clear. Then open the handle of the kernel semaphore
//!   and, in one step, set the lock bit or, if it is set, register (increment
//!   the waiters). A registered thread blocks on the kernel semaphore. When it wakes up, it is not registered, so it
//!   does the same step again: take the lock or register again.
//!
//! - unlock: in one step, clear the lock bit and, if there are registered
//!   waiters, select one (decrement the waiters). Then release the kernel
//!   semaphore once. If there are no waiters, unlock doesn't use the kernel
//!   semaphore.
//!
//! - Timeout: the thread unregisters (decrements the waiters). If the waiters
//!   are zero, an unlock has already selected the thread, and the wake-up is
//!   in the kernel semaphore or will be there soon. The thread consumes it
//!   without blocking if it is there. Then it calls try_lock, so it returns
//!   true if the mutex is unlocked.
//!
//!The woken thread does not own the mutex: it competes with the other threads.
//!A running thread can take the mutex before it, which avoids lock convoys.
//!
//!Why no wake-up is lost:
//!
//!A thread registers only if the lock bit is set in the same step. An unlock
//!that comes after that step sees the registration and selects a waiter. A
//!thread opens its handle before it registers, so the kernel semaphore exists
//!when an unlock releases it.
//!
//!An unlock can select a waiter and a different blocked thread can consume the
//!wake-up. That is correct: the threads are not distinguishable. The total of
//!registered waiters plus wake-ups that are not consumed is never less than
//!the number of blocked threads.
//!
//!Additional wake-ups:
//!
//!A thread that times out after an unlock selected it, but before the wake-up
//!is in the kernel semaphore, leaves a wake-up that is not consumed. Then a
//!thread can wake up and find the mutex locked. That is not an error: the
//!thread registers and blocks again.
//!
//!Destruction:
//!
//!A thread that takes the mutex can unlock it and destroy it at once, or
//!another process can reuse its memory. So unlock doesn't touch the shared
//!memory after the step that clears the lock bit. If there are waiters, before
//!that step unlock marks the handle of this process as used, so no thread of
//!this process can close it before the release.
//!
//!The mutex is not recursive and doesn't detect a dead owner: if the owner
//!thread or its process ends while it locks the mutex, the mutex stays locked.
class winapi_mutex
{
   winapi_mutex(const winapi_mutex &);
   winapi_mutex &operator=(const winapi_mutex &);
   public:

   winapi_mutex();
   ~winapi_mutex();

   void lock();
   bool try_lock();
   template<class TimePoint> bool timed_lock(const TimePoint &abs_time);

   template<class TimePoint> bool try_lock_until(const TimePoint &abs_time)
   {  return this->timed_lock(abs_time);  }

   template<class Duration>  bool try_lock_for(const Duration &dur)
   {  return this->timed_lock(duration_to_ustime(dur)); }

   void unlock();

   void take_ownership(){}

   private:
   //Enumerators, not static constants: they need no definition in C++03
   enum { lock_bit = 1u, one_waiter = 2u };

   static boost::uint32_t waiters(boost::uint32_t state)
   {  return state >> 1u;  }

   //If it fails, "expected" is updated with the current state
   bool cas_state(boost::uint32_t &expected, boost::uint32_t desired)
   {  return dtl::atomic_cas(&m_state, expected, desired, dtl::mo_seq_cst);  }

   bool spin_try_lock();
   bool take_or_register();
   bool unregister();
   bool after_timeout(winapi_semaphore_functions &sem);
   template<class Blocker> bool priv_lock(const Blocker &blocker);
   void priv_unlock(boost::uint32_t state);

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

   //Unregisters the waiter if the wait throws
   struct registration
   {
      explicit registration(winapi_mutex &mtx)
         : m_pmtx(&mtx)
      {}

      ~registration()
      {  if(m_pmtx) (void)m_pmtx->unregister();  }

      void release()
      {  m_pmtx = 0;  }

      private:
      registration(const registration &);
      registration &operator=(const registration &);
      winapi_mutex *m_pmtx;
   };

   const sync_id id_;
   volatile boost::uint32_t m_state;
};

inline winapi_mutex::winapi_mutex()
   : id_(), m_state(0u)
{
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   //Create the kernel semaphore now to report errors in the constructor
   bool open_or_created;
   handles.obtain_semaphore(this->id_, this, &open_or_created);
   //The semaphore must be created, never opened
   BOOST_ASSERT(open_or_created && winapi::get_last_error() != winapi::error_already_exists);
   (void)open_or_created;
}

inline winapi_mutex::~winapi_mutex()
{
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   handles.destroy_handle(this);
}

inline bool winapi_mutex::try_lock()
{
   //Try first the usual case: unlocked and no waiters
   boost::uint32_t state = 0u;
   while(!(state & lock_bit)){
      if(this->cas_state(state, state | boost::uint32_t(lock_bit))){
         return true;
      }
   }
   return false;
}

//Spins while the mutex is locked, without read-modify-writes. spin_wait
//doesn't spin in a system with one core
inline bool winapi_mutex::spin_try_lock()
{
   spin_wait swait(BOOST_INTERPROCESS_WINAPI_MUTEX_SPIN_COUNT);
   while(swait.busy_yield()){
      boost::uint32_t state = dtl::atomic_load(&m_state, dtl::mo_relaxed);
      if(!(state & lock_bit) && this->cas_state(state, state | boost::uint32_t(lock_bit))){
         return true;
      }
   }
   return false;
}

//Takes the mutex and returns true or, if it is locked, registers this thread
//as a waiter and returns false
inline bool winapi_mutex::take_or_register()
{
   boost::uint32_t state = dtl::atomic_load(&m_state, dtl::mo_seq_cst);
   for(;;){
      const bool take = !(state & lock_bit);
      if(this->cas_state(state, take ? (state | boost::uint32_t(lock_bit)) : (state + one_waiter))){
         return take;
      }
   }
}

//Returns false if there are no registered waiters: then an unlock has already
//selected this thread
inline bool winapi_mutex::unregister()
{
   boost::uint32_t state = dtl::atomic_load(&m_state, dtl::mo_seq_cst);
   while(waiters(state) != 0u){
      if(this->cas_state(state, state - one_waiter)){
         return true;
      }
   }
   return false;
}

inline bool winapi_mutex::after_timeout(winapi_semaphore_functions &sem)
{
   if(!this->unregister()){
      //Consume the wake-up of this thread, if it was released. After that, the
      //lock bit must be checked (try_lock below): the unlock that the wake-up
      //is for can't leave the mutex unlocked with no wake-up for other threads.
      (void)sem.try_wait();   //This can throw
   }
   return this->try_lock();
}

template<class Blocker>
inline bool winapi_mutex::priv_lock(const Blocker &blocker)
{
   if(this->spin_try_lock()){
      return true;
   }

   //Open the handle before registering: the kernel semaphore must exist when
   //an unlock releases it. This can throw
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

inline void winapi_mutex::lock()
{
   if(!this->try_lock()){
      (void)this->priv_lock(infinite_blocker());
   }
}

template<class TimePoint>
inline bool winapi_mutex::timed_lock(const TimePoint &abs_time)
{
   return this->try_lock() || this->priv_lock(timed_blocker<TimePoint>(abs_time));
}

inline void winapi_mutex::unlock()
{
   //Try first the usual case: locked and no waiters
   boost::uint32_t state = lock_bit;
   if(!this->cas_state(state, 0u)){
      this->priv_unlock(state);
   }
}

inline void winapi_mutex::priv_unlock(boost::uint32_t state)
{
   BOOST_ASSERT(state & lock_bit);
   while(waiters(state) == 0u){
      if(this->cas_state(state, state & ~boost::uint32_t(lock_bit))){
         return;
      }
   }

   //A thread that takes the mutex can destroy it or unmap it before the kernel
   //semaphore is released, so prevent that this process closes the handle
   //until the release. This can throw.
   sync_handles &handles =
      windows_intermodule_singleton<sync_handles>::get();
   volatile boost::uint32_t *uses;
   winapi_semaphore_functions sem(handles.use_semaphore(this->id_, this, uses));
   const semaphore_use use(uses);

   bool wake;
   boost::uint32_t desired;
   const boost::uint32_t not_lock = ~boost::uint32_t(lock_bit);
   do{
      wake = waiters(state) != 0u;
      desired = (state & not_lock) - (wake ? boost::uint32_t(one_waiter) : 0u);
   } while(!this->cas_state(state, desired));

   //The mutex must not be accessed from here
   if(wake){
      sem.post(1);
   }
}

}  //namespace dtl {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_WINDOWS_MUTEX_HPP
