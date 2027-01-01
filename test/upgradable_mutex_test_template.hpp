//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_TEST_UPGRADABLE_MUTEX_TEST_TEMPLATE_HEADER
#define BOOST_INTERPROCESS_TEST_UPGRADABLE_MUTEX_TEST_TEMPLATE_HEADER

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>

#include <boost/interprocess/detail/os_thread_functions.hpp>
#include "boost_interprocess_check.hpp"
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/sync/sharable_lock.hpp>
#include <boost/interprocess/sync/upgradable_lock.hpp>
#include <boost/move/utility_core.hpp>
#include <iostream>
#include "util.hpp"
#include "sharable_mutex_test_template.hpp"
#include <typeinfo>

namespace boost { namespace interprocess { namespace test {

//The ownership of an upgradable mutex does not depend on the calling thread, so
//a single thread can own it several times and try the operations that another
//thread would do. Only the operations that block need a second thread.

//!Checks which locks another thread could obtain now, and leaves the mutex as it
//!was. No other thread can be operating on the mutex, as try functions
//!can also fail when the internal mutex is busy.
template<typename SM>
bool can_lock(SM &mtx, bool exclusive, bool upgradable, bool sharable)
{
   const bool e = mtx.try_lock();
   if(e) mtx.unlock();
   const bool u = mtx.try_lock_upgradable();
   if(u) mtx.unlock_upgradable();
   const bool s = mtx.try_lock_sharable();
   if(s) mtx.unlock_sharable();
   return e == exclusive && u == upgradable && s == sharable;
}

template<typename SM>
bool is_unlocked(SM &mtx)
{  return can_lock(mtx, true, true, true);  }

template<typename SM>
bool is_exclusive(SM &mtx)
{  return can_lock(mtx, false, false, false);  }

template<typename SM>
bool is_upgradable(SM &mtx)
{  return can_lock(mtx, false, false, true);  }

template<typename SM>
bool is_sharable(SM &mtx)
{  return can_lock(mtx, false, true, true);  }

enum OwnerType
{
   ExclusiveOwner,
   UpgradableOwner,
   SharableOwner
};

enum UpgradeFlags
{
   PlainUpgrade = 0,
   TimedUpgrade = 1,
   UpgradeFlagsMax = 2
};

//!Locks the mutex with the lock type stored in m_flags
template<typename SM>
void lock_and_hold(void *arg, SM &sm)
{
   data<SM> *pdata = static_cast<data<SM>*>(arg);
   pdata->m_locking.signal();
   switch(pdata->m_flags){
      case ExclusiveOwner:
         sm.lock();
         hold_lock(pdata, 0u);
         sm.unlock();
      break;
      case UpgradableOwner:
         sm.lock_upgradable();
         hold_lock(pdata, 0u);
         sm.unlock_upgradable();
      break;
      default:
         sm.lock_sharable();
         hold_lock(pdata, 0u);
         sm.unlock_sharable();
      break;
   }
}

template<typename SM>
struct upgrader_data
   : data<SM>
{
   upgrader_data(int msecs, int flags)
      : data<SM>(1, msecs, flags, true)
   {}

   //!Signaled if the upgrade failed. The thread keeps the
   //!upgradable lock until m_release is signaled.
   test_event  m_failed;
};

//!Obtains upgradable ownership, signals m_locking and
//!upgrades it to exclusive ownership
template<typename SM>
void upgrade_and_hold(void *arg, SM &sm)
{
   upgrader_data<SM> *pdata = static_cast<upgrader_data<SM>*>(arg);
   sm.lock_upgradable();
   pdata->m_locking.signal();

   bool r = true;
   const boost::uint64_t start_us = elapsed_now_us();
   if(pdata->m_flags == (int)TimedUpgrade){
      r = sm.timed_unlock_upgradable_and_lock(ptime_delay_ms(unsigned(pdata->m_msecs)));
   }
   else{
      sm.unlock_upgradable_and_lock();
   }
   pdata->m_elapsed_us = elapsed_now_us() - start_us;

   if(r){
      pdata->m_value = shared_val;
      hold_lock<SM>(pdata, 0u);
      sm.unlock();
   }
   else{
      pdata->m_failed.signal();
      BOOST_INTERPROCESS_CHECK(pdata->m_release.wait());
      sm.unlock_upgradable();
   }
}

//!Waits until the upgrader, which already has upgradable ownership, blocks new
//!sharable locks or until its upgrade fails
template<typename SM>
bool wait_until_upgrading(SM &mtx, upgrader_data<SM> &upgrader)
{
   const ustime_steady deadline = ustime_steady_delay_milliseconds(WatchdogMs);
   spin_wait swait;
   while(!upgrader.m_failed.signaled() && mtx.try_lock_sharable()){
      mtx.unlock_sharable();
      if(ustime_steady_delay_milliseconds(0) > deadline){
         return false;
      }
      swait.yield();
   }
   return true;
}

//!Checks the compatibility of an upgradable lock with the other locks
template<typename SM>
void test_upgradable_mutex_lock()
{
   SM mtx;
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //Upgradable ownership only permits sharable locks
   mtx.lock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   BOOST_INTERPROCESS_CHECK(mtx.try_lock_upgradable());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   BOOST_INTERPROCESS_CHECK(mtx.timed_lock_upgradable(ptime_delay_ms(SuccessTimeoutMs)));
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

   //A second upgradable lock must wait for the timeout and fail
   {
      const boost::uint64_t start_us = elapsed_now_us();
      BOOST_INTERPROCESS_CHECK(!mtx.timed_lock_upgradable(ptime_delay_ms(FailTimeoutMs)));
      BOOST_INTERPROCESS_CHECK(waited_at_least(elapsed_now_us() - start_us, FailTimeoutMs));
      BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   }
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //An upgradable lock can be obtained when there are sharable locks
   mtx.lock_sharable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.lock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!Conversions to a stronger lock when no other thread has the mutex
template<typename SM>
void test_upgrade()
{
   SM mtx;

   //upgradable -> exclusive
   mtx.lock_upgradable();
   mtx.unlock_upgradable_and_lock();
   BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   mtx.unlock();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   mtx.lock_upgradable();
   BOOST_INTERPROCESS_CHECK(mtx.try_unlock_upgradable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   mtx.unlock();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   mtx.lock_upgradable();
   BOOST_INTERPROCESS_CHECK(mtx.timed_unlock_upgradable_and_lock(ptime_delay_ms(SuccessTimeoutMs)));
   BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   mtx.unlock();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //sharable -> exclusive
   mtx.lock_sharable();
   BOOST_INTERPROCESS_CHECK(mtx.try_unlock_sharable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   mtx.unlock();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //sharable -> upgradable
   mtx.lock_sharable();
   BOOST_INTERPROCESS_CHECK(mtx.try_unlock_sharable_and_lock_upgradable());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //sharable -> upgradable, with another sharable lock
   mtx.lock_sharable();
   mtx.lock_sharable();
   BOOST_INTERPROCESS_CHECK(mtx.try_unlock_sharable_and_lock_upgradable());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!A conversion that fails must keep the original ownership
template<typename SM>
void test_failed_upgrade()
{
   SM mtx;

   //upgradable -> exclusive, with a sharable lock
   mtx.lock_sharable();
   mtx.lock_upgradable();
   BOOST_INTERPROCESS_CHECK(!mtx.try_unlock_upgradable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   {
      const boost::uint64_t start_us = elapsed_now_us();
      BOOST_INTERPROCESS_CHECK(!mtx.timed_unlock_upgradable_and_lock(ptime_delay_ms(FailTimeoutMs)));
      BOOST_INTERPROCESS_CHECK(waited_at_least(elapsed_now_us() - start_us, FailTimeoutMs));
      BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   }

   //sharable -> upgradable and sharable -> exclusive, with an upgradable lock
   BOOST_INTERPROCESS_CHECK(!mtx.try_unlock_sharable_and_lock_upgradable());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));
   BOOST_INTERPROCESS_CHECK(!mtx.try_unlock_sharable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

   //Both locks are still there: they can be released one by one
   mtx.unlock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));

   //sharable -> exclusive, with another sharable lock
   mtx.lock_sharable();
   BOOST_INTERPROCESS_CHECK(!mtx.try_unlock_sharable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));

   //When the other sharable lock is released, the conversion is possible
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   BOOST_INTERPROCESS_CHECK(mtx.try_unlock_sharable_and_lock());
   BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   mtx.unlock();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!Conversions to a weaker lock
template<typename SM>
void test_downgrade()
{
   SM mtx;

   //exclusive -> upgradable
   mtx.lock();
   mtx.unlock_and_lock_upgradable();
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

   //upgradable -> sharable
   mtx.unlock_upgradable_and_lock_sharable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   //exclusive -> sharable
   mtx.lock();
   mtx.unlock_and_lock_sharable();
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!A conversion between lock objects must transfer the ownership
//!only if the conversion of the mutex succeeds
template<typename SM>
void test_upgrade_lock_objects()
{
   SM mtx;
   {
      sharable_lock<SM> reader(mtx);

      //sharable -> upgradable
      sharable_lock<SM> s_lock(mtx);
      upgradable_lock<SM> u_lock(boost::move(s_lock), try_to_lock);
      BOOST_INTERPROCESS_CHECK(u_lock.owns() && !s_lock.owns());

      //sharable -> upgradable, with an upgradable lock
      {
         upgradable_lock<SM> u_lock2(boost::move(reader), try_to_lock);
         BOOST_INTERPROCESS_CHECK(!u_lock2.owns() && reader.owns());
      }
      //sharable -> exclusive, with an upgradable lock
      {
         scoped_lock<SM> e_lock(boost::move(reader), try_to_lock);
         BOOST_INTERPROCESS_CHECK(!e_lock.owns() && reader.owns());
      }
      //upgradable -> exclusive, with a sharable lock
      {
         scoped_lock<SM> e_lock(boost::move(u_lock), try_to_lock);
         BOOST_INTERPROCESS_CHECK(!e_lock.owns() && u_lock.owns());
      }
      {
         scoped_lock<SM> e_lock(boost::move(u_lock), ptime_delay_ms(FailTimeoutMs));
         BOOST_INTERPROCESS_CHECK(!e_lock.owns() && u_lock.owns());
      }
      BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

      //upgradable -> exclusive -> upgradable -> exclusive -> sharable -> exclusive
      reader.unlock();
      scoped_lock<SM> e_lock(boost::move(u_lock), try_to_lock);
      BOOST_INTERPROCESS_CHECK(e_lock.owns() && !u_lock.owns());
      BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));

      upgradable_lock<SM> u_lock3(boost::move(e_lock));
      BOOST_INTERPROCESS_CHECK(u_lock3.owns() && !e_lock.owns());
      BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

      scoped_lock<SM> e_lock2(boost::move(u_lock3), ptime_delay_ms(SuccessTimeoutMs));
      BOOST_INTERPROCESS_CHECK(e_lock2.owns() && !u_lock3.owns());
      BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));

      sharable_lock<SM> s_lock2(boost::move(e_lock2));
      BOOST_INTERPROCESS_CHECK(s_lock2.owns() && !e_lock2.owns());
      BOOST_INTERPROCESS_CHECK(is_sharable(mtx));

      scoped_lock<SM> e_lock3(boost::move(s_lock2), try_to_lock);
      BOOST_INTERPROCESS_CHECK(e_lock3.owns() && !s_lock2.owns());
      BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   }
   {
      upgradable_lock<SM> u_lock(mtx);
      scoped_lock<SM> e_lock(boost::move(u_lock));
      BOOST_INTERPROCESS_CHECK(e_lock.owns() && !u_lock.owns());
      BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));
   }
   {
      upgradable_lock<SM> u_lock(mtx);
      sharable_lock<SM> s_lock(boost::move(u_lock));
      BOOST_INTERPROCESS_CHECK(s_lock.owns() && !u_lock.owns());
      BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   }
   //All the destructors must have released their locks
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!An upgrade to exclusive must wait for the sharable locks and
//!must block the new ones
template<typename SM>
void test_upgrade_waits_for_sharable()
{
   for(int flag = 0; flag != (int)UpgradeFlagsMax; ++flag){
      shared_val = 0;
      SM mtx;
      upgrader_data<SM> upgrader(SuccessTimeoutMs, flag);

      mtx.lock_sharable();
      dtl::OS_thread_t thr;
      dtl::thread_launch(thr, thread_adapter<SM>(upgrade_and_hold, &upgrader, mtx));

      //The upgrader has upgradable ownership and it must wait for this thread
      BOOST_INTERPROCESS_CHECK(upgrader.m_locking.wait());
      BOOST_INTERPROCESS_CHECK(wait_until_upgrading(mtx, upgrader));
      BOOST_INTERPROCESS_CHECK(!upgrader.m_acquired.signaled());

      //The upgrader must see this value after the upgrade
      shared_val = 10;
      mtx.unlock_sharable();
      BOOST_INTERPROCESS_CHECK(upgrader.m_acquired.wait());
      BOOST_INTERPROCESS_CHECK(is_exclusive(mtx));

      upgrader.m_release.signal();
      dtl::thread_join(thr);
      BOOST_INTERPROCESS_CHECK(upgrader.m_value == 10);
      BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
   }
}

//!An upgrade that times out must wake up the sharable lockers that it blocked,
//!and the thread must still have upgradable ownership
template<typename SM>
void test_timed_upgrade_rollback()
{
   SM mtx;
   upgrader_data<SM> upgrader(FailTimeoutMs, TimedUpgrade);
   data<SM> reader(2, 0, SharableOwner);

   mtx.lock_sharable();
   dtl::OS_thread_t thr_upgrader;
   dtl::thread_launch(thr_upgrader, thread_adapter<SM>(upgrade_and_hold, &upgrader, mtx));

   //Launch the reader when the upgrader blocks the new sharable locks. If this
   //thread is late the reader finds the mutex free and the test also passes.
   BOOST_INTERPROCESS_CHECK(upgrader.m_locking.wait());
   BOOST_INTERPROCESS_CHECK(wait_until_upgrading(mtx, upgrader));
   dtl::OS_thread_t thr_reader;
   dtl::thread_launch(thr_reader, thread_adapter<SM>(lock_and_hold, &reader, mtx));

   //The reader must obtain the lock although no other lock is released
   BOOST_INTERPROCESS_CHECK(upgrader.m_failed.wait());
   BOOST_INTERPROCESS_CHECK(waited_at_least(upgrader.m_elapsed_us, unsigned(upgrader.m_msecs)));
   BOOST_INTERPROCESS_CHECK(reader.m_acquired.wait());
   dtl::thread_join(thr_reader);
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

   upgrader.m_release.signal();
   dtl::thread_join(thr_upgrader);
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

//!Launches a thread that must be blocked until "unlock_function" is called.
//!The caller must own the mutex with a lock incompatible with "lock_type".
//!The signal only shows that the thread is about to lock: if it is late, it finds
//!the mutex already available and the test also passes.
template<typename SM>
void test_wakes_up(SM &mtx, void (SM::*unlock_function)(), OwnerType lock_type)
{
   data<SM> waiter(1, 0, lock_type);
   dtl::OS_thread_t thr;
   dtl::thread_launch(thr, thread_adapter<SM>(lock_and_hold, &waiter, mtx));
   BOOST_INTERPROCESS_CHECK(waiter.m_locking.wait());
   BOOST_INTERPROCESS_CHECK(!waiter.m_acquired.signaled());

   (mtx.*unlock_function)();
   BOOST_INTERPROCESS_CHECK(waiter.m_acquired.wait());
   dtl::thread_join(thr);
}

//!A downgrade or an unlock must wake up the threads that can obtain the lock
template<typename SM>
void test_downgrade_wakes_up()
{
   SM mtx;

   //exclusive -> upgradable
   mtx.lock();
   test_wakes_up<SM>(mtx, &SM::unlock_and_lock_upgradable, SharableOwner);
   BOOST_INTERPROCESS_CHECK(is_upgradable(mtx));

   //upgradable -> sharable
   test_wakes_up<SM>(mtx, &SM::unlock_upgradable_and_lock_sharable, UpgradableOwner);
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();

   //exclusive -> sharable
   mtx.lock();
   test_wakes_up<SM>(mtx, &SM::unlock_and_lock_sharable, SharableOwner);
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();

   mtx.lock();
   test_wakes_up<SM>(mtx, &SM::unlock_and_lock_sharable, UpgradableOwner);
   BOOST_INTERPROCESS_CHECK(is_sharable(mtx));
   mtx.unlock_sharable();

   //upgradable -> unlocked
   mtx.lock_upgradable();
   test_wakes_up<SM>(mtx, &SM::unlock_upgradable, UpgradableOwner);
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));

