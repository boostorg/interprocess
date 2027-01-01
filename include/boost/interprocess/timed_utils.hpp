////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2023-2024. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_TIMED_UTILS_HPP
#define BOOST_INTERPROCESS_TIMED_UTILS_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/interprocess/detail/timed_utils.hpp>


//!\file
//!Describes some simple time-related utilities that can be used to call synchronization primitive and ipc methods that required
//!waiting until the resource is signalled or a timeout expires.
//!
//! These utilities are provided for those users that want to avoid dependence on std::chrono or boost::chrono or boost::date_time
//! and just want to implement simple portable waits.

namespace boost {
namespace interprocess {

//!Describes a simple duration type with microsecond resolution that can be used with the ustime and ustime_steady time-point utilities to call timed functions
//! of Boost.Interprocess' synchronization classes that expect a duration type (wait_for, lock_for...)
class usduration
{
   public:

   //!Constructs a duration type that stores microseconds from
   //!the passed count
   explicit usduration(boost::uint64_t microsecs = 0u)
      : m_microsecs(microsecs)
   {}

   //!Returns the stored microsecond
   //!count
   boost::uint64_t get_microsecs() const
   {  return m_microsecs;  }

   bool operator < (const usduration &other) const
   {  return m_microsecs < other.m_microsecs; }

   bool operator > (const usduration &other) const
   {  return m_microsecs > other.m_microsecs; }

   bool operator <= (const usduration &other) const
   {  return m_microsecs <= other.m_microsecs; }

   bool operator >= (const usduration &other) const
   {  return m_microsecs >= other.m_microsecs; }

   private:
   boost::uint64_t m_microsecs;
};

#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace dtl {

//Common implementation of the time points with microsecond resolution. TimePoint is the derived
//class, so time points of different clocks can not be mixed.
template<class TimePoint>
class us_time_point
{
   public:
   explicit us_time_point(boost::uint64_t microsecs)
      : m_microsecs(microsecs)
   {}

   //The result is the maximum time point if the addition overflows
   TimePoint &operator += (const usduration &other)
   {
      const boost::uint64_t max_us = ~boost::uint64_t(0u);
      const boost::uint64_t dur = other.get_microsecs();
      m_microsecs = dur > max_us - m_microsecs ? max_us : m_microsecs + dur;
      return static_cast<TimePoint &>(*this);
   }

   TimePoint operator + (const usduration &other) const
   {  TimePoint r(m_microsecs); r += other; return r; }

   TimePoint &operator -= (const usduration &other)
   {  m_microsecs -= other.get_microsecs(); return static_cast<TimePoint &>(*this); }

   TimePoint operator - (const usduration &other) const
   {  TimePoint r(m_microsecs); r -= other; return r; }

   friend usduration operator - (const TimePoint &l, const TimePoint &r)
   {  return usduration(l.get_microsecs() - r.get_microsecs()); }

   bool operator < (const TimePoint &other) const
   {  return m_microsecs < other.get_microsecs(); }

   bool operator > (const TimePoint &other) const
   {  return m_microsecs > other.get_microsecs(); }

   bool operator <= (const TimePoint &other) const
   {  return m_microsecs <= other.get_microsecs(); }

   bool operator >= (const TimePoint &other) const
   {  return m_microsecs >= other.get_microsecs(); }

   //!Returns the stored count
   //!that represents microseconds from epoch
   boost::uint64_t get_microsecs() const
   {  return m_microsecs;  }

