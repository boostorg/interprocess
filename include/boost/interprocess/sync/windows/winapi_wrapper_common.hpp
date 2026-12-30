 //////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2011-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_WINAPI_WRAPPER_COMMON_HPP
#define BOOST_INTERPROCESS_DETAIL_WINAPI_WRAPPER_COMMON_HPP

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
#include <boost/interprocess/errors.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/interprocess/timed_utils.hpp>
#include <limits>

namespace boost {
namespace interprocess {
namespace dtl {

inline bool do_winapi_wait(void *handle, unsigned long dwMilliseconds)
{
   const unsigned long ret = winapi::wait_for_single_object(handle, dwMilliseconds);
   if(ret == winapi::wait_object_0){
      return true;
   }
   else if(ret == winapi::wait_timeout){
      return false;
   }
   else if(ret == winapi::wait_abandoned){ //Special case for orphaned mutexes
      winapi::release_mutex(handle);
      throw interprocess_exception(owner_dead_error);
   }
   else{
      const error_info err = system_error_code();
      throw interprocess_exception(err);
   }
}

template<class TimePoint>
inline bool winapi_wrapper_timed_wait_for_single_object(void *handle, const TimePoint &abs_time)
{
   if (dtl::is_pos_infinity(abs_time)){
      return do_winapi_wait(handle, winapi::infinite_time);
   }

   //Windows uses relative wait times so check for negative waits
   //and implement as 0 wait to allow try-semantics as POSIX mandates.
   //The remaining time is rounded up so that the wait does not end before
   //abs_time, and long waits are done in chunks of the maximum finite wait.
   typedef typename microsec_clock<TimePoint>::time_point time_point;
   const unsigned long max_wait_ms = winapi::infinite_time - 1u;
   for(;;){
      unsigned long time_ms = 0u;
      const time_point cur_time = microsec_clock<TimePoint>::universal_time();
      if(abs_time > cur_time){
         const boost::uint64_t us = duration_to_usduration(abs_time - cur_time).get_microsecs();
         const boost::uint64_t ms = us/1000u + boost::uint64_t(us%1000u != 0u);
         time_ms = ms > max_wait_ms ? max_wait_ms : static_cast<unsigned long>(ms);
      }
      if(do_winapi_wait(handle, time_ms)){
         return true;
      }
      else if(time_ms != max_wait_ms){
         return false;
      }
   }
}

inline void winapi_wrapper_wait_for_single_object(void *handle)
{
   (void)do_winapi_wait(handle, winapi::infinite_time);
}

inline bool winapi_wrapper_try_wait_for_single_object(void *handle)
{
   return do_winapi_wait(handle, 0u);
}

}  //namespace dtl {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_WINAPI_WRAPPER_COMMON_HPP