   mtx.lock_upgradable();
   test_wakes_up<SM>(mtx, &SM::unlock_upgradable, ExclusiveOwner);
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

static const int UpgradeIterations = 200;

struct upgrade_counters
{
   upgrade_counters()
      : m_first(0), m_second(0)
   {}

   //Both have the same value when the mutex does not have an exclusive owner
   int m_first;
   int m_second;
};

//!Reads with upgradable ownership and writes after the upgrade: the value
//!can't change between both operations
template<typename SM>
void upgrade_and_increment(void *arg, SM &sm)
{
   upgrade_counters &counters = *static_cast<upgrade_counters*>(arg);
   for(int i = 0; i != UpgradeIterations; ++i){
      sm.lock_upgradable();
      const int value = counters.m_first;
      BOOST_INTERPROCESS_CHECK(counters.m_second == value);
      sm.unlock_upgradable_and_lock();
      BOOST_INTERPROCESS_CHECK(counters.m_first == value && counters.m_second == value);
      counters.m_first = value + 1;
      counters.m_second = value + 1;
      sm.unlock_and_lock_sharable();
      BOOST_INTERPROCESS_CHECK(counters.m_first == counters.m_second);
      sm.unlock_sharable();
   }
}

template<typename SM>
void read_counters(void *arg, SM &sm)
{
   upgrade_counters &counters = *static_cast<upgrade_counters*>(arg);
   for(int i = 0; i != UpgradeIterations; ++i){
      sm.lock_sharable();
      BOOST_INTERPROCESS_CHECK(counters.m_first == counters.m_second);
      sm.unlock_sharable();
   }
}

//!Several threads read and upgrade at the same time
template<typename SM>
void test_concurrent_upgrades()
{
   SM mtx;
   upgrade_counters counters;
   dtl::OS_thread_t upgraders[2];
   dtl::OS_thread_t readers[2];
   for(int i = 0; i != 2; ++i){
      dtl::thread_launch(upgraders[i], thread_adapter<SM>(upgrade_and_increment, &counters, mtx));
      dtl::thread_launch(readers[i], thread_adapter<SM>(read_counters, &counters, mtx));
   }
   for(int i = 0; i != 2; ++i){
      dtl::thread_join(upgraders[i]);
      dtl::thread_join(readers[i]);
   }
   BOOST_INTERPROCESS_CHECK(counters.m_first == 2*UpgradeIterations);
   BOOST_INTERPROCESS_CHECK(counters.m_second == 2*UpgradeIterations);
   BOOST_INTERPROCESS_CHECK(is_unlocked(mtx));
}

template<typename SM>
void test_all_upgradable_mutex()
{
   std::cout << "test_upgradable_mutex_lock<" << typeid(SM).name() << ">" << std::endl;
   test_upgradable_mutex_lock<SM>();

   std::cout << "test_upgrade<" << typeid(SM).name() << ">" << std::endl;
   test_upgrade<SM>();

   std::cout << "test_failed_upgrade<" << typeid(SM).name() << ">" << std::endl;
   test_failed_upgrade<SM>();

   std::cout << "test_downgrade<" << typeid(SM).name() << ">" << std::endl;
   test_downgrade<SM>();

   std::cout << "test_upgrade_lock_objects<" << typeid(SM).name() << ">" << std::endl;
   test_upgrade_lock_objects<SM>();

   std::cout << "test_upgrade_waits_for_sharable<" << typeid(SM).name() << ">" << std::endl;
   test_upgrade_waits_for_sharable<SM>();

   std::cout << "test_timed_upgrade_rollback<" << typeid(SM).name() << ">" << std::endl;
   test_timed_upgrade_rollback<SM>();

   std::cout << "test_downgrade_wakes_up<" << typeid(SM).name() << ">" << std::endl;
   test_downgrade_wakes_up<SM>();

   std::cout << "test_concurrent_upgrades<" << typeid(SM).name() << ">" << std::endl;
   test_concurrent_upgrades<SM>();
}

}}}   //namespace boost { namespace interprocess { namespace test {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //#ifndef BOOST_INTERPROCESS_TEST_UPGRADABLE_MUTEX_TEST_TEMPLATE_HEADER