   private:
   boost::uint64_t m_microsecs;
};

}  //namespace dtl {

#endif   //#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

//!Describes a simple time-point type with microsecond resolution that can be used to call timed functions
//!of Boost.Interprocess' synchronization classes that expect a time-point (timed_wait, wait_until, timed_lock, try_lock_until...)
//!
//!It is a time of the system clock: changes of the system time affect the waits. Use it to wait until a calendar
//!time, and ustime_steady to implement timeouts.
class ustime
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   : public dtl::us_time_point<ustime>
   #endif
{
   public:
   //!Constructs a time point that is "microsecs" duration away
   //!from the epoch of the system
   explicit ustime(boost::uint64_t microsecs = 0u)
      : dtl::us_time_point<ustime>(microsecs)
   {}

   #if defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

   //!Adds a duration to *this. The result is the maximum time point if the addition overflows
   ustime &operator += (const usduration &other);

   //!Returns the time point that is "other" after *this. The result is the maximum time point if the addition overflows
   ustime operator + (const usduration &other) const;

   //!Subtracts a duration from *this
   ustime &operator -= (const usduration &other);

   //!Returns the time point that is "other" before *this
   ustime operator - (const usduration &other) const;

   //!Returns the duration between two time points
   friend usduration operator - (const ustime &l, const ustime &r);

   //!Returns true if *this is earlier than other
   bool operator < (const ustime &other) const;

   //!Returns true if *this is later than other
   bool operator > (const ustime &other) const;

   //!Returns true if *this is not later than other
   bool operator <= (const ustime &other) const;

   //!Returns true if *this is not earlier than other
   bool operator >= (const ustime &other) const;

   //!Returns the stored count
   //!that represents microseconds from epoch
   boost::uint64_t get_microsecs() const;

   #endif   //#if defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
};

//!Describes a simple time-point type with microsecond resolution that can be used to call timed functions
//!of Boost.Interprocess' synchronization classes that expect a time-point (timed_wait, wait_until, timed_lock, try_lock_until...)
//!
//!It is a time of a monotonic clock: changes of the system time do not affect the waits, if the operating system
//!supports it. The epoch is unspecified (usually the system start), so a value is not valid after a restart.
class ustime_steady
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   : public dtl::us_time_point<ustime_steady>
   #endif
{
   public:
   //!Constructs a time point that is "microsecs" duration away
   //!from the epoch of the monotonic clock
   explicit ustime_steady(boost::uint64_t microsecs = 0u)
      : dtl::us_time_point<ustime_steady>(microsecs)
   {}

   #if defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

   //!Adds a duration to *this. The result is the maximum time point if the addition overflows
   ustime_steady &operator += (const usduration &other);

   //!Returns the time point that is "other" after *this. The result is the maximum time point if the addition overflows
   ustime_steady operator + (const usduration &other) const;

   //!Subtracts a duration from *this
   ustime_steady &operator -= (const usduration &other);

   //!Returns the time point that is "other" before *this
   ustime_steady operator - (const usduration &other) const;

   //!Returns the duration between two time points
   friend usduration operator - (const ustime_steady &l, const ustime_steady &r);

   //!Returns true if *this is earlier than other
   bool operator < (const ustime_steady &other) const;

   //!Returns true if *this is later than other
   bool operator > (const ustime_steady &other) const;

   //!Returns true if *this is not later than other
   bool operator <= (const ustime_steady &other) const;

   //!Returns true if *this is not earlier than other
   bool operator >= (const ustime_steady &other) const;

   //!Returns the stored count
   //!that represents microseconds from epoch
   boost::uint64_t get_microsecs() const;

   #endif   //#if defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
};

//!Utility that returns a duration from
//!a seconds count
inline usduration usduration_from_seconds(boost::uint64_t sec)
{  return usduration(sec*uint64_t(1000000u));   }

//!Utility that returns a duration from
//!a milliseconds count
inline usduration usduration_from_milliseconds(boost::uint64_t millisec)
{  return usduration(millisec*1000u);   }

//!Utility that returns a time_point in the future that is "msecs"
//!milliseconds in the future from now.
inline ustime ustime_delay_milliseconds(unsigned msecs)
{
   return ustime(dtl::universal_time_u64_us()) + usduration_from_milliseconds(msecs);
}

//!Utility that returns a time_point of the monotonic clock that is "msecs"
//!milliseconds in the future from now.
inline ustime_steady ustime_steady_delay_milliseconds(unsigned msecs)
{
   return ustime_steady(dtl::monotonic_time_u64_us()) + usduration_from_milliseconds(msecs);
}

#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

namespace dtl {

template<>
class microsec_clock<ustime>
{
   public:
   typedef ustime time_point;

   static ustime universal_time()
   {  return ustime(universal_time_u64_us());   }
};

template<>
class microsec_clock<ustime_steady>
{
   public:
   typedef ustime_steady time_point;

   //The name is the same as in the other clocks, but this is not a universal time
   static ustime_steady universal_time()
   {  return ustime_steady(monotonic_time_u64_us());   }
};

//Converts to uint64_t: negative and NaN values are 0,
//values that do not fit are the maximum
inline boost::uint64_t double_to_uint64_saturated(double d)
{
   //2^64, the first value that does not fit. A power of two is exact in a double
   const double limit = 2.0*double(boost::uint64_t(1u) << 63);
   if(d >= limit)
      return ~boost::uint64_t(0u);
   return d > 0.0 ? static_cast<boost::uint64_t>(d) : boost::uint64_t(0u);
}

// duration_to_usduration

template<class Duration>
inline usduration duration_to_usduration(const Duration &d, typename enable_if_ptime_duration<Duration>::type* = 0)
{
   //Negative durations are converted to 0
   return d.is_negative() ? usduration(0u) : usduration(static_cast<boost::uint64_t>(d.total_microseconds()));
}

template<class Duration>
inline usduration duration_to_usduration(const Duration &d, typename enable_if_duration<Duration>::type* = 0)
{
   const double factor = double(Duration::period::num)*1000000.0/double(Duration::period::den);
   return usduration(double_to_uint64_saturated(double(d.count())*factor));
}

inline usduration duration_to_usduration(const usduration &d)
{
   return d;
}

// duration_to_ustime_steady

template<class Duration>
inline ustime_steady duration_to_ustime_steady(const Duration &d)
{
   return microsec_clock<ustime_steady>::universal_time() + (duration_to_usduration)(d);
}


}  //namespace dtl {

#endif   //#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)

}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_TIMED_UTILS_HPP
