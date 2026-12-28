//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026-2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/anonymous_shared_memory.hpp>
#include <boost/core/lightweight_test.hpp>
#include <iostream>
#include <string>
#include "get_process_id_name.hpp"

using namespace boost::interprocess;

const std::size_t MemSize = 99999*4;

//Writes in the region the pattern of the bytes [first, first + region.get_size()) of the shared memory
void fill_pattern(const mapped_region &region, std::size_t first)
{
   unsigned char *const p = static_cast<unsigned char*>(region.get_address());
   for(std::size_t i = 0, max = region.get_size(); i != max; ++i)
      p[i] = static_cast<unsigned char>(first + i);
}

//Checks that the region has the pattern of the bytes [first, first + region.get_size()) of the shared memory
bool check_pattern(const mapped_region &region, std::size_t first)
{
   const unsigned char *const p = static_cast<const unsigned char*>(region.get_address());
   for(std::size_t i = 0, max = region.get_size(); i != max; ++i){
      if(p[i] != static_cast<unsigned char>(first + i))
         return false;
   }
   return true;
}

//Creates a shared memory object of MemSize bytes and removes it in the destructor
class test_memory
{
   std::string m_name;

   test_memory(const test_memory &);
   test_memory & operator=(const test_memory &);

   public:
   explicit test_memory(const char *suffix = "")
      : m_name(test::get_process_id_name())
   {
      m_name += suffix;
      shared_memory_object::remove(m_name.c_str());
      shared_memory_object mapping(create_only, m_name.c_str(), read_write);
      mapping.truncate(MemSize);
   }

   ~test_memory()
   {  shared_memory_object::remove(m_name.c_str());  }

   const char *name() const
   {  return m_name.c_str();  }

   void fill() const
   {
      shared_memory_object mapping(open_only, this->name(), read_write);
      fill_pattern(mapped_region(mapping, read_write), 0);
   }
};

void test_construct()
{
   //Default constructor
   {
      const mapped_region region;
      BOOST_TEST(region.get_address() == 0);
      BOOST_TEST_EQ(region.get_size(), 0u);
   }

   test_memory mem;
   //Write each half of the memory with a different region
   {
      shared_memory_object mapping(open_only, mem.name(), read_write);
      mapped_region region (mapping, read_write, 0, MemSize/2, 0);
      mapped_region region2(mapping, read_write, MemSize/2, MemSize - MemSize/2, 0);
      BOOST_TEST_EQ(region.get_size(),  MemSize/2);
      BOOST_TEST_EQ(region2.get_size(), MemSize - MemSize/2);
      BOOST_TEST(region.get_mode() == read_write);
      fill_pattern(region,  0);
      fill_pattern(region2, MemSize/2);
   }
   //Read each half with a different region
   {
      shared_memory_object mapping(open_only, mem.name(), read_write);
      mapped_region region (mapping, read_write, 0, MemSize/2, 0);
      mapped_region region2(mapping, read_write, MemSize/2, MemSize - MemSize/2, 0);
      BOOST_TEST(check_pattern(region, 0));
      BOOST_TEST(check_pattern(region2, MemSize/2));
   }
   //Read all the memory with a single read only region
   {
      shared_memory_object mapping(open_only, mem.name(), read_only);
      mapped_region region(mapping, read_only);
      BOOST_TEST_EQ(region.get_size(), MemSize);
      BOOST_TEST(region.get_mode() == read_only);
      BOOST_TEST(check_pattern(region, 0));
   }
   //If the size is zero, the region maps until the end. The offset is not page aligned
   {
      shared_memory_object mapping(open_only, mem.name(), read_only);
      const std::size_t offset = mapped_region::get_page_size() + 100u;
      mapped_region region(mapping, read_only, static_cast<offset_t>(offset));
      BOOST_TEST_EQ(region.get_size(), MemSize - offset);
      BOOST_TEST(check_pattern(region, offset));
   }
   #ifdef BOOST_INTERPROCESS_WCHAR_NAMED_RESOURCES
   //Open the shared memory with the wide character name
   {
      shared_memory_object mapping(open_only, test::get_process_id_wname(), read_only);
      mapped_region region(mapping, read_only);
      BOOST_TEST_EQ(region.get_size(), MemSize);
      BOOST_TEST(check_pattern(region, 0));
   }
   #endif   //BOOST_INTERPROCESS_WCHAR_NAMED_RESOURCES
}

void test_construct_copy_on_write()
{
   test_memory mem;
   mem.fill();
   shared_memory_object mapping(open_only, mem.name(), read_write);
   {
      mapped_region region(mapping, copy_on_write);
      BOOST_TEST(region.get_mode() == copy_on_write);
      BOOST_TEST(check_pattern(region, 0));
      fill_pattern(region, 1);
      BOOST_TEST(check_pattern(region, 1));
   }
   //The shared memory does not change
   mapped_region region(mapping, read_only);
   BOOST_TEST(check_pattern(region, 0));
}

