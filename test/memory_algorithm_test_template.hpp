//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2006-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_TEST_MEMORY_ALGORITHM_TEST_TEMPLATE_HEADER
#define BOOST_INTERPROCESS_TEST_MEMORY_ALGORITHM_TEST_TEMPLATE_HEADER

#include <boost/interprocess/detail/config_begin.hpp>

#include <boost/container/vector.hpp>

#include <vector>
#include <algorithm> //std::remove
#include <iostream>
#include <new> //std::nothrow
#include <cstring>   //std::memset
#include <typeinfo>

namespace {

bool is_aligned(void *ptr, std::size_t alignment)
{
   return ((std::size_t)ptr & (alignment - 1)) == 0;
}

}  //namespace {

namespace boost { namespace interprocess { namespace test {

enum deallocation_type { DirectDeallocation, InverseDeallocation, MixedDeallocation, EndDeallocationType };

//This test allocates until there is no more memory
//and after that deallocates all in the inverse order
template<class SegMngr>
bool test_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   for( deallocation_type t = DirectDeallocation
      ; t != EndDeallocationType
      ; t = (deallocation_type)((int)t + 1)){
      std::vector<void*> buffers;
      typename SegMngr::size_type free_memory = sm.get_free_memory();

      for(size_type i = 0; true; ++i){
         void *ptr = sm.allocate(i, std::nothrow);
         if(!ptr)
            break;
         size_type size = sm.size(ptr);
         std::memset(ptr, 0, size);
         buffers.push_back(ptr);
      }

      switch(t){
         case DirectDeallocation:
         {
            for(std::size_t j = 0, max = buffers.size()
               ;j < max
               ;++j){
               sm.deallocate(buffers[j]);
            }
         }
         break;
         case InverseDeallocation:
         {
            for(std::size_t j = buffers.size()
               ;j--
               ;){
               sm.deallocate(buffers[j]);
            }
         }
         break;
         case MixedDeallocation:
         {
            for(std::size_t j = 0, max = buffers.size()
               ;j < max
               ;++j){
               std::size_t pos = (j%4)*(buffers.size())/4;
               sm.deallocate(buffers[pos]);
               buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
            }
         }
         break;
         default:
         break;
      }
      bool ok = free_memory == sm.get_free_memory() &&
               sm.all_memory_deallocated() && sm.check_sanity();
      if(!ok)  return ok;
   }
   return true;
}

//This test allocates until there is no more memory
//and after that tries to shrink all the buffers to the
//half of the original size
template<class SegMngr>
bool test_allocation_shrink(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;
   std::vector<size_type> sizes;

   //Allocate buffers with extra memory
   for(size_type i = 0; true; ++i){
      void *ptr = sm.allocate(i*2, std::nothrow);
      if(!ptr)
         break;
      size_type size = sm.size(ptr);
      std::memset(ptr, 0, size);
      buffers.push_back(ptr);
      sizes.push_back(size);
   }

   //Now shrink to half
   for(std::size_t i = 0, max = buffers.size()
      ;i < max
      ; ++i){
      typename SegMngr::size_type received_size;
      char *reuse = static_cast<char*>(buffers[i]);
      if(sm.template allocation_command<char>
         ( boost::interprocess::shrink_in_place | boost::interprocess::nothrow_allocation, sizes[i]
         , received_size = size_type(i), reuse)){
         if(received_size > sizes[i]){
            return false;
         }
         if(received_size < size_type(i)){
            return false;
         }
         const size_type sz = sm.size(buffers[i]);
         if (received_size != sz) {
            return false;
         }

         std::memset(buffers[i], 0, sz);
      }
   }

   //Deallocate it in non sequential order
   for(std::size_t j = 0, max = buffers.size()
      ;j < max
      ;++j){
      std::size_t pos = (j%4)*(buffers.size())/4;
      sm.deallocate(buffers[pos]);
      buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates until there is no more memory
//and after that tries to expand all the buffers to
//avoid the wasted internal fragmentation
template<class SegMngr>
bool test_allocation_expand(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;

   //We will repeat this test for different sized elements and alignments
   for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u) {
      //Allocate buffers with extra memory
      for(size_type i = 0; true; ++i){
         void *ptr = al > SegMngr::MemAlignment
                   ? sm.allocate_aligned(i, al, std::nothrow)
                   : sm.allocate(i, std::nothrow);
         if(!ptr)
            break;
         size_type size = sm.size(ptr);
         std::memset(ptr, 0, size);
         buffers.push_back(ptr);
      }

      //Now try to expand to the double of the size
      for(std::size_t i = 0, max = buffers.size()
         ;i < max
         ;++i){
         typename SegMngr::size_type received_size;
         size_type min_size = size_type(i+1);
         size_type preferred_size = size_type(i*2);
         preferred_size = min_size > preferred_size ? min_size : preferred_size;

         char *reuse = static_cast<char*>(buffers[i]);
         while(sm.template allocation_command<char>
            ( boost::interprocess::expand_fwd | boost::interprocess::nothrow_allocation, min_size
            , received_size = preferred_size, reuse)){
            //Check received size is bigger than minimum
            if(received_size < min_size){
               return false;
            }
            //Now, try to expand further
            min_size       = received_size+1;
            preferred_size = min_size*2;
         }
      }

      //Deallocate it in non sequential order
      for(std::size_t j = 0, max = buffers.size()
         ;j < max
         ;++j){
         std::size_t pos = (j%4)*(buffers.size())/4;
         sm.deallocate(buffers[pos]);
         buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
      }
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates until there is no more memory
//and after that tries to expand all the buffers to
//avoid the wasted internal fragmentation
template<class SegMngr>
bool test_allocation_shrink_and_expand(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;
   std::vector<typename SegMngr::size_type> received_sizes;
   std::vector<bool>        size_reduced;

   //Allocate buffers wand store received sizes
   for(size_type i = 0; true; ++i){
      typename SegMngr::size_type received_size;
      char *reuse = 0;
      void *ptr = sm.template allocation_command<char>
         ( boost::interprocess::allocate_new | boost::interprocess::nothrow_allocation, i, received_size = i*2, reuse);
      if(!ptr){
         ptr = sm.template allocation_command<char>
            ( boost::interprocess::allocate_new | boost::interprocess::nothrow_allocation, 1, received_size = i*2, reuse);
         if(!ptr)
            break;
      }
      buffers.push_back(ptr);
      received_sizes.push_back(received_size);
   }

   //Now shrink to half
   for(std::size_t i = 0, max = buffers.size()
      ; i < max
      ; ++i){
      typename SegMngr::size_type received_size;
      char *reuse = static_cast<char*>(buffers[i]);
      if(sm.template allocation_command<char>
         ( boost::interprocess::shrink_in_place | boost::interprocess::nothrow_allocation, received_sizes[i]
         , received_size = size_type(i), reuse)){
         if(received_size > size_type(received_sizes[i])){
            return false;
         }
         if(received_size < size_type(i)){
            return false;
         }
         size_reduced.push_back(received_size != received_sizes[i]);
      }
   }

   //Now try to expand to the original size
   for(std::size_t i = 0, max = buffers.size()
      ;i < max
      ;++i){
      typename SegMngr::size_type received_size;
      size_type request_size = received_sizes[i];
      char *reuse = static_cast<char*>(buffers[i]);
      if(sm.template allocation_command<char>
         ( boost::interprocess::expand_fwd | boost::interprocess::nothrow_allocation, request_size
         , received_size = request_size, reuse)){
         if(received_size != received_sizes[i]){
            return false;
         }
      }
      else{
         return false;
      }
   }

   //Deallocate it in non sequential order
   for(std::size_t j = 0, max = buffers.size()
      ;j < max
      ;++j){
      std::size_t pos = (j%4)*(buffers.size())/4;
      sm.deallocate(buffers[pos]);
      buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates until there is no more memory
//and after that deallocates the odd buffers to
//make room for expansions. The expansion will probably
//success since the deallocation left room for that.
template<class SegMngr>
bool test_allocation_deallocation_expand(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;

   //Allocate buffers with extra memory
   for(size_type i = 0; true; ++i){
      void *ptr = sm.allocate(i, std::nothrow);
      if(!ptr)
         break;
      size_type size = sm.size(ptr);
      std::memset(ptr, 0, size);
      buffers.push_back(ptr);
   }

   //Now deallocate the half of the blocks
   //so expand maybe can merge new free blocks
   for(std::size_t i = 0, max = buffers.size()
      ;i < max
      ;++i){
      if(i%2){
         sm.deallocate(buffers[i]);
         buffers[i] = 0;
      }
   }

   //Now try to expand to the double of the size
   for(std::size_t i = 0, max = buffers.size()
      ;i < max
      ;++i){
      //
      if(buffers[i]){
         typename SegMngr::size_type received_size;
         size_type min_size = size_type(i+1);
         size_type preferred_size = size_type(i*2);
         preferred_size = min_size > preferred_size ? min_size : preferred_size;

         char *reuse = static_cast<char*>(buffers[i]);
         while(sm.template allocation_command<char>
            ( boost::interprocess::expand_fwd | boost::interprocess::nothrow_allocation, min_size
            , received_size = preferred_size, reuse)){
            //Check received size is bigger than minimum
            if(received_size < min_size){
               return false;
            }
            //Now, try to expand further
            min_size       = received_size+1;
            preferred_size = min_size*2;
         }
      }
   }

   //Now erase null values from the vector
   buffers.erase( std::remove(buffers.begin(), buffers.end(), static_cast<void*>(0))
                , buffers.end());

   //Deallocate it in non sequential order
   for(std::size_t j = 0, max = buffers.size()
      ;j < max
      ;++j){
      std::size_t pos = (j%4)*(buffers.size())/4;
      sm.deallocate(buffers[pos]);
      buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates until there is no more memory
//and after that deallocates all except the last.
//If the allocation algorithm is a bottom-up algorithm
//the last buffer will be in the end of the segment.
//Then the test will start expanding backwards, until
//the buffer fills all the memory
template<class SegMngr>
bool test_allocation_with_reuse(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   //We will repeat this test for different sized elements and alignments
   for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u)
   for(size_type sizeof_object = 1; sizeof_object < 20u; ++sizeof_object){
      std::vector<void*> buffers;

      //Allocate buffers with extra memory
      for(size_type i = 0; true; ++i){
         void *ptr = al > SegMngr::MemAlignment
                   ? sm.allocate_aligned(i*sizeof_object, al, std::nothrow)
                   : sm.allocate(i*sizeof_object, std::nothrow);
         if(!ptr)
            break;
         size_type size = sm.size(ptr);
         std::memset(ptr, 0, size);
         buffers.push_back(ptr);
      }

      //Now deallocate all except the latest
      //Now try to expand to the double of the sizeof_object
      for(std::size_t i = 0, max = buffers.size() - 1
         ;i < max
         ;++i){
         sm.deallocate(buffers[i]);
      }

      //Save the unique buffer and clear vector
      void *ptr = buffers.back();
      buffers.clear();

      //Now allocate with reuse
      typename SegMngr::size_type received_size = 0;
      for(size_type i = 0; true; ++i){
         size_type min_size = (received_size + 1);
         size_type prf_size = (received_size + (i+1)*2);
         void *reuse = ptr;
         void *ret = sm.allocation_command
            ( boost::interprocess::expand_bwd | boost::interprocess::nothrow_allocation, min_size
            , received_size = prf_size, reuse, sizeof_object, al);
         if(!ret)
            break;
         if(!is_aligned(ret, al))
            return false;
         //If we have memory, this must be a buffer reuse
         if(!reuse)
            return 1;
         if(received_size < min_size)
            return 1;
         ptr = ret;
      }
      //There is only a single block so deallocate it
      sm.deallocate(ptr);

      if(!sm.all_memory_deallocated() || !sm.check_sanity())
         return false;
   }
   return true;
}


//This test allocates memory with different alignments
//and checks returned memory is aligned.
template<class SegMngr>
bool test_aligned_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   //Allocate aligned buffers in a loop
   //and then deallocate it
   bool continue_loop = true;
   for(size_type i = 1; continue_loop; i <<= 1){
      for(size_type j = 1; true; j <<= 1){
         void *ptr = sm.allocate_aligned(i-1, j, std::nothrow);
         if(!ptr){
            if(j == 1)
               continue_loop = false;
            break;
         }

         if(!is_aligned(ptr, j))
            return false;
         std::memset(ptr, 0xFF, i - 1);
         sm.deallocate(ptr);
         if(!sm.all_memory_deallocated() || !sm.check_sanity()){
            return false;
         }
      }
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

template<class SegMngr>
bool test_overaligned_large_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   const size_type alignment = SegMngr::MemAlignment * 2u;
   const typename SegMngr::size_type free_memory = sm.get_free_memory();
   const size_type nbytes = static_cast<size_type>(free_memory / 6u * 5u);
   void *ptr = sm.allocate_aligned(nbytes, alignment, std::nothrow);
   if(!ptr)
      return false;
   if(!is_aligned(ptr, alignment))
      return false;
   std::memset(ptr, 0xFF, nbytes);
   sm.deallocate(ptr);
   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test calls allocation_command with an alignment bigger than
//the alignment of the algorithm and checks the received size,
//the alignment and the reuse pointer
template<class SegMngr>
bool test_overaligned_allocation_command(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   const size_type alignment = SegMngr::MemAlignment * 4u;
   const size_type sizeof_object = 8u;

   //New allocation: the received size must be the size of the block
   {
      size_type received_size = 100u;
      void *reuse = 0;
      void *ret = sm.allocation_command
         ( boost::interprocess::allocate_new | boost::interprocess::nothrow_allocation, 1u
         , received_size, reuse, sizeof_object, alignment);
      if(!ret || !is_aligned(ret, alignment))
         return false;
      if(received_size < 1u || sm.size(ret) < received_size*sizeof_object)
         return false;
      std::memset(ret, 0xFF, received_size*sizeof_object);
      sm.deallocate(ret);
      if(!sm.all_memory_deallocated() || !sm.check_sanity())
         return false;
   }

   //A failed forward expansion followed by a new allocation must set the
   //reuse pointer to null, as the returned buffer is not an expansion
   {
      void *first  = sm.allocate(16u);
      void *second = sm.allocate(16u);
      size_type received_size = 100u;
      void *reuse = first;
      void *ret = sm.allocation_command
         ( boost::interprocess::allocate_new | boost::interprocess::expand_fwd | boost::interprocess::nothrow_allocation
         , 50u, received_size, reuse, sizeof_object, alignment);
      if(!ret || !is_aligned(ret, alignment))
         return false;
      if(ret != first && reuse != 0)
         return false;
      if(received_size < 50u || sm.size(ret) < received_size*sizeof_object)
         return false;
      std::memset(ret, 0xFF, received_size*sizeof_object);
      if(ret != first)
         sm.deallocate(ret);
      sm.deallocate(first);
      sm.deallocate(second);
      if(!sm.all_memory_deallocated() || !sm.check_sanity())
         return false;
   }
   return true;
}

template<class SegMngr>
bool test_large_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   const typename SegMngr::size_type free_memory = sm.get_free_memory();
   const size_type nbytes = static_cast<size_type>(free_memory / 6u * 5u);
   void *ptr = sm.allocate(nbytes, std::nothrow);
   if(!ptr)
      return false;
   std::memset(ptr, 0xFF, nbytes);
   sm.deallocate(ptr);
   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates memory with different alignments
//and checks returned memory is aligned.
template<class SegMngr>
bool test_continuous_aligned_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;
   //Allocate aligned buffers in a loop
   //and then deallocate it
   bool continue_loop = true;
   for(unsigned i = 1; continue_loop && i; i <<= 1){
      for(size_type j = 1; j; j <<= 1){
         for(bool any_allocated = false; 1;){
            void *ptr = sm.allocate_aligned(i-1, j, std::nothrow);
            buffers.push_back(ptr);
            if(!ptr){
               if(j == 1 && !any_allocated){
                  continue_loop = false;
               }
               break;
            }
            else{
               any_allocated = true;
            }

            if(!is_aligned(ptr, j))
               return false;
         }
         //Deallocate all
         for(std::size_t k = buffers.size(); k--;){
            sm.deallocate(buffers[k]);
         }
         buffers.clear();
         if(!sm.all_memory_deallocated() && sm.check_sanity())
            return false;
         if(!continue_loop)
            break;
      }
   }

   return sm.all_memory_deallocated() && sm.check_sanity();
}

//This test allocates memory, writes it with a non-zero value and
//tests zero_free_memory initializes to zero for the next allocation
template<class SegMngr>
bool test_clear_free_memory(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;

   //Allocate memory
   for(size_type i = 0; true; ++i){
      void *ptr = sm.allocate(i, std::nothrow);
      if(!ptr)
         break;
      size_type size = sm.size(ptr);
      std::memset(ptr, 1, size);
      buffers.push_back(ptr);
   }

   //Mark it
   for(std::size_t i = 0, max = buffers.size(); i < max; ++i){
      std::memset(buffers[i], 1, i);
   }

   //Deallocate all
   for(std::size_t j = buffers.size()
      ;j--
      ;){
      sm.deallocate(buffers[j]);
   }
   buffers.clear();

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   //Now clear all free memory
   sm.zero_free_memory();

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   //Now test all allocated memory is zero
   //Allocate memory
   const char *first_addr = 0;
   for(size_type i = 0; true; ++i){
      void *ptr = sm.allocate(i, std::nothrow);
      if(!ptr)
         break;
      if(i == 0){
         first_addr = (char*)ptr;
      }
      size_type memsize = sm.size(ptr);
      buffers.push_back(ptr);

      for(size_type j = 0; j < memsize; ++j){
         if(static_cast<char*>((char*)ptr)[j]){
            std::cout << "Zero memory test failed. in buffer " << i
                      << " byte " << j << " first address " << (const void*) first_addr
                      << " offset " << ((const char*)ptr+j) - (const char*)first_addr
                      << " memsize: " << memsize << std::endl;
            return false;
         }
      }
   }

   //Deallocate all
   for(std::size_t j = buffers.size()
      ;j--
      ;){
      sm.deallocate(buffers[j]);
   }
   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   return true;
}


//This test grows the segment with a size that is too small
//to create a new block and checks the segment is still valid
template<class SegMngr>
bool test_small_grow(SegMngr &sm)
{
   const typename SegMngr::size_type original_size = sm.get_size();

   //Make space for the small grow inside the original segment
   sm.shrink_to_fit();
   if(!sm.check_sanity() || !sm.all_memory_deallocated())
      return false;
   const typename SegMngr::size_type shrunk_size = sm.get_size();
   if(original_size - shrunk_size < 2*SegMngr::MemAlignment)
      return false;

   //Grow with less bytes than a block
   //and check that the result is true only if the size has changed
   const bool grown = sm.grow(SegMngr::MemAlignment);
   if(grown != (sm.get_size() != shrunk_size))
      return false;
   if(!sm.check_sanity() || !sm.all_memory_deallocated())
      return false;
   if(sm.get_size() > shrunk_size + SegMngr::MemAlignment)
      return false;

   //Allocate and deallocate all the memory
   {
      std::vector<void*> buffers;
      for(;;){
         void *ptr = sm.allocate(16u, std::nothrow);
         if(!ptr)
            break;
         std::memset(ptr, 0, sm.size(ptr));
         buffers.push_back(ptr);
      }
      for(std::size_t i = 0; i != buffers.size(); ++i){
         sm.deallocate(buffers[i]);
      }
      if(!sm.check_sanity() || !sm.all_memory_deallocated())
         return false;
   }

   //Shrink and grow again to the original size. A segment
   //with the minimum size must support shrink_to_fit
   sm.shrink_to_fit();
   if(!sm.check_sanity() || !sm.all_memory_deallocated())
      return false;
   sm.shrink_to_fit();
   if(!sm.check_sanity() || !sm.all_memory_deallocated())
      return false;
   if(sm.get_size() > shrunk_size + SegMngr::MemAlignment)
      return false;
   //A growth that overflows the size must fail and change nothing
   {
      typedef typename SegMngr::size_type size_type;
      const size_type old_size = sm.get_size();
      if(sm.grow(size_type(-1)) || sm.grow(size_type(size_type(-1) - old_size + 1u)))
         return false;
      if(sm.get_size() != old_size || !sm.check_sanity())
         return false;
   }
   if(!sm.grow(original_size - sm.get_size()))
      return false;
   if(!sm.check_sanity() || !sm.all_memory_deallocated())
      return false;
   return sm.get_size() == original_size;
}

template<std::size_t N>
struct sized_object
{
   char m_data[N];
};

//Backwards expansion with objects whose size is not a multiple of the alignment
template<class T, class SegMngr>
bool test_expand_bwd_object_size(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   for(size_type prev = 1; prev < 64u; prev += 3u){
      for(size_type n = 1; n < 16u; ++n){
         void *a = sm.allocate(prev*8u, std::nothrow);
         T *b = static_cast<T*>(sm.allocate(size_type(n*sizeof(T)), std::nothrow));
         void *c = sm.allocate(64u, std::nothrow);
         if(!a || !b || !c)
            return false;
         sm.deallocate(a);
         T *reuse = b;
         size_type received_size = size_type(n + prev*8u/sizeof(T) + 1u);
         T *ret = sm.template allocation_command<T>
            ( boost::interprocess::expand_bwd | boost::interprocess::nothrow_allocation
            , size_type(n + 1u), received_size, reuse);
         if(ret){
            if(received_size < n + 1u)
               return false;
            sm.deallocate(ret);
         }
         else{
            sm.deallocate(b);
         }
         sm.deallocate(c);
         if(!sm.all_memory_deallocated() || !sm.check_sanity())
            return false;
      }
   }
   return true;
}

template<class SegMngr>
bool test_expand_bwd_object_sizes(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   const size_type q = SegMngr::MemAlignment/4u;
   return test_expand_bwd_object_size<sized_object<q*1u> >(sm)
       && test_expand_bwd_object_size<sized_object<q*3u> >(sm)
       && test_expand_bwd_object_size<sized_object<q*5u> >(sm)
       && test_expand_bwd_object_size<sized_object<q*7u> >(sm);
}

//Sizes that overflow the rounding to units must fail
template<class SegMngr>
bool test_huge_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   const size_type huge_sizes[] = { size_type(-1), size_type(-1) - 1u, size_type(-1) - SegMngr::MemAlignment };
   for(size_type i = 0; i != sizeof(huge_sizes)/sizeof(huge_sizes[0]); ++i){
      if(sm.allocate(huge_sizes[i], std::nothrow))
         return false;
      if(sm.allocate_aligned(huge_sizes[i], SegMngr::MemAlignment*2u, std::nothrow))
         return false;
   }
   return sm.all_memory_deallocated() && sm.check_sanity();
}

//allocate_many with sizes that overflow the rounding to units must fail
template<class SegMngr>
bool test_huge_allocate_many(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   typename SegMngr::multiallocation_chain chain;
   const size_type al = SegMngr::MemAlignment;
   const size_type huge_sizes[] = { size_type(-1), size_type(-1) - 1u, size_type(-1) - al };
   for(size_type i = 0; i != sizeof(huge_sizes)/sizeof(huge_sizes[0]); ++i){
      //All the buffers have the same size
      sm.allocate_many(std::nothrow, huge_sizes[i], 2u, al, chain);
      if(!chain.empty())
         return false;
      //Each buffer has a different size
      const size_type sizes[] = { 1u, huge_sizes[i] };
      sm.allocate_many(std::nothrow, sizes, 2u, 1u, al, chain);
      if(!chain.empty())
         return false;
   }
   //The total size overflows
   sm.allocate_many(std::nothrow, 1u, size_type(-1)/2u + 2u, al, chain);
   return chain.empty() && sm.all_memory_deallocated() && sm.check_sanity();
}

//Over-aligned elements must be taken from one block if there is a big enough free block
template<class SegMngr>
bool test_allocate_many_overaligned_block(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   typedef typename SegMngr::multiallocation_chain multiallocation_chain;
   const size_type free_memory = sm.get_free_memory();
   const size_type NumElements = 10u;

   for(size_type al = SegMngr::MemAlignment*2u; al <= SegMngr::MemAlignment*8u; al *= 2u){
      multiallocation_chain chain;
      sm.allocate_many(std::nothrow, al, NumElements, al, chain);
      if(chain.size() != NumElements)
         return false;
      char *ptrs[NumElements];
      for(size_type i = 0; i != NumElements; ++i){
         ptrs[i] = static_cast<char*>(dtl::to_raw_pointer(chain.pop_front()));
         if(!is_aligned(ptrs[i], al) || sm.size(ptrs[i]) < al)
            return false;
         //All the distances are equal. The first alignment can need 3*al, as blocks have a minimum size
         if(i && (ptrs[i] - ptrs[i-1u] != ptrs[1] - ptrs[0] || ptrs[i] <= ptrs[i-1u] || ptrs[i] > ptrs[i-1u] + 3u*al))
            return false;
         std::memset(ptrs[i], static_cast<int>(i), al);
      }
      if(!sm.check_sanity())
         return false;
      for(size_type i = 0; i != NumElements; ++i){
         if(ptrs[i][0] != static_cast<char>(i) || ptrs[i][al-1u] != static_cast<char>(i))
            return false;
         sm.deallocate(ptrs[i]);
      }
      if(free_memory != sm.get_free_memory() || !sm.all_memory_deallocated() || !sm.check_sanity())
         return false;
   }
   return true;
}

//If allocate_many fails, the chain of the caller must not change
template<class SegMngr>
bool test_allocate_many_failure(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   typename SegMngr::multiallocation_chain chain;
   const size_type al = SegMngr::MemAlignment;
   sm.allocate_many(std::nothrow, 16u, 3u, al, chain);
   if(chain.size() != 3u)
      return false;
   const size_type free_memory = sm.get_free_memory();

   //The first buffer can be allocated, but not all of them
   const size_type big_size = sm.get_size()/3u;
   sm.allocate_many(std::nothrow, big_size, 5u, al, chain);
   if(chain.size() != 3u || sm.get_free_memory() != free_memory)
      return false;
   const size_type sizes[] = { 16u, big_size, big_size, big_size, big_size };
   sm.allocate_many(std::nothrow, sizes, 5u, 1u, al, chain);
   if(chain.size() != 3u || sm.get_free_memory() != free_memory)
      return false;

   //The new buffers are added to the chain
   sm.allocate_many(std::nothrow, 16u, 2u, al, chain);
   if(chain.size() != 5u)
      return false;
   sm.deallocate_many(chain);
   return chain.empty() && sm.all_memory_deallocated() && sm.check_sanity();
}

//This test uses tests grow and shrink_to_fit functions
template<class SegMngr>
bool test_grow_shrink_to_fit(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   std::vector<void*> buffers;

   typename SegMngr::size_type original_size = sm.get_size();
   typename SegMngr::size_type original_free = sm.get_free_memory();

   sm.shrink_to_fit();

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   typename SegMngr::size_type shrunk_size          = sm.get_size();
   typename SegMngr::size_type shrunk_free_memory   = sm.get_free_memory();
   //The minimum size can be bigger because it is valid for any alignment of the segment
   if(shrunk_size > sm.get_min_size())
      return false;

   sm.grow(original_size - shrunk_size);

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   if(original_size != sm.get_size())
      return false;
   if(original_free != sm.get_free_memory())
      return false;

   //Allocate memory
   for(size_type i = 0; true; ++i){
      void *ptr = sm.allocate(i, std::nothrow);
      if(!ptr)
         break;
      size_type size = sm.size(ptr);
      std::memset(ptr, 0, size);
      buffers.push_back(ptr);
   }

   //Now deallocate the half of the blocks
   //so expand maybe can merge new free blocks
   for(std::size_t i = 0, max = buffers.size()
      ;i < max
      ;++i){
      if(i%2){
         sm.deallocate(buffers[i]);
         buffers[i] = 0;
      }
   }

   //Deallocate the rest of the blocks

   //Deallocate it in non sequential order
   for(std::size_t j = 0, max = buffers.size()
      ;j < max
      ;++j){
      std::size_t pos = (j%5)*(buffers.size())/4;
      if(pos == buffers.size())
         --pos;
      sm.deallocate(buffers[pos]);
      buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
      typename SegMngr::size_type old_free = sm.get_free_memory();
      sm.shrink_to_fit();
      if(!sm.check_sanity())   return false;
      if(original_size < sm.get_size())    return false;
      if(old_free < sm.get_free_memory())  return false;

      sm.grow(original_size - sm.get_size());

      if(!sm.check_sanity())   return false;
      if(original_size != sm.get_size())         return false;
      if(old_free      != sm.get_free_memory())  return false;
   }

   //Now shrink it to the maximum
   sm.shrink_to_fit();

   if(sm.get_size() != shrunk_size)
      return false;

   if(shrunk_free_memory != sm.get_free_memory())
      return false;

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;

   sm.grow(original_size - shrunk_size);

   if(original_size != sm.get_size())
      return false;
   if(original_free != sm.get_free_memory())
      return false;

   if(!sm.all_memory_deallocated() && sm.check_sanity())
      return false;
   return true;
}

//This test allocates multiple values until there is no more memory
//and after that deallocates all in the inverse order
template<class SegMngr>
bool test_many_equal_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   for( deallocation_type t = DirectDeallocation
      ; t != EndDeallocationType
      ; t = (deallocation_type)((int)t + 1)){
      typename SegMngr::size_type free_memory = sm.get_free_memory();

      std::vector<void*> buffers2;

      //Allocate buffers with extra memory
      for(size_type i = 0; true; ++i){
         void *ptr = sm.allocate(i, std::nothrow);
         if(!ptr)
            break;
       size_type size = sm.size(ptr);
         std::memset(ptr, 0, size);
         if(!sm.check_sanity())
            return false;
         buffers2.push_back(ptr);
      }

      //Now deallocate the half of the blocks
      //so expand maybe can merge new free blocks
      for(std::size_t i = 0, max = buffers2.size()
         ;i < max
         ;++i){
         if(i%2){
            sm.deallocate(buffers2[i]);
            buffers2[i] = 0;
         }
      }

      if(!sm.check_sanity())
         return false;

      typedef typename SegMngr::multiallocation_chain multiallocation_chain;
      for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u) {
         std::vector<void*> buffers;
         for(size_type i = 0; true; ++i){
            multiallocation_chain chain;
            sm.allocate_many(std::nothrow, i+1, (i+1)*2, al, chain);
            if(chain.empty())
               break;

            typename multiallocation_chain::size_type n = chain.size();
            while(!chain.empty()){
               void *ptr = dtl::to_raw_pointer(chain.pop_front());
               if(!is_aligned(ptr, al))
                  return false;
               buffers.push_back(ptr);
            }
            if(n != size_type((i+1)*2))
               return false;
         }

         if(!sm.check_sanity())
            return false;

         switch(t){
            case DirectDeallocation:
            {
               for(std::size_t j = 0, max = buffers.size()
                  ;j < max
                  ;++j){
                  sm.deallocate(buffers[j]);
               }
            }
            break;
            case InverseDeallocation:
            {
               for(std::size_t j = buffers.size()
                  ;j--
                  ;){
                  sm.deallocate(buffers[j]);
               }
            }
            break;
            case MixedDeallocation:
            {
               for(std::size_t j = 0, max = buffers.size()
                  ;j < max
                  ;++j){
                  std::size_t pos = (j%4)*(buffers.size())/4;
                  sm.deallocate(buffers[pos]);
                  buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
               }
            }
            break;
            default:
            break;
         }

         //Deallocate the rest of the blocks

         //Deallocate it in non sequential order
         for(std::size_t j = 0, max = buffers2.size()
            ;j < max
            ;++j){
            std::size_t pos = (j%4)*(buffers2.size())/4;
            sm.deallocate(buffers2[pos]);
            buffers2.erase(buffers2.begin()+std::ptrdiff_t(pos));
         }

         bool ok = free_memory == sm.get_free_memory() &&
                  sm.all_memory_deallocated() && sm.check_sanity();
         if(!ok)  return ok;
      }
   }
   return true;
}

//This test allocates multiple values until there is no more memory
//and after that deallocates all in the inverse order
template<class SegMngr>
bool test_many_different_allocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   typedef typename SegMngr::multiallocation_chain multiallocation_chain;
   const size_type ArraySize = 22;
   typename SegMngr::size_type requested_sizes[ArraySize];
   for(size_type i = 0; i < ArraySize; ++i){
      requested_sizes[i] = 4*i;
   }

   for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u)
   for( deallocation_type t = DirectDeallocation
      ; t != EndDeallocationType
      ; t = (deallocation_type)((int)t + 1)){
      typename SegMngr::size_type free_memory = sm.get_free_memory();

      std::vector<void*> buffers2;

      //Allocate buffers with extra memory
      for(size_type i = 0; true; ++i){
         void *ptr = al > SegMngr::MemAlignment
                   ? sm.allocate_aligned(i, al, std::nothrow)
                   : sm.allocate(i, std::nothrow);
         if(!ptr)
            break;
       size_type size = sm.size(ptr);
         std::memset(ptr, 0, size);
         buffers2.push_back(ptr);
      }

      //Now deallocate the half of the blocks
      //so expand maybe can merge new free blocks
      for(std::size_t i = 0, max = buffers2.size()
         ;i < max
         ;++i){
         if(i%2){
            sm.deallocate(buffers2[i]);
            buffers2[i] = 0;
         }
      }

      std::vector<void*> buffers;
      while(true){
         multiallocation_chain chain;
         sm.allocate_many(std::nothrow, requested_sizes, ArraySize, 1, al, chain);
         if(chain.empty())
            break;
         typename multiallocation_chain::size_type n = chain.size();
         while(!chain.empty()){
            void *ptr = dtl::to_raw_pointer(chain.pop_front());
            if(!is_aligned(ptr, al))
               return false;
            buffers.push_back(ptr);
         }
         if(n != ArraySize)
            return false;
      }

      switch(t){
         case DirectDeallocation:
         {
            for(std::size_t j = 0, max = buffers.size()
               ;j < max
               ;++j){
               sm.deallocate(buffers[j]);
            }
         }
         break;
         case InverseDeallocation:
         {
            for(std::size_t j = buffers.size()
               ;j--
               ;){
               sm.deallocate(buffers[j]);
            }
         }
         break;
         case MixedDeallocation:
         {
            for(std::size_t j = 0, max = buffers.size()
               ;j < max
               ;++j){
               std::size_t pos = (j%4)*(buffers.size())/4;
               sm.deallocate(buffers[pos]);
               buffers.erase(buffers.begin()+std::ptrdiff_t(pos));
            }
         }
         break;
         default:
         break;
      }

      //Deallocate the rest of the blocks

      //Deallocate it in non sequential order
      for(std::size_t j = 0, max = buffers2.size()
         ;j < max
         ;++j){
         std::size_t pos = (j%4)*(buffers2.size())/4;
         sm.deallocate(buffers2[pos]);
         buffers2.erase(buffers2.begin()+std::ptrdiff_t(pos));
      }

      bool ok = free_memory == sm.get_free_memory() &&
               sm.all_memory_deallocated() && sm.check_sanity();
      if(!ok)  return ok;
   }
   return true;
}

//This test allocates multiple values until there is no more memory
//and after that deallocates all in the inverse order
template<class SegMngr>
bool test_many_deallocation(SegMngr &sm)
{
   typedef typename SegMngr::size_type size_type;
   typedef typename SegMngr::multiallocation_chain multiallocation_chain;
   const size_type ArraySize = 11;
   boost::container::vector<multiallocation_chain> buffers;
   typename SegMngr::size_type requested_sizes[ArraySize];
   for(size_type i = 0; i < ArraySize; ++i){
      requested_sizes[i] = 4*i;
   }
   typename SegMngr::size_type free_memory = sm.get_free_memory();

   for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u)
   {
      while(true){
         multiallocation_chain chain;
         sm.allocate_many(std::nothrow, requested_sizes, ArraySize, 1, al, chain);
         if(chain.empty())
            break;
         buffers.push_back(boost::move(chain));
      }
      for(std::size_t i = 0, max = buffers.size(); i != max; ++i){
         sm.deallocate_many(buffers[i]);
      }
      buffers.clear();
      bool ok = free_memory == sm.get_free_memory() &&
               sm.all_memory_deallocated() && sm.check_sanity();
      if(!ok)  return ok;
   }

   for(size_type al = 1; al <= SegMngr::MemAlignment*32u; al *= 2u)
   {
      for(size_type i = 0; true; ++i){
         multiallocation_chain chain;
         sm.allocate_many(std::nothrow, i*4, ArraySize, al, chain);
         if(chain.empty())
            break;
         buffers.push_back(boost::move(chain));
      }
      for(std::size_t i = 0, max = buffers.size(); i != max; ++i){
         sm.deallocate_many(buffers[i]);
      }
      buffers.clear();

      bool ok = free_memory == sm.get_free_memory() &&
               sm.all_memory_deallocated() && sm.check_sanity();
      if(!ok)  return ok;
   }

   return true;
}

template<class SegMngr>
bool test_many_different_allocation_sizeof_element(SegMngr &sm)
{
   typedef typename SegMngr::multiallocation_chain multiallocation_chain;
   typedef typename SegMngr::size_type size_type;
   const size_type ArraySize = 10;
   size_type requested_sizes[ArraySize];
   for(size_type i = 0; i < ArraySize; ++i){
      requested_sizes[i] = i + 1u;
   }
   const size_type free_memory = sm.get_free_memory();

   for(size_type sizeof_element = 1; sizeof_element <= SegMngr::MemAlignment*2u; sizeof_element *= 2u)
   for(size_type al = 1; al <= SegMngr::MemAlignment*2u; al *= 2u)
   {
      multiallocation_chain chain;
      sm.allocate_many(std::nothrow, requested_sizes, ArraySize, sizeof_element, al, chain);
      if(chain.size() != ArraySize)
         return false;

      //Check the size and the alignment of each element
      for(size_type i = 0; i < ArraySize; ++i){
         void *const ptr = dtl::to_raw_pointer(chain.pop_front());
         const size_type bytes = requested_sizes[i]*sizeof_element;
         if(sm.size(ptr) < bytes)
            return false;
         if(i == 0 && !is_aligned(ptr, al))
            return false;
         std::memset(ptr, 0, bytes);
         sm.deallocate(ptr);
      }

      if(!(free_memory == sm.get_free_memory() &&
           sm.all_memory_deallocated() && sm.check_sanity()))
         return false;
   }
   return true;
}


//This function calls all tests
template<class SegMngr>
bool test_all_allocation(SegMngr &sm)
{
   std::cout << "Starting test_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocation(sm)){
      std::cout << "test_allocation_direct_deallocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_many_equal_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_many_equal_allocation(sm)){
      std::cout << "test_many_equal_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_many_different_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_many_different_allocation(sm)){
      std::cout << "test_many_different_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   if(!test_many_deallocation(sm)){
      std::cout << "test_many_deallocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_many_different_allocation_sizeof_element. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_many_different_allocation_sizeof_element(sm)){
      std::cout << "test_many_different_allocation_sizeof_element failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocation_shrink. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocation_shrink(sm)){
      std::cout << "test_allocation_shrink failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   if(!test_allocation_shrink_and_expand(sm)){
      std::cout << "test_allocation_shrink_and_expand failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocation_expand. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocation_expand(sm)){
      std::cout << "test_allocation_expand failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocation_deallocation_expand. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocation_deallocation_expand(sm)){
      std::cout << "test_allocation_deallocation_expand failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_aligned_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_aligned_allocation(sm)){
      std::cout << "test_aligned_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_large_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_large_allocation(sm)){
      std::cout << "test_large_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_overaligned_large_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_overaligned_large_allocation(sm)){
      std::cout << "test_overaligned_large_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_overaligned_allocation_command. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_overaligned_allocation_command(sm)){
      std::cout << "test_overaligned_allocation_command failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_continuous_aligned_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_continuous_aligned_allocation(sm)){
      std::cout << "test_continuous_aligned_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocation_with_reuse. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocation_with_reuse(sm)){
      std::cout << "test_allocation_with_reuse failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_clear_free_memory. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_clear_free_memory(sm)){
      std::cout << "test_clear_free_memory failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_grow_shrink_to_fit. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_grow_shrink_to_fit(sm)){
      std::cout << "test_grow_shrink_to_fit failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_small_grow. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_small_grow(sm)){
      std::cout << "test_small_grow failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_expand_bwd_object_sizes. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_expand_bwd_object_sizes(sm)){
      std::cout << "test_expand_bwd_object_sizes failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_huge_allocation. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_huge_allocation(sm)){
      std::cout << "test_huge_allocation failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_huge_allocate_many. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_huge_allocate_many(sm)){
      std::cout << "test_huge_allocate_many failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocate_many_failure. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocate_many_failure(sm)){
      std::cout << "test_allocate_many_failure failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   std::cout << "Starting test_allocate_many_overaligned_block. Class: "
             << typeid(sm).name() << std::endl;

   if(!test_allocate_many_overaligned_block(sm)){
      std::cout << "test_allocate_many_overaligned_block failed. Class: "
                << typeid(sm).name() << std::endl;
      return false;
   }

   return true;
}

}}}   //namespace boost { namespace interprocess { namespace test {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //BOOST_INTERPROCESS_TEST_MEMORY_ALGORITHM_TEST_TEMPLATE_HEADER

