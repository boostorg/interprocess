//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_TIMEPOINT_TO_TIMESPEC_HPP
#define BOOST_INTERPROCESS_DETAIL_TIMEPOINT_TO_TIMESPEC_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/detail/mpl.hpp>
#include <boost/interprocess/detail/type_traits.hpp>
#include <boost/interprocess/timed_utils.hpp>
#include <boost/interprocess/detail/timed_utils.hpp>
#include <boost/assert.hpp>
#include <boost/cstdint.hpp>
#include <limits>
#include <time.h>

namespace boost {

namespace interprocess {

namespace dtl {

//Builds a timespec from seconds and nanoseconds since the epoch. nsec can be
//bigger than one second. The seconds are saturated to the maximum time_t value.
inline timespec timespec_from_sec_nsec(boost::uint64_t sec, boost::uint64_t nsec)
{
   const boost::uint64_t ns_per_sec = 1000000000u;
   const boost::uint64_t max_sec = static_cast<boost::uint64_t>((std::numeric_limits<time_t>::max)());
   const boost::uint64_t extra_sec = nsec/ns_per_sec;
   nsec %= ns_per_sec;
   timespec ts;
   if(sec > max_sec || extra_sec > (max_sec - sec)){
      ts.tv_sec  = (std::numeric_limits<time_t>::max)();
      ts.tv_nsec = static_cast<long>(ns_per_sec - 1u);
   }
   else{
      ts.tv_sec  = static_cast<time_t>(sec + extra_sec);
      ts.tv_nsec = static_cast<long>(nsec);
   }
   return ts;
}

template<class TimePoint>
inline timespec timepoint_to_timespec ( const TimePoint &tm
                                      , typename enable_if_ptime<TimePoint>::type * = 0)
{
   typedef typename TimePoint::date_type            date_type;
   typedef typename TimePoint::time_duration_type   time_duration_type;

   const TimePoint epoch(date_type(1970,1,1));

   //Avoid negative absolute times
   const time_duration_type duration  = (tm <= epoch) ? time_duration_type(epoch - epoch)
                                                : time_duration_type(tm - epoch);
   timespec ts;
   ts.tv_sec  = static_cast<time_t>(duration.total_seconds());
   ts.tv_nsec = static_cast<long>(duration.total_nanoseconds() % 1000000000);
   return ts;
}

inline timespec timepoint_to_timespec (const ustime &tm)
{
   const boost::uint64_t micros = tm.get_microsecs();
   return timespec_from_sec_nsec(micros/1000000u, (micros%1000000u)*1000u);
}

//Returns the nanoseconds since the epoch of a chrono time point as a double
template<class TimePoint>
inline double chrono_timepoint_to_ns(const TimePoint &tm)
{
   typedef typename TimePoint::duration duration_t;
   const double factor = double(duration_t::period::num)*1000000000.0/double(duration_t::period::den);
   return double(tm.time_since_epoch().count())*factor;
}

//Returns the nanoseconds from now until tm, measured with the clock of tm.
//An expired time point returns 0. The computation uses doubles to avoid
//overflows with extreme time points.
template<class TimePoint>
inline boost::uint64_t timepoint_remaining_ns(const TimePoint &tm
                                             , typename enable_if_time_point<TimePoint>::type * = 0)
{
   typedef typename TimePoint::clock clock_t;
   return double_to_uint64_saturated(chrono_timepoint_to_ns(tm) - chrono_timepoint_to_ns(clock_t::now()));
}

inline boost::uint64_t timepoint_remaining_ns(const ustime_steady &tm)
{
   const ustime_steady now = microsec_clock<ustime_steady>::universal_time();
   return now < tm ? double_to_uint64_saturated(double((tm - now).get_microsecs())*1000.0) : boost::uint64_t(0u);
}

//Returns the CLOCK_REALTIME time that is rem_ns nanoseconds after the current one
inline timespec remaining_ns_to_timespec(const boost::uint64_t rem_ns)
{
   const boost::uint64_t now_us = universal_time_u64_us();
   const boost::uint64_t ns_per_sec = 1000000000u;
   const boost::uint64_t sec  = now_us/1000000u + rem_ns/ns_per_sec;
   const boost::uint64_t nsec = (now_us%1000000u)*1000u + rem_ns%ns_per_sec;
   return timespec_from_sec_nsec(sec, nsec);
}

//The time point can use any clock (e.g. steady_clock) but the result is a
//CLOCK_REALTIME time: add the remaining time to the current real time.
template<class TimePoint>
inline timespec timepoint_to_timespec ( const TimePoint &tm
                                      , typename enable_if_time_point<TimePoint>::type * = 0)
{  return remaining_ns_to_timespec(timepoint_remaining_ns(tm));  }

inline timespec timepoint_to_timespec(const ustime_steady &tm)
{  return remaining_ns_to_timespec(timepoint_remaining_ns(tm));  }

#if defined(BOOST_INTERPROCESS_POSIX_MONOTONIC_WAIT)

//The same as timepoint_to_timespec, but the result is a CLOCK_MONOTONIC time
template<class TimePoint>
inline timespec timepoint_to_monotonic_timespec(const TimePoint &tm)
{
   const boost::uint64_t rem_ns = timepoint_remaining_ns(tm);
   const boost::uint64_t ns_per_sec = 1000000000u;
   timespec now;
   const int res = clock_gettime(CLOCK_MONOTONIC, &now);
   BOOST_ASSERT(res == 0); (void)res;
   return timespec_from_sec_nsec
      ( static_cast<boost::uint64_t>(now.tv_sec) + rem_ns/ns_per_sec
      , static_cast<boost::uint64_t>(now.tv_nsec) + rem_ns%ns_per_sec);
}

//ustime_steady is already a CLOCK_MONOTONIC time
inline timespec timepoint_to_monotonic_timespec(const ustime_steady &tm)
{
   const boost::uint64_t micros = tm.get_microsecs();
   return timespec_from_sec_nsec(micros/1000000u, (micros%1000000u)*1000u);
}

#else

//Never used, no primitive can wait until a CLOCK_MONOTONIC time
template<class TimePoint>
inline timespec timepoint_to_monotonic_timespec(const TimePoint &tm)
{  return timepoint_to_timespec(tm);  }

#endif

//value is true if Clock::is_steady exists and is true
template<class Clock>
struct is_steady_clock
{
   private:
   template<class C>
   static yes_type test(typename enable_if_c<(C::is_steady), int>::type);

