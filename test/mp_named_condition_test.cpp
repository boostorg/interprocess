//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

//Tests that a named condition notifies waiters that use a different object
//with the same name, in the same process and in another process.

#include <boost/interprocess/sync/named_condition.hpp>
#include <boost/interprocess/sync/named_condition_any.hpp>
#include <boost/interprocess/sync/named_mutex.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>
#include <boost/interprocess/detail/os_thread_functions.hpp>
#include <boost/interprocess/exceptions.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>
#include <cstdlib>
#include <iostream>
#include <string>
#include "util.hpp"
#include "get_process_id_name.hpp"

#if defined(BOOST_INTERPROCESS_WINDOWS)
#include <boost/interprocess/sync/windows/named_condition_any.hpp>
#include <boost/interprocess/sync/windows/named_mutex.hpp>
#endif

using namespace boost::interprocess;

//The notifier repeats the handshake this number of times
static const int Iterations = 10;
static const unsigned WaitMs = 30000u;

struct names
{
   explicit names(const std::string &prefix)
      : mutex(prefix + "_mtx"), request(prefix + "_req"), reply(prefix + "_rep"), turn(prefix + "_turn")
   {}

   const std::string mutex;
   const std::string request;
   const std::string reply;
   const std::string turn;
};

//A variable shared by both sides, protected by the mutex. It is needed
//because a condition can wake up without a notification.
enum turn_t { WaiterTurn, NotifierTurn };

class shared_turn
{
   public:
   shared_turn(create_only_t, const char *name)
      : m_shm(create_only, name, read_write), m_region()
   {
      m_shm.truncate(sizeof(turn_t));
      this->map();
      this->get() = NotifierTurn;
   }

   shared_turn(open_only_t, const char *name)
      : m_shm(open_only, name, read_write), m_region()
   {  this->map();  }

   turn_t &get() const
   {  return *static_cast<turn_t*>(m_region.get_address());  }

   private:
   void map()
   {
      mapped_region region(m_shm, read_write);
      m_region.swap(region);
   }

   shared_memory_object m_shm;
   mapped_region m_region;
};

//Returns false if no notification is received
template<class Condition, class Lock>
bool wait_turn(Condition &condition, Lock &lock, const shared_turn &turn, turn_t wanted)
{
   while(turn.get() != wanted){
      //Don't use the predicate version: it returns true after a
      //timeout if the predicate is true, and hides a lost notification
      if(!condition.timed_wait(lock, test::ptime_delay_ms(WaitMs)))
         return false;
   }
   return true;
}

template<class Condition, class Mutex>
struct remover
{
   explicit remover(const names &n)
      : m_names(n)
   {  this->remove();   }

   ~remover()
   {  this->remove();   }

   void remove()
   {
      Mutex::remove(m_names.mutex.c_str());
      Condition::remove(m_names.request.c_str());
      Condition::remove(m_names.reply.c_str());
      shared_memory_object::remove(m_names.turn.c_str());
   }

   const names &m_names;
};

//The main thread holds the mutex until it waits, so no notification can be
//sent before the other side waits. Each side waits and notifies in turns.
template<class Condition, class Mutex>
bool notifier_side(const names &n)
{
   Mutex mutex(open_only, n.mutex.c_str());
   Condition request(open_only, n.request.c_str());
   Condition reply(open_only, n.reply.c_str());
   const shared_turn turn(open_only, n.turn.c_str());

   scoped_lock<Mutex> lock(mutex);
   for(int i = 0; i != Iterations; ++i){
      turn.get() = WaiterTurn;
      //Alternate both notification functions
      if(i % 2)
         request.notify_one();
      else
         request.notify_all();

      if(!wait_turn(reply, lock, turn, NotifierTurn))
         return false;
   }
   return true;
}

template<class Condition, class Mutex>
struct notifier_thread
{
   notifier_thread(const names &n, bool &result)
      : m_names(&n), m_result(&result)
   {}

   void operator()() const
   {
      BOOST_INTERPROCESS_TRY{
         *m_result = notifier_side<Condition, Mutex>(*m_names);
      }
      BOOST_INTERPROCESS_CATCH(std::exception &ex){
         std::cout << "notifier thread: " << ex.what() << std::endl;
      } BOOST_INTERPROCESS_CATCH_END
   }

   const names *m_names;
   bool *m_result;
};

struct notifier_process
{
   notifier_process(const std::string &command, bool &result)
      : m_command(&command), m_result(&result)
   {}

   void operator()() const
   {  *m_result = 0 == std::system(m_command->c_str());  }

   const std::string *m_command;
   bool *m_result;
};

template<class Condition, class Mutex, class Notifier>
bool waiter_side(const names &n, const Notifier &notifier, const bool &notifier_result)
{
   Mutex mutex(create_only, n.mutex.c_str());
   Condition request(create_only, n.request.c_str());
   Condition reply(create_only, n.reply.c_str());
   const shared_turn turn(create_only, n.turn.c_str());

   ipcdetail::OS_thread_t thread;
   bool ok = true;
   {
      scoped_lock<Mutex> lock(mutex);
      if(0 != ipcdetail::thread_launch(thread, notifier))
         return false;

      for(int i = 0; ok && i != Iterations; ++i){
         ok = wait_turn(request, lock, turn, WaiterTurn);
         turn.get() = NotifierTurn;
         reply.notify_one();
      }
   }
   ipcdetail::thread_join(thread);
   return ok && notifier_result;
}

template<class Condition, class Mutex>
bool test_condition(const char *type, const char *program)
{
   const std::string prefix(std::string(test::get_process_id_name()) + type);
   const names n(prefix);

   //Two objects in the same process
   {
      const remover<Condition, Mutex> r(n); (void)r;
      bool result = false;
      if(!waiter_side<Condition, Mutex>(n, notifier_thread<Condition, Mutex>(n, result), result)){
         std::cout << type << ": failed with two objects in one process" << std::endl;
         return false;
      }
   }
   //Two processes
   {
      const remover<Condition, Mutex> r(n); (void)r;
      bool result = false;
      const std::string command(std::string(program) + " " + type + " " + prefix);
      if(!waiter_side<Condition, Mutex>(n, notifier_process(command, result), result)){
         std::cout << type << ": failed with two processes" << std::endl;
         return false;
      }
   }
   return true;
}

int main(int argc, char *argv[])
{
   BOOST_INTERPROCESS_TRY{
      if(argc == 1){ //Parent process
         if(!test_condition<named_condition, named_mutex>("cond", argv[0]))
            return 1;
         if(!test_condition<named_condition_any, named_mutex>("any", argv[0]))
            return 1;
         #if defined(BOOST_INTERPROCESS_WINDOWS)
         if(!test_condition<ipcdetail::winapi_named_condition_any, ipcdetail::winapi_named_mutex>("win", argv[0]))
            return 1;
         #endif
      }
      else{ //Child process
         const std::string type(argv[1]);
         const names n(argv[2]);
         bool ok = false;
         if(type == "cond")
            ok = notifier_side<named_condition, named_mutex>(n);
         else if(type == "any")
            ok = notifier_side<named_condition_any, named_mutex>(n);
         #if defined(BOOST_INTERPROCESS_WINDOWS)
         else if(type == "win")
            ok = notifier_side<ipcdetail::winapi_named_condition_any, ipcdetail::winapi_named_mutex>(n);
         #endif
         return ok ? 0 : 1;
      }
   }
   BOOST_INTERPROCESS_CATCH(std::exception &ex){
      std::cout << ex.what() << std::endl;
      return 2;
   } BOOST_INTERPROCESS_CATCH_END
   return 0;
}
