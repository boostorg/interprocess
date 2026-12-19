//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_WINDOWS_RECURSIVE_MUTEX_HPP
#define BOOST_INTERPROCESS_DETAIL_WINDOWS_RECURSIVE_MUTEX_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/sync/windows/mutex.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/interprocess/timed_utils.hpp>
#include <boost/assert.hpp>

namespace boost {
namespace interprocess {
namespace ipcdetail {

//!Recursive mutex that can be placed in shared memory: a winapi_mutex, the
//!owner thread and the number of times that the owner locked it.
//!
//!Only the owner writes the owner field while it locks the mutex, so a thread
//!that reads its own id there is the owner, and a thread that reads another
//!value is not the owner, whatever value it reads.
class winapi_recursive_mutex
{
   winapi_recursive_mutex(const winapi_recursive_mutex &);
   winapi_recursive_mutex &operator=(const winapi_recursive_mutex &);
   public:

   winapi_recursive_mutex()
      : m_mutex(), m_count(0u), m_owner(get_invalid_systemwide_thread_id())
   {}

   void lock()
   {
      if(!this->lock_again()){
         m_mutex.lock();
         this->set_owner();
      }
   }

   bool try_lock()
   {
      if(this->lock_again()){
         return true;
      }
      if(m_mutex.try_lock()){
         this->set_owner();
         return true;
      }
      return false;
   }

   template<class TimePoint>
   bool timed_lock(const TimePoint &abs_time)
   {
      if(this->lock_again()){
         return true;
      }
      if(m_mutex.timed_lock(abs_time)){
         this->set_owner();
         return true;
      }
      return false;
   }

   template<class TimePoint> bool try_lock_until(const TimePoint &abs_time)
   {  return this->timed_lock(abs_time);  }

   template<class Duration>  bool try_lock_for(const Duration &dur)
   {  return this->timed_lock(duration_to_ustime(dur)); }

   void unlock()
   {
      BOOST_ASSERT(this->owned());
      if(!--m_count){
         const OS_systemwide_thread_id_t invalid(get_invalid_systemwide_thread_id());
         const_cast<OS_systemwide_thread_id_t &>(m_owner) = invalid;
         m_mutex.unlock();
      }
   }

   void take_ownership(){};

   private:
   bool owned() const
   {
      const OS_systemwide_thread_id_t owner(const_cast<const OS_systemwide_thread_id_t &>(m_owner));
      return owner == get_current_systemwide_thread_id();
   }

   //If this thread is the owner, increments the count and returns true
   bool lock_again()
   {
      if(!this->owned()){
         return false;
      }
      if(m_count + 1u == 0u){
         throw interprocess_exception("boost::interprocess::winapi_recursive_mutex recursive lock overflow");
      }
      ++m_count;
      return true;
   }

   void set_owner()
   {
      const OS_systemwide_thread_id_t id(get_current_systemwide_thread_id());
      const_cast<OS_systemwide_thread_id_t &>(m_owner) = id;
      m_count = 1u;
   }

   winapi_mutex m_mutex;
   unsigned int m_count;
   volatile OS_systemwide_thread_id_t m_owner;
};

}  //namespace ipcdetail {
}  //namespace interprocess {
}  //namespace boost {


#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_WINDOWS_RECURSIVE_MUTEX_HPP
