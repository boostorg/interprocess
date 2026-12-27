//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/smart_ptr/scoped_ptr.hpp>
#include <boost/interprocess/smart_ptr/deleter.hpp>
#include <boost/interprocess/managed_shared_memory.hpp>
#include <boost/interprocess/offset_ptr.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/move/detail/type_traits.hpp>
#include "get_process_id_name.hpp"

using namespace boost::interprocess;

struct object
{
   static int count;
   int value;

   explicit object(int v)
      : value(v)
   {  ++count; }

   ~object()
   {  --count; }

   private:
   object(const object &);
   object & operator=(const object &);
};

int object::count = 0;

//A deleter with state and a default constructor. "pointer" is not defined, so scoped_ptr stores a raw pointer
struct counting_deleter
{
   static int default_calls;
   int *calls;

   counting_deleter()
      : calls(&default_calls)
   {}

   explicit counting_deleter(int &c)
      : calls(&c)
   {}

   void operator()(object *p) const
   {  ++*calls; delete p;  }
};

int counting_deleter::default_calls = 0;

typedef scoped_ptr<object, counting_deleter> scoped_object;

BOOST_MOVE_STATIC_ASSERT((boost::move_detail::is_same<scoped_object::element_type, object>::value));
BOOST_MOVE_STATIC_ASSERT((boost::move_detail::is_same<scoped_object::deleter_type, counting_deleter>::value));
BOOST_MOVE_STATIC_ASSERT((boost::move_detail::is_same<scoped_object::pointer, object*>::value));

template<class ScopedPtr>
bool converts_to_true(const ScopedPtr &p)
{
   if(p)
      return true;
   return false;
}

void test_constructor_destructor()
{
   counting_deleter::default_calls = 0;
   int calls = 0;
   //Empty: the deleter must not be called
   {
      scoped_object p;
      BOOST_TEST(p.get() == 0);
      scoped_object p2(0, counting_deleter(calls));
      BOOST_TEST(p2.get() == 0);
   }
   BOOST_TEST_EQ(counting_deleter::default_calls, 0);
   BOOST_TEST_EQ(calls, 0);
   //Default deleter
   {
      object *const raw = new object(1);
      scoped_object p(raw);
      BOOST_TEST(p.get() == raw);
      BOOST_TEST_EQ(object::count, 1);
   }
   BOOST_TEST_EQ(object::count, 0);
   BOOST_TEST_EQ(counting_deleter::default_calls, 1);
   //Deleter with state
   {
      scoped_object p(new object(2), counting_deleter(calls));
      BOOST_TEST_EQ(object::count, 1);
   }
   BOOST_TEST_EQ(object::count, 0);
   BOOST_TEST_EQ(calls, 1);
   BOOST_TEST_EQ(counting_deleter::default_calls, 1);
}

void test_observers()
{
   object *const raw = new object(3);
   scoped_object p(raw);
   const scoped_object &cp = p;

   BOOST_TEST(p.get() == raw);
   BOOST_TEST(cp.get() == raw);
   BOOST_TEST(&*p == raw);
   BOOST_TEST(&*cp == raw);
   BOOST_TEST_EQ(p->value, 3);
   BOOST_TEST_EQ(cp->value, 3);
   p->value = 4;
   BOOST_TEST_EQ((*cp).value, 4);
   BOOST_TEST(boost::interprocess::to_raw_pointer(p) == raw);

   BOOST_TEST(converts_to_true(p));
   BOOST_TEST(!!p);

   scoped_object empty;
   BOOST_TEST(!converts_to_true(empty));
   BOOST_TEST(!empty);
   BOOST_TEST(boost::interprocess::to_raw_pointer(empty) == 0);
}

void test_reset()
{
   counting_deleter::default_calls = 0;
   int calls = 0, calls2 = 0;
   {
      scoped_object p(new object(1), counting_deleter(calls));

      //reset(p) destroys the old object and keeps the deleter
      object *const raw = new object(2);
      p.reset(raw);
      BOOST_TEST(p.get() == raw);
      BOOST_TEST_EQ(object::count, 1);
      BOOST_TEST_EQ(calls, 1);

      //reset() destroys the object with the original deleter
      p.reset();
      BOOST_TEST(!p);
      BOOST_TEST_EQ(object::count, 0);
      BOOST_TEST_EQ(calls, 2);

      //Nothing to destroy
      p.reset();
      BOOST_TEST_EQ(calls, 2);
      p.reset(new object(3));
      BOOST_TEST_EQ(calls, 2);

      //reset(p, d) destroys the old object with the old deleter and stores the new deleter
      p.reset(new object(4), counting_deleter(calls2));
      BOOST_TEST_EQ(p->value, 4);
      BOOST_TEST_EQ(object::count, 1);
      BOOST_TEST_EQ(calls, 3);
      BOOST_TEST_EQ(calls2, 0);
   }
   BOOST_TEST_EQ(object::count, 0);
   BOOST_TEST_EQ(calls, 3);
   BOOST_TEST_EQ(calls2, 1);
   BOOST_TEST_EQ(counting_deleter::default_calls, 0);
}