void test_construct_busy_address()
{
   test_memory mem, mem2("_2");
   shared_memory_object mapping(open_only, mem.name(), read_only);
   mapped_region region(mapping, read_only);
   shared_memory_object mapping2(open_only, mem2.name(), read_write);

   bool busy = false;
   BOOST_INTERPROCESS_TRY{
      mapped_region region2(mapping2, read_only, 0, MemSize, region.get_address());
   }
   BOOST_INTERPROCESS_CATCH(interprocess_exception &e){
      busy = e.get_error_code() == busy_error;
   } BOOST_INTERPROCESS_CATCH_END
   BOOST_TEST(busy);
}

void test_construct_anonymous()
{
   mapped_region region(anonymous_shared_memory(MemSize));
   BOOST_TEST_EQ(region.get_size(), MemSize);
   fill_pattern(region, 0);
   BOOST_TEST(check_pattern(region, 0));
}

void test_move_and_swap()
{
   test_memory mem;
   mem.fill();
   shared_memory_object mapping(open_only, mem.name(), read_write);

   //Move constructor
   mapped_region region(mapping, read_only, 0, MemSize/2);
   void *const address = region.get_address();
   mapped_region region2(boost::move(region));
   BOOST_TEST(region.get_address() == 0);
   BOOST_TEST_EQ(region.get_size(), 0u);
   BOOST_TEST(region2.get_address() == address);
   BOOST_TEST_EQ(region2.get_size(), MemSize/2);
   BOOST_TEST(region2.get_mode() == read_only);

   //Move assignment, the old region of the target is unmapped
   mapped_region region3(mapping, read_write);
   region3 = boost::move(region2);
   BOOST_TEST(region2.get_address() == 0);
   BOOST_TEST_EQ(region2.get_size(), 0u);
   BOOST_TEST(region3.get_address() == address);
   BOOST_TEST_EQ(region3.get_size(), MemSize/2);
   BOOST_TEST(region3.get_mode() == read_only);
   BOOST_TEST(check_pattern(region3, 0));

   //Swap
   mapped_region region4(mapping, read_write, MemSize/2, MemSize/4);
   void *const address4 = region4.get_address();
   region3.swap(region4);
   BOOST_TEST(region3.get_address() == address4);
   BOOST_TEST_EQ(region3.get_size(), MemSize/4);
   BOOST_TEST(region3.get_mode() == read_write);
   BOOST_TEST(region4.get_address() == address);
   BOOST_TEST_EQ(region4.get_size(), MemSize/2);
   BOOST_TEST(region4.get_mode() == read_only);
   BOOST_TEST(check_pattern(region3, MemSize/2));
   BOOST_TEST(check_pattern(region4, 0));

   swap(region3, region4);
   BOOST_TEST(region3.get_address() == address);
   BOOST_TEST(region4.get_address() == address4);
}

void test_flush()
{
   test_memory mem;
   const std::size_t page_size = mapped_region::get_page_size();
   shared_memory_object mapping(open_only, mem.name(), read_write);
   mapped_region region (mapping, read_write, 0, MemSize/2);
   //This offset is not page aligned
   mapped_region region2(mapping, read_write, MemSize/2, MemSize - MemSize/2);
   fill_pattern(region,  0);
   fill_pattern(region2, MemSize/2);

   //All the region
   BOOST_TEST(region.flush());
   BOOST_TEST(region.flush(0, 0, false));
   BOOST_TEST(region2.flush(0, 0, true));
   BOOST_TEST(region2.flush(0, 0, false));
   //A range
   BOOST_TEST(region.flush(0, 100, false));
   BOOST_TEST(region.flush(page_size, 100, false));
   BOOST_TEST(region.flush(page_size, 0, true));
   //Ranges that do not start at a page boundary
   BOOST_TEST(region.flush(100, 50, false));
   BOOST_TEST(region.flush(page_size + 10, 20, true));
   BOOST_TEST(region2.flush(100, 50, false));
   BOOST_TEST(region2.flush(page_size + 10, 0, false));

   //Ranges out of the region
   BOOST_TEST(!region.flush(region.get_size(), 0, false));
   BOOST_TEST(!region.flush(0, region.get_size() + 1u, false));
   BOOST_TEST(!region.flush(page_size, region.get_size(), false));
   //No region
   mapped_region empty;
   BOOST_TEST(!empty.flush());
}

void test_shrink_by_from_back()
{
   test_memory mem;
   mem.fill();
   const std::size_t page_size = mapped_region::get_page_size();
   shared_memory_object mapping(open_only, mem.name(), read_only);

   //Several pages
   {
      mapped_region region(mapping, read_only);
      void *const address = region.get_address();
      BOOST_TEST(region.shrink_by(MemSize/2, true));
      BOOST_TEST_EQ(region.get_size(), MemSize - MemSize/2);
      BOOST_TEST(region.get_address() == address);
      BOOST_TEST(check_pattern(region, 0));
   }
   //Regions with a size or an offset that is not page aligned
   for(std::size_t offset = 0; offset != 200; offset += 100){
      mapped_region region(mapping, read_only, static_cast<offset_t>(offset), page_size + page_size/4);
      void *const address = region.get_address();
      std::size_t size = region.get_size();

      //The new end is in the same page as the old end
      size -= 100;
      BOOST_TEST(region.shrink_by(100, true));
      BOOST_TEST_EQ(region.get_size(), size);
      BOOST_TEST(check_pattern(region, offset));

      //The new end is in the previous page
      size -= page_size/2;
      BOOST_TEST(region.shrink_by(page_size/2, true));
      BOOST_TEST_EQ(region.get_size(), size);
      BOOST_TEST(region.get_address() == address);
      BOOST_TEST(check_pattern(region, offset));
   }
}

