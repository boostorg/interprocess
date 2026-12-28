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

#include <boost/interprocess/detail/mpl.hpp>
#include <boost/interprocess/detail/type_traits.hpp>
#include <boost/interprocess/timed_utils.hpp>
#include <boost/interprocess/detail/timed_utils.hpp>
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

template<class TimePoint>
inline timespec timepoint_to_timespec ( const TimePoint &tm
                                      , typename enable_if_time_point<TimePoint>::type * = 0)
{
   //The time point can use any clock (e.g. steady_clock) but POSIX functions
   //use CLOCK_REALTIME: compute the remaining time with the clock of the
   //time point and add it to the current real time. The computation uses
   //doubles to avoid overflows with extreme time points.
   typedef typename TimePoint::clock clock_t;
   const double rem_ns = chrono_timepoint_to_ns(tm) - chrono_timepoint_to_ns(clock_t::now());

   //Negative values mean an expired time point and are converted to 0
   const boost::uint64_t rem_ns_u64 = double_to_uint64_saturated(rem_ns);

   const boost::uint64_t now_us = universal_time_u64_us();
   const boost::uint64_t ns_per_sec = 1000000000u;
   const boost::uint64_t sec  = now_us/1000000u + rem_ns_u64/ns_per_sec;
   const boost::uint64_t nsec = (now_us%1000000u)*1000u + rem_ns_u64%ns_per_sec;
   return timespec_from_sec_nsec(sec, nsec);
}

}  //namespace dtl {

}  //namespace interprocess {

}  //namespace boost {

#endif   //ifndef BOOST_INTERPROCESS_DETAIL_TIMEPOINT_TO_TIMESPEC_HPP