void test_release()
{
   int calls = 0;
   object *const raw = new object(1);
   {
      scoped_object p(raw, counting_deleter(calls));
      BOOST_TEST(p.release() == raw);
      BOOST_TEST(!p);
      BOOST_TEST(p.release() == 0);
   }
   BOOST_TEST_EQ(calls, 0);
   BOOST_TEST_EQ(object::count, 1);
   delete raw;
}

void test_swap()
{
   int calls1 = 0, calls2 = 0;
   {
      object *const raw1 = new object(1);
      object *const raw2 = new object(2);
      scoped_object p1(raw1, counting_deleter(calls1));
      {
         scoped_object p2(raw2, counting_deleter(calls2));

         p1.swap(p2);
         BOOST_TEST(p1.get() == raw2);
         BOOST_TEST(p2.get() == raw1);

         swap(p1, p2);
         BOOST_TEST(p1.get() == raw1);
         BOOST_TEST(p2.get() == raw2);

         swap(p1, p2);
         BOOST_TEST_EQ(calls1, 0);
         BOOST_TEST_EQ(calls2, 0);
      }
      //p2 had the first object and its deleter
      BOOST_TEST_EQ(calls1, 1);
      BOOST_TEST_EQ(calls2, 0);
      BOOST_TEST_EQ(p1->value, 2);

      //Swap with an empty scoped_ptr
      scoped_object empty;
      p1.swap(empty);
      BOOST_TEST(!p1);
      BOOST_TEST(empty.get() == raw2);
   }
   BOOST_TEST_EQ(calls1, 1);
   BOOST_TEST_EQ(calls2, 1);
   BOOST_TEST_EQ(object::count, 0);
}

//interprocess::deleter has state, no default constructor and an offset_ptr as "pointer"
void test_managed_memory()
{
   typedef managed_shared_memory::segment_manager  segment_manager_t;
   typedef deleter<object, segment_manager_t>      deleter_t;
   typedef scoped_ptr<object, deleter_t>           scoped_shm_object;

   BOOST_MOVE_STATIC_ASSERT((boost::move_detail::is_same<scoped_shm_object::pointer, offset_ptr<object> >::value));

   shared_memory_object::remove(test::get_process_id_name());
   {
      managed_shared_memory shmem(create_only, test::get_process_id_name(), 65536);
      const deleter_t d(shmem.get_segment_manager());
      {
         scoped_shm_object p(shmem.construct<object>("a")(1), d);
         BOOST_TEST(p.get() == shmem.find<object>("a").first);
         BOOST_TEST_EQ(p->value, 1);
         BOOST_TEST_EQ((*p).value, 1);

         p.reset(shmem.construct<object>("b")(2));
         BOOST_TEST(shmem.find<object>("a").first == 0);
         BOOST_TEST(p.get() == shmem.find<object>("b").first);

         p.reset(shmem.construct<object>(anonymous_instance)(3), d);
         BOOST_TEST(shmem.find<object>("b").first == 0);
         BOOST_TEST_EQ(p->value, 3);

         p.reset();
         BOOST_TEST(!p);
         BOOST_TEST_EQ(object::count, 0);

         //The destructor destroys the last object
         p.reset(shmem.construct<object>("c")(4));

         scoped_shm_object p2(shmem.construct<object>("d")(5), d);
         p.swap(p2);
         BOOST_TEST_EQ(p->value, 5);
         BOOST_TEST_EQ(p2->value, 4);

         //The object is not destroyed
         BOOST_TEST(p2.release() == shmem.find<object>("c").first);
      }
      BOOST_TEST(shmem.find<object>("d").first == 0);
      BOOST_TEST(shmem.destroy<object>("c"));
      BOOST_TEST_EQ(object::count, 0);
      BOOST_TEST(shmem.all_memory_deallocated());
   }
   shared_memory_object::remove(test::get_process_id_name());
}

int main()
{
   test_constructor_destructor();
   test_observers();
   test_reset();
   test_release();
   test_swap();
   test_managed_memory();
   return boost::report_errors();
}