void test_shrink_by_from_front()
{
   test_memory mem;
   mem.fill();
   const std::size_t page_size = mapped_region::get_page_size();
   shared_memory_object mapping(open_only, mem.name(), read_only);

   //Several pages
   {
      mapped_region region(mapping, read_only);
      char *const address = static_cast<char*>(region.get_address());
      BOOST_TEST(region.shrink_by(MemSize/2, false));
      BOOST_TEST_EQ(region.get_size(), MemSize - MemSize/2);
      BOOST_TEST(region.get_address() == address + MemSize/2);
      BOOST_TEST(check_pattern(region, MemSize/2));

      //Now from the back
      BOOST_TEST(region.shrink_by(MemSize/4, true));
      BOOST_TEST_EQ(region.get_size(), MemSize - MemSize/2 - MemSize/4);
      BOOST_TEST(check_pattern(region, MemSize/2));
   }
   //Regions with a size or an offset that is not page aligned
   for(std::size_t offset = 0; offset != 200; offset += 100){
      mapped_region region(mapping, read_only, static_cast<offset_t>(offset), page_size + page_size/4);
      char *const address = static_cast<char*>(region.get_address());
      const std::size_t size = region.get_size();

      //The new start is in the same page as the old start
      BOOST_TEST(region.shrink_by(100, false));
      BOOST_TEST_EQ(region.get_size(), size - 100);
      BOOST_TEST(region.get_address() == address + 100);
      BOOST_TEST(check_pattern(region, offset + 100));

      //The new start is in the next page
      BOOST_TEST(region.shrink_by(page_size, false));
      BOOST_TEST_EQ(region.get_size(), size - 100 - page_size);
      BOOST_TEST(region.get_address() == address + 100 + page_size);
      BOOST_TEST(check_pattern(region, offset + 100 + page_size));
   }
}

void test_shrink_by_limits()
{
   test_memory mem;
   mem.fill();
   shared_memory_object mapping(open_only, mem.name(), read_only);

   for(int from_back = 0; from_back != 2; ++from_back){
      mapped_region region(mapping, read_only);
      //More bytes than the size: nothing changes
      BOOST_TEST(!region.shrink_by(MemSize + 1u, from_back != 0));
      BOOST_TEST_EQ(region.get_size(), MemSize);
      //Zero bytes
      BOOST_TEST(region.shrink_by(0, from_back != 0));
      BOOST_TEST_EQ(region.get_size(), MemSize);
      BOOST_TEST(check_pattern(region, 0));
      //All the bytes: the memory is unmapped
      BOOST_TEST(region.shrink_by(MemSize, from_back != 0));
      BOOST_TEST(region.get_address() == 0);
      BOOST_TEST(!region.shrink_by(1, from_back != 0));
   }
}

void test_advise()
{
   test_memory mem;
   mem.fill();
   shared_memory_object mapping(open_only, mem.name(), read_only);
   mapped_region region(mapping, read_only);

   #if defined(POSIX_MADV_NORMAL) || defined(MADV_NORMAL)
   BOOST_TEST(region.advise(mapped_region::advice_normal));
   #endif

   #if defined(POSIX_MADV_SEQUENTIAL) || defined(MADV_SEQUENTIAL)
   BOOST_TEST(region.advise(mapped_region::advice_sequential));
   #endif

   #if defined(POSIX_MADV_RANDOM) || defined(MADV_RANDOM)
   BOOST_TEST(region.advise(mapped_region::advice_random));
   #endif

   #if defined(POSIX_MADV_WILLNEED) || defined(MADV_WILLNEED)
   BOOST_TEST(region.advise(mapped_region::advice_willneed));
   #endif

   #if defined(POSIX_MADV_DONTNEED) || (defined(MADV_DONTNEED) && defined(BOOST_INTERPROCESS_MADV_DONTNEED_HAS_NONDESTRUCTIVE_SEMANTICS))
   BOOST_TEST(region.advise(mapped_region::advice_dontneed));
   #endif

   //The contents don't change
   BOOST_TEST(check_pattern(region, 0));
}

int main ()
{
   BOOST_INTERPROCESS_TRY{
      test_construct();
      test_construct_copy_on_write();
      test_construct_busy_address();
      test_construct_anonymous();
      test_move_and_swap();
      test_flush();
      test_shrink_by_from_back();
      test_shrink_by_from_front();
      test_shrink_by_limits();
      test_advise();
   }
   BOOST_INTERPROCESS_CATCH(std::exception &exc){
      std::cout << "Unhandled exception: " << exc.what() << std::endl;
      return 1;
   } BOOST_INTERPROCESS_CATCH_END
   return boost::report_errors();
}