   template<class C>
   static no_type test(...);

   public:
   static const bool value = sizeof(test<Clock>(0)) == sizeof(yes_type);
};

//value is true if TimePoint is a chrono time point of a steady clock or ustime_steady
template<class TimePoint, class Enable = void>
struct is_steady_time_point
{
   static const bool value = false;
};

template<class TimePoint>
struct is_steady_time_point<TimePoint, typename enable_if_time_point<TimePoint>::type>
{
   static const bool value = is_steady_clock<typename TimePoint::clock>::value;
};

template<>
struct is_steady_time_point<ustime_steady, void>
{
   static const bool value = true;
};

//Deadline of a timed wait in a POSIX primitive. The wait uses a CLOCK_REALTIME time.
//SupportsMonotonic is true if the primitive can also wait until a CLOCK_MONOTONIC time.
template<class TimePoint, bool SupportsMonotonic, bool IsSteady = is_steady_time_point<TimePoint>::value>
class posix_deadline
{
   public:
   explicit posix_deadline(const TimePoint &tm)
      : m_ts(timepoint_to_timespec(tm))
   {}

   const timespec *get() const
   {  return &m_ts;  }

   bool is_monotonic() const
   {  return false;  }

   bool wait_again()
   {  return false;  }

   private:
   timespec m_ts;
};

//Time points of steady clocks. Changes of the real time must not affect them, so the wait uses
//a CLOCK_MONOTONIC time if the primitive supports it.
template<class TimePoint, bool SupportsMonotonic>
class posix_deadline<TimePoint, SupportsMonotonic, true>
{
   public:
   explicit posix_deadline(const TimePoint &tm)
      : m_tm(tm), m_ts(to_timespec(tm))
   {}

   const timespec *get() const
   {  return &m_ts;  }

   bool is_monotonic() const
   {  return SupportsMonotonic;  }

   //Must be called after a timeout. If the clock of the time point has not reached it
   //(for example, the real time was moved forward), updates the timespec and returns true.
   bool wait_again()
   {
      if(!(microsec_clock<TimePoint>::universal_time() < m_tm))
         return false;
      m_ts = to_timespec(m_tm);
      return true;
   }

   private:
   static timespec to_timespec(const TimePoint &tm)
   {
      return SupportsMonotonic ? timepoint_to_monotonic_timespec(tm) : timepoint_to_timespec(tm);
   }

   const TimePoint m_tm;
   timespec m_ts;
};

}  //namespace dtl {

}  //namespace interprocess {

}  //namespace boost {

#endif   //ifndef BOOST_INTERPROCESS_DETAIL_TIMEPOINT_TO_TIMESPEC_HPP
