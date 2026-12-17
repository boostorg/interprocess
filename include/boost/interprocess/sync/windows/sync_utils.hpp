//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_SYNC_UTILS_HPP
#define BOOST_INTERPROCESS_DETAIL_SYNC_UTILS_HPP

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
#include <boost/interprocess/sync/spin/mutex.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include <boost/interprocess/detail/atomic.hpp>
#include <boost/cstdint.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/sync/windows/winapi_semaphore_wrapper.hpp>
#include <boost/interprocess/sync/windows/winapi_mutex_wrapper.hpp>

//Shield against external warnings
#include <boost/interprocess/detail/config_external_begin.hpp>
#include <boost/container/map.hpp>
#include <boost/interprocess/detail/config_external_end.hpp>
#include <boost/container/flat_map.hpp>

#include <cstddef>

namespace boost {
namespace interprocess {
namespace ipcdetail {

inline bool bytes_to_str(const void *mem, const std::size_t mem_length, char *out_str, std::size_t &out_length)
{
   const std::size_t need_mem = mem_length*2+1;
   if(out_length < need_mem){
      out_length = need_mem;
      return false;
   }

   const char Characters [] =
      { '0', '1', '2', '3', '4', '5', '6', '7'
      , '8', '9', 'A', 'B', 'C', 'D', 'E', 'F' };

   std::size_t char_counter = 0;
   const char * const buf = (const char *)mem;
   for(std::size_t i = 0; i != mem_length; ++i){
      out_str[char_counter++] = Characters[(buf[i]&0xF0)>>4];
      out_str[char_counter++] = Characters[(buf[i]&0x0F)];
   }
   out_str[char_counter] = 0;
   return true;
}

inline bool bytes_to_str(const void *mem, const std::size_t mem_length, wchar_t *out_str, std::size_t &out_length)
{
   const std::size_t need_mem = mem_length*2+1;
   if(out_length < need_mem){
      out_length = need_mem;
      return false;
   }

   const wchar_t Characters [] =
      { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7'
      , L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F' };

   std::size_t char_counter = 0;
   const char * const buf = (const char *)mem;
   for(std::size_t i = 0; i != mem_length; ++i){
      out_str[char_counter++] = Characters[(buf[i]&0xF0)>>4];
      out_str[char_counter++] = Characters[(buf[i]&0x0F)];
   }
   out_str[char_counter] = 0;
   return true;
}

//!Identifier used to build the name of a native kernel object. The name is
//!global to the system, so the identifier must be unique among all processes.
//!
//!A performance counter value alone is not unique: the counter is shared by
//!all processes, so two processes (or two consecutive calls in the same
//!process) can read the same tick and open the same kernel object.
//!The process id is unique among live processes and the address of the
//!object is unique among live objects of the process. The counter value
//!protects against a reused process id or address while the kernel object
//!of the previous owner is still kept open by other processes.
class sync_id
{
   public:
   struct internal_type
   {
      __int64 m_tick;
      __int64 m_pid;
      __int64 m_addr;
   };

   //!The address of the identifier is unique among live identifiers of the
   //!process, as it is a member of the synchronization object.
   sync_id()
   {  generate(m_id, this);  }

   static void generate(internal_type &id, const void *addr)
   {
      winapi::query_performance_counter(&id.m_tick);
      id.m_pid  = static_cast<__int64>(winapi::get_current_process_id());
      id.m_addr = static_cast<__int64>(reinterpret_cast<std::size_t>(addr));
   }

   const internal_type &internal_pod() const
   {  return m_id;  }

   internal_type &internal_pod()
   {  return m_id;  }

   friend std::size_t hash_value(const sync_id &m)
   {
      return static_cast<std::size_t>(m.m_id.m_tick)
           ^ static_cast<std::size_t>(m.m_id.m_pid)
           ^ static_cast<std::size_t>(m.m_id.m_addr);
   }

   friend bool operator==(const sync_id &l, const sync_id &r)
   {
      return l.m_id.m_tick == r.m_id.m_tick
          && l.m_id.m_pid  == r.m_id.m_pid
          && l.m_id.m_addr == r.m_id.m_addr;
   }

   friend bool operator<(const sync_id &l, const sync_id &r)
   {
      if(l.m_id.m_tick != r.m_id.m_tick)
         return l.m_id.m_tick < r.m_id.m_tick;
      if(l.m_id.m_pid != r.m_id.m_pid)
         return l.m_id.m_pid < r.m_id.m_pid;
      return l.m_id.m_addr < r.m_id.m_addr;
   }

   private:
   internal_type m_id;
};

//!Handles of the kernel objects used by this process.
//!
//!Each address that uses a synchronization object has its own handle. If an
//!object is mapped several times, the kernel object stays open until the last
//!mapping that used it is unmapped.
//!
//!A thread can use a handle without the lock (see use_semaphore). Then the
//!handle has a use count, and a thread that must close it waits until the
//!count is zero. The count is decremented without the lock, so the entries
//!are in a node based map: an entry doesn't move while it's used.
class sync_handles
{
   enum type { MUTEX, SEMAPHORE };

   struct handle_data
   {
      explicit handle_data(const sync_id &id)
         : m_id(id), m_hnd(0), m_uses(0)
      {}

      handle_data(const handle_data &other)
         : m_id(other.m_id), m_hnd(other.m_hnd), m_uses(0)
      {  BOOST_ASSERT(!other.m_uses);  }

      handle_data &operator=(const handle_data &other)
      {
         BOOST_ASSERT(!m_uses && !other.m_uses);
         m_id = other.m_id;
         m_hnd = other.m_hnd;
         return *this;
      }

      bool used() const
      {  return ipcdetail::atomic_read32(&m_uses) != 0u;  }

      sync_id                  m_id;
      void                    *m_hnd;
      volatile boost::uint32_t m_uses;
   };

   //key: address of the sync type. Ordered map to allow closing handles when unmapping
   typedef boost::container::map<const void*, handle_data> addr_map_type;
   static const std::size_t LengthOfGlobal = sizeof("Global\\boost.ipc")-1;
   static const std::size_t StrSize        = LengthOfGlobal + (sizeof(sync_id)*2+1);
   typedef char NameBuf[StrSize];

   void fill_name(NameBuf &name, const sync_id &id) const
   {
      const char * const n = "Global\\boost.ipc";
      std::size_t i = 0;
      do{
         name[i] = n[i];
         ++i;
      } while(n[i]);
      std::size_t len = sizeof(NameBuf) - LengthOfGlobal;
      bytes_to_str(&id.internal_pod(), sizeof(id.internal_pod()), &name[LengthOfGlobal], len);
   }

   void throw_if_error(void *hnd_val) const
   {
      if(!hnd_val){
         const error_info err(static_cast<int>(winapi::get_last_error()));
         throw interprocess_exception(err);
      }
   }

   void* open_or_create_semaphore(const sync_id &id)
   {
      NameBuf name;
      fill_name(name, id);
      permissions unrestricted_security;
      unrestricted_security.set_unrestricted();
      winapi_semaphore_wrapper sem_wrapper;
      bool created;
      sem_wrapper.open_or_create
         (name, 0, winapi_semaphore_wrapper::MaxCount, unrestricted_security, created);
      throw_if_error(sem_wrapper.handle());
      return sem_wrapper.release();
   }

   void* open_or_create_mutex(const sync_id &id)
   {
      NameBuf name;
      fill_name(name, id);
      permissions unrestricted_security;
      unrestricted_security.set_unrestricted();
      winapi_mutex_wrapper mtx_wrapper;
      mtx_wrapper.open_or_create(name, unrestricted_security);
      throw_if_error(mtx_wrapper.handle());
      return mtx_wrapper.release();
   }

   static void close(void *hnd)
   {
      const int ret = winapi::close_handle(hnd);
      BOOST_ASSERT(ret != 0); (void)ret;  //Sanity check that handle was ok
   }

   typedef scoped_lock<spin_mutex> lock_t;

   //Unlocks and locks again until no thread uses the handles of the addresses
   //in [low, high). After that, the handles can be closed before unlocking.
   void wait_unused(lock_t &lock, const void *low, const void *high)
   {
      for(;;){
         addr_map_type::iterator it(map_.lower_bound(low));
         const addr_map_type::iterator itend(map_.lower_bound(high));
         while(it != itend && !it->second.used()){
            ++it;
         }
         if(it == itend){
            return;
         }
         lock.unlock();
         thread_yield();
         lock.lock();
      }
   }

   //mtx_ must be locked
   addr_map_type::iterator priv_obtain
      (lock_t &lock, type t, const sync_id &id, const void *mapping_address, bool *popen_created)
   {
      //Another process can destroy an object and construct a new one at the
      //same address. Don't close the handle of the old object while it's used
      for(;;){
         const addr_map_type::iterator old = map_.find(mapping_address);
         if(old == map_.end() || old->second.m_id == id || !old->second.used()){
            break;
         }
         lock.unlock();
         thread_yield();
         lock.lock();
      }
      const addr_map_type::iterator it =
         map_.insert(addr_map_type::value_type(mapping_address, handle_data(id))).first;
      handle_data &data = it->second;
      const bool must_open = !data.m_hnd || !(data.m_id == id);

      if(must_open){
         //The handle of an old object at the same address is stale
         if(data.m_hnd){
            close(data.m_hnd);
            data = handle_data(id);
         }
         BOOST_INTERPROCESS_TRY{
            data.m_hnd = t == MUTEX ? open_or_create_mutex(id) : open_or_create_semaphore(id);
         }
         BOOST_INTERPROCESS_CATCH(...){
            //Don't leave entries without a handle
            map_.erase(it);
            BOOST_INTERPROCESS_RETHROW
         } BOOST_INTERPROCESS_CATCH_END
      }
      if(popen_created) *popen_created = must_open;
      return it;
   }

   public:
   sync_handles()
   {}

   ~sync_handles()
   {
      BOOST_ASSERT(map_.empty()); //Sanity check that we don't leak handles
   }

   void *obtain_mutex(const sync_id &id, const void *mapping_address, bool *popen_created = 0)
   {
      lock_t lock(mtx_);
      return this->priv_obtain(lock, MUTEX, id, mapping_address, popen_created)->second.m_hnd;
   }

   //!The semaphore is always created with a zero count
   void *obtain_semaphore(const sync_id &id, const void *mapping_address, bool *popen_created = 0)
   {
      lock_t lock(mtx_);
      return this->priv_obtain(lock, SEMAPHORE, id, mapping_address, popen_created)->second.m_hnd;
   }

   //!Same as obtain_semaphore, but the handle is not closed until
   //!end_use_semaphore(uses) is called. The handle can be used without the lock.
   void *use_semaphore(const sync_id &id, const void *mapping_address, volatile boost::uint32_t *&uses)
   {
      lock_t lock(mtx_);
      handle_data &data = this->priv_obtain(lock, SEMAPHORE, id, mapping_address, 0)->second;
      ipcdetail::atomic_add32(&data.m_uses, 1u);
      uses = &data.m_uses;
      return data.m_hnd;
   }

   //!Doesn't need the lock: the entry can't be removed while it's used
   static void end_use_semaphore(volatile boost::uint32_t *uses)
   {
      BOOST_ASSERT(ipcdetail::atomic_read32(uses) != 0u);
      ipcdetail::atomic_sub32(uses, 1u);
   }

   void destroy_handle(const void *mapping_address)
   {
      lock_t lock(mtx_);
      wait_unused(lock, mapping_address, static_cast<const char*>(mapping_address) + 1);
      const addr_map_type::iterator it = map_.find(mapping_address);
      if(it != map_.end()){
         close(it->second.m_hnd);
         map_.erase(it);
      }
   }

   void destroy_syncs_in_range(const void *addr, std::size_t size)
   {
      const void * const low_id(addr);
      const void * const hig_id(static_cast<const char*>(addr)+size);
      lock_t lock(mtx_);
      wait_unused(lock, low_id, hig_id);
      const addr_map_type::iterator itlow(map_.lower_bound(low_id)),
                               ithig(map_.lower_bound(hig_id));
      for(addr_map_type::iterator it(itlow); it != ithig; ++it){
         close(it->second.m_hnd);
      }
      map_.erase(itlow, ithig);
   }

   private:
   spin_mutex mtx_;
   addr_map_type map_;
};


}  //namespace ipcdetail {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_DETAIL_SYNC_UTILS_HPP
