//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2006-2026
// (C) Copyright Markus Schoepflin 2007
// (C) Copyright Bryce Lelbach 2010
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_ATOMIC_HPP
#define BOOST_INTERPROCESS_DETAIL_ATOMIC_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <boost/container/detail/atomic.hpp>
#include <boost/cstdint.hpp>

//The atomic operations come from Boost.Container (see
//boost/container/detail/atomic.hpp): one implementation for 32-bit, 64-bit
//and pointer objects, with all the memory orders of C++11. The names are
//declared in ipcdetail, so Interprocess uses them without qualification.
//
//A load never writes to memory, so atomic_load can read a region that is
//mapped read-only.

namespace boost{
namespace interprocess{
namespace ipcdetail{

using boost::container::dtl::atomic_load;
using boost::container::dtl::atomic_store;
using boost::container::dtl::atomic_exchange;
using boost::container::dtl::atomic_cas;
using boost::container::dtl::atomic_cas_weak;
using boost::container::dtl::atomic_fetch_add;
using boost::container::dtl::atomic_fetch_sub;
using boost::container::dtl::atomic_thread_fence;
using boost::container::dtl::atomic_signal_fence;

using boost::container::dtl::mo_relaxed;
using boost::container::dtl::mo_consume;
using boost::container::dtl::mo_acquire;
using boost::container::dtl::mo_release;
using boost::container::dtl::mo_acq_rel;
using boost::container::dtl::mo_seq_cst;

}  //namespace ipcdetail{
}  //namespace interprocess{
}  //namespace boost{

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_ATOMIC_HPP
