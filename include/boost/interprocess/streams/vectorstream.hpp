//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////
//
// This file comes from SGI's sstream file. Modified by Ion Gaztanaga 2005-2012.
// Changed internal SGI string to a generic, templatized vector. Added efficient
// internal buffer get/set/swap functions, so that we can obtain/establish the
// internal buffer without any reallocation or copy. Kill those temporaries!
///////////////////////////////////////////////////////////////////////////////
/*
 * Copyright (c) 1998
 * Silicon Graphics Computer Systems, Inc.
 *
 * Permission to use, copy, modify, distribute and sell this software
 * and its documentation for any purpose is hereby granted without fee,
 * provided that the above copyright notice appear in all copies and
 * that both that copyright notice and this permission notice appear
 * in supporting documentation.  Silicon Graphics makes no
 * representations about the suitability of this software for any
 * purpose.  It is provided "as is" without express or implied warranty.
 */

//!\file
//!This file defines basic_vectorbuf, basic_ivectorstream,
//!basic_ovectorstream, and basic_vectorstreamclasses.  These classes
//!represent streamsbufs and streams whose sources or destinations are
//!STL-like vectors that can be swapped with external vectors to avoid
//!unnecessary allocations/copies.

#ifndef BOOST_INTERPROCESS_VECTORSTREAM_HPP
#define BOOST_INTERPROCESS_VECTORSTREAM_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>

#include <istream>
#include <ostream>
#include <climits>   // INT_MAX
#include <limits>    // std::numeric_limits
#include <cstddef>   // ptrdiff_t
#include <boost/interprocess/interprocess_fwd.hpp>
#include <boost/interprocess/detail/type_traits.hpp>
#include <boost/interprocess/detail/mpl.hpp>
#include <boost/interprocess/detail/stream_move.hpp>
#if !defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
#include <locale>    // std::locale in swap()
#endif
#include <boost/move/utility_core.hpp>
#include <boost/move/adl_move_swap.hpp>
#include <boost/move/detail/type_traits.hpp>   //is_enum
#include <boost/intrusive/detail/minimal_pair_header.hpp>   //std::pair
#include <boost/container/container_fwd.hpp>
#include <boost/assert.hpp>
#if BOOST_CXX_VERSION >= 202002L
#include <version>
#endif

//vector() && (move out of the stream) needs rvalue reference qualifiers
#if !defined(BOOST_NO_CXX11_RVALUE_REFERENCES) && !defined(BOOST_NO_CXX11_REF_QUALIFIERS)
#  define BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS
#endif

namespace boost {  namespace interprocess {

#if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
namespace dtl {

//Makes the size of the vector n. When the vector supports it, the new
//characters are not initialized: basic_vectorbuf never reads characters
//after the high water mark before writing them.
template<class CharVector>
struct vectorbuf_resize
{
   static void resize(CharVector &v, std::size_t n)
   {  v.resize(n);   }
};

template<class T, class A, class O>
struct vectorbuf_resize< boost::container::vector<T, A, O> >
{
   static void resize(boost::container::vector<T, A, O> &v, std::size_t n)
   {  v.resize(n, boost::container::default_init);   }
};

template<class C, class Tr, class A, class O>
struct vectorbuf_resize< boost::container::basic_string<C, Tr, A, O> >
{
   static void resize(boost::container::basic_string<C, Tr, A, O> &v, std::size_t n)
   {  v.resize(n, boost::container::default_init);   }
};

#if defined(__cpp_lib_string_resize_and_overwrite)

struct vectorbuf_keep_size
{
   template<class Ptr, class Size>
   Size operator()(Ptr, Size n) const
   {  return n;   }
};

template<class C, class Tr, class A>
struct vectorbuf_resize< std::basic_string<C, Tr, A> >
{
   static void resize(std::basic_string<C, Tr, A> &v, std::size_t n)
   {  v.resize_and_overwrite(n, vectorbuf_keep_size());   }
};

#endif   //#if defined(__cpp_lib_string_resize_and_overwrite)

//Removes the VectorParameter constructors for enumerations. In some standard
//libraries (for example MSVC 2015 and older) the openmode constants have an
//enumeration type and openmode is int: the constructor template is then a
//better match for std::ios_base::out than the constructor with openmode.
template<class T>
struct vectorbuf_param
   : enable_if_c< !::boost::move_detail::is_enum<T>::value >
{};

#if defined(BOOST_NO_CXX11_RVALUE_REFERENCES)

//C++03: moves the storage of v to the returned vector and leaves v empty.
//The characters are not copied. Types with Boost.Move emulation are move
//constructed, other types (standard containers) are swapped with an empty
//vector.
template<class CharVector, bool MoveEmulation>
struct vectorbuf_extract
{
   BOOST_MOVE_FORCEINLINE static CharVector extract(CharVector &v)
   {
      CharVector ret(boost::move(v));
      //The state of a moved-from vector is not specified
      v.clear();
      return BOOST_MOVE_RET(CharVector, ret);
   }
};

template<class CharVector>
struct vectorbuf_extract<CharVector, false>
{
   BOOST_MOVE_FORCEINLINE static CharVector extract(CharVector &v)
   {
      //The same allocator: swap exchanges the storage
      CharVector ret(v.get_allocator());
      ret.swap(v);
      return ret;
   }
};

#endif   //#if defined(BOOST_NO_CXX11_RVALUE_REFERENCES)

}  //namespace dtl {
#endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

//!A streambuf class that controls the transmission of elements to and from
//!a basic_ivectorstream, basic_ovectorstream or basic_vectorstream.
//!It holds a character vector specified by CharVector template parameter
//!as its formatting buffer. The vector must have contiguous storage, like
//!std::vector, boost::interprocess::vector or boost::interprocess::basic_string
template <class CharVector, class CharTraits>
class basic_vectorbuf
   : public std::basic_streambuf<typename CharVector::value_type, CharTraits>
{
   public:
   typedef CharVector                        vector_type;
   typedef typename CharVector::value_type   char_type;
   typedef typename CharTraits::int_type     int_type;
   typedef typename CharTraits::pos_type     pos_type;
   typedef typename CharTraits::off_type     off_type;
   typedef CharTraits                        traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef std::basic_streambuf<char_type, traits_type> base_t;
   BOOST_INTERPROCESS_STATIC_ASSERT_MSG
      ((dtl::is_same<char_type, typename CharTraits::char_type>::value)
      , "CharTraits::char_type must be the character type of the vector");

   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_vectorbuf)
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor. Throws if vector_type default
   //!constructor throws.
   explicit basic_vectorbuf(std::ios_base::openmode mode
                              = std::ios_base::in | std::ios_base::out)
      :  base_t(), m_mode(mode)
   {  this->initialize_pointers();   }

   //!Constructor. Throws if
   //!vector_type(const VectorParameter &param) throws.
   template<class VectorParameter>
   explicit basic_vectorbuf(const VectorParameter &param,
                            std::ios_base::openmode mode
                                 = std::ios_base::in | std::ios_base::out
                            BOOST_MOVE_DOCIGN(BOOST_MOVE_I typename dtl::vectorbuf_param<VectorParameter>::type * = 0))
      :  base_t(), m_mode(mode), m_vect(param)
   {  this->initialize_pointers();   }

   //!Move constructor. Takes the vector, the mode, the positions and the
   //!locale of other. other has an empty vector after the call. Throws if
   //!the copy constructor of the vector's allocator throws.
   basic_vectorbuf(BOOST_RV_REF(basic_vectorbuf) other)
      :  base_t(), m_mode(static_cast<basic_vectorbuf&>(other).m_mode)
      ,  m_vect(static_cast<basic_vectorbuf&>(other).m_vect.get_allocator())
      ,  mp_high_water(0)
   {
      this->initialize_pointers();
      this->swap(other);
   }

   //!Move assignment. Takes the vector, the mode, the positions and the
   //!locale of other. other has an empty vector after the call. Throws if
   //!the copy constructor of the vector's allocator throws.
   basic_vectorbuf &operator=(BOOST_RV_REF(basic_vectorbuf) other)
   {
      basic_vectorbuf tmp(boost::move(other));
      this->swap(tmp);
      return *this;
   }

   //!Swaps the vector, the mode, the positions and the locale with other.
   //!Does not throw.
   void swap(basic_vectorbuf &other)
   {
      if(this == &other)
         return;
      const positions mine(this->get_positions());
      const positions theirs(other.get_positions());
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      //Exchanges the locale. The exchanged pointers are set again below,
      //because the characters can change address when the vectors are
      //exchanged (strings with small buffer optimization)
      base_t::swap(other);
      #else
      const std::locale loc(this->getloc());
      this->pubimbue(other.getloc());
      other.pubimbue(loc);
      #endif
      boost::adl_move_swap(m_vect, other.m_vect);
      boost::adl_move_swap(m_mode, other.m_mode);
      this->set_positions(theirs);
      other.set_positions(mine);
   }

   //!Swaps the vector, the mode, the positions and the locale of x and y.
   //!Does not throw.
   friend void swap(basic_vectorbuf &x, basic_vectorbuf &y)
   {  x.swap(y);  }

   public:

   //!Swaps the underlying vector with the passed vector. The read position
   //!goes to the start of the new vector. The write position goes to the
   //!start, or to the end in std::ios_base::app and std::ios_base::ate modes.
   //!Does not throw.
   void swap_vector(vector_type &vect)
   {
      if (this->m_mode & std::ios_base::out){
         //Update high water if necessary
         //And resize vector to remove extra size
         if (mp_high_water < base_t::pptr()){
            //Restore the vector's size if necessary
            mp_high_water = base_t::pptr();
         }
         //This does not reallocate
         m_vect.resize(std::size_t(mp_high_water - (m_vect.size() ? &m_vect[0] : 0)));
      }
      //Now swap vector
      m_vect.swap(vect);
      this->initialize_pointers();
   }

   //!Returns a copy of the written characters (see written_buffer()). The
   //!copy uses a copy of the allocator of the internal vector. Like
   //!std::basic_stringbuf::str(). Does not change the stream.
   //!Throws if the allocation of the copy throws.
   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   vector_type vector() const &
   #else
   vector_type vector() const
   #endif
   {
      const std::pair<const char_type*, std::size_t> w = this->written_buffer();
      return vector_type(w.first, w.first + w.second, m_vect.get_allocator());
   }

   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   //!Moves the written characters out of the stream, like
   //!std::basic_stringbuf::str() &&. Same as extract_vector(). Only with
   //!rvalue reference qualifiers (C++11).
   //!Does not throw.
   vector_type vector() &&
   {  return this->extract_vector();   }
   #endif

   //!Moves the written characters out of the stream, in all standard
   //!versions: the returned vector has the storage of the internal vector,
   //!and its size is the number of written characters. After the call the
   //!internal vector is empty and the read and write positions are at its
   //!start. The characters are not copied.
   //!Does not throw.
   vector_type extract_vector()
   {
      typedef typename vector_type::size_type size_type;
      //Remove the free capacity from the size (this does not reallocate)
      m_vect.resize(size_type(this->written_buffer().second));
      #if !defined(BOOST_NO_CXX11_RVALUE_REFERENCES)
      vector_type ret(boost::move(m_vect));
      //The state of a moved-from vector is not specified
      m_vect.clear();
      #else
      vector_type ret(dtl::vectorbuf_extract
         <vector_type, ::boost::has_move_emulation_enabled<vector_type>::value>::extract(m_vect));
      #endif
      this->initialize_pointers();
      //Not BOOST_MOVE_RET: in C++03 it disables NRVO and copies std containers
      return ret;
   }

   //!Sets the content of the stream to a copy of v, like
   //!std::basic_stringbuf::str(s). The read position goes to the start. The
   //!write position goes to the start, or to the end in std::ios_base::app
   //!and std::ios_base::ate modes.
   //!Throws if the copy assignment of the vector throws.
   void vector(const vector_type &v)
   {
      BOOST_INTERPROCESS_TRY{
         m_vect = v;
      }
      BOOST_INTERPROCESS_CATCH(...){
         this->initialize_pointers();
         BOOST_INTERPROCESS_RETHROW
      }
      BOOST_INTERPROCESS_CATCH_END
      this->initialize_pointers();
   }

   //!Sets the content of the stream moving v, like
   //!std::basic_stringbuf::str(std::move(s)). The positions are set as in
   //!vector(const vector_type &).
   //!Throws if the move assignment of the vector throws.
   void vector(BOOST_RV_REF(vector_type) v)
   {
      BOOST_INTERPROCESS_TRY{
         m_vect = boost::move(v);
      }
      BOOST_INTERPROCESS_CATCH(...){
         this->initialize_pointers();
         BOOST_INTERPROCESS_RETHROW
      }
      BOOST_INTERPROCESS_CATCH_END
      this->initialize_pointers();
   }

   //!Returns the pointer and size of the written characters: in
   //!std::ios_base::out mode, from the start of the vector to the end of the
   //!written characters (high water mark). Otherwise, the whole vector.
   //!Like std::basic_stringbuf::view(). Unlike vector(), it does not copy
   //!the characters. The pointer is valid until the next write, or the
   //!next call to a function that changes the vector. Does not throw.
   std::pair<const char_type*, std::size_t> written_buffer() const
   {
      typedef std::pair<const char_type*, std::size_t> ret_t;
      if(m_mode & std::ios_base::out){
         const char_type *const high =
            mp_high_water < base_t::pptr() ? base_t::pptr() : mp_high_water;
         return ret_t(base_t::pbase(), std::size_t(high - base_t::pbase()));
      }
      return ret_t(base_t::eback(), std::size_t(base_t::egptr() - base_t::eback()));
   }

   //!If the stream is in output mode and size is greater than the capacity of
   //!the internal vector, preallocates memory in the internal vector.
   //!Keeps the read and write positions.
   //!Throws if the internals vector's memory allocation throws.
   void reserve(typename vector_type::size_type size)
   {
      if (this->m_mode & std::ios_base::out && size > m_vect.capacity()){
         //Update high water if necessary
         if (mp_high_water < base_t::pptr()){
            mp_high_water = base_t::pptr();
         }
         typedef typename vector_type::size_type size_type;
         const off_type write_pos = base_t::pptr() - base_t::pbase();
         const off_type read_pos  = base_t::gptr() - base_t::eback();
         //Reserve first: if it throws, the stream does not change
         m_vect.reserve(size);
         //Shrink the vector to the written size (this does not reallocate)
         //so that initialize_pointers sets the high water mark to the real size
         m_vect.resize(size_type(mp_high_water - base_t::pbase()));
         this->initialize_pointers();
         //initialize_pointers moves the write position to the end in app/ate
         //modes, so restore the write position from the start of the buffer
         base_t::setp(base_t::pbase(), base_t::epptr());
         this->pbump(write_pos);
         if(this->m_mode & std::ios_base::in){
            base_t::setg(base_t::eback(), base_t::eback() + read_pos, base_t::egptr());
         }
      }
   }

   //!Calls clear() method of the internal vector.
   //!Resets the stream to the first position.
   void clear()
   {  m_vect.clear();   this->initialize_pointers();   }

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   //Maximizes high watermark to the initial vector size,
   //initializes read and write iostream buffers to the capacity
   //and resets stream positions
   void initialize_pointers()
   {
      // The initial read position is the beginning of the vector.
      if(!(m_mode & std::ios_base::out)){
         if(m_vect.empty()){
            this->setg(0, 0, 0);
         }
         else{
            this->setg(&m_vect[0], &m_vect[0], &m_vect[0] + m_vect.size());
         }
      }

      // The initial write position is the beginning of the vector.
      if(m_mode & std::ios_base::out){
         //First get real size
         const off_type real_size = static_cast<off_type>(m_vect.size());
         //Then maximize size for high watermarking
         this->resize_uninitialized(m_vect.capacity());
         BOOST_ASSERT(m_vect.size() == m_vect.capacity());
         //Set high watermarking with the expanded size
         mp_high_water = m_vect.size() ? (&m_vect[0] + real_size) : 0;
         //Now set formatting pointers
         if(m_vect.empty()){
            this->setp(0, 0);
            if(m_mode & std::ios_base::in)
               this->setg(0, 0, 0);
         }
         else{
            char_type * const p = &m_vect[0];
            this->setp(p, p + m_vect.size());
            if(m_mode & std::ios_base::in)
               this->setg(p, p, p + real_size);
         }
         if (m_mode & (std::ios_base::app | std::ios_base::ate)){
            this->pbump(real_size);
         }
      }
   }

   //Makes the size of the vector n. The new characters are not initialized
   //if the vector supports it, they are written before they are read.
   void resize_uninitialized(std::size_t n)
   {  dtl::vectorbuf_resize<vector_type>::resize(m_vect, n);   }

   //Positions of the read and write areas and of the high water mark,
   //relative to the start of the vector
   struct positions
   {  off_type g_cur, g_end, p_cur, p_end, high;  };

   positions get_positions() const
   {
      positions r;
      r.g_cur = off_type(base_t::gptr()  - base_t::eback());
      r.g_end = off_type(base_t::egptr() - base_t::eback());
      r.p_cur = off_type(base_t::pptr()  - base_t::pbase());
      r.p_end = off_type(base_t::epptr() - base_t::pbase());
      r.high  = (m_mode & std::ios_base::out) ? off_type(mp_high_water - base_t::pbase()) : 0;
      return r;
   }

   //Sets the read and write areas and the high water mark in the vector
   void set_positions(const positions &r)
   {
      char_type *const p = m_vect.empty() ? 0 : &m_vect[0];
      if(m_mode & std::ios_base::in)
         base_t::setg(p, p + r.g_cur, p + r.g_end);
      else
         base_t::setg(0, 0, 0);
      if(m_mode & std::ios_base::out){
         base_t::setp(p, p + r.p_end);
         this->pbump(r.p_cur);
         mp_high_water = p + r.high;
      }
      else{
         base_t::setp(0, 0);
         mp_high_water = 0;
      }
   }

   // LWG255-inspired variant of base_t::pbump that takes a streamoff instead of an int.
   void pbump(off_type delta) {
      if (delta > INT_MAX) {
            for (off_type d = delta / INT_MAX; d > 0; d--)
                base_t::pbump(INT_MAX);
            delta %= INT_MAX;
      }
      base_t::pbump((int)delta);
   }

   protected:
   virtual int_type underflow() BOOST_OVERRIDE
   {
      if (base_t::gptr() == 0)
         return CharTraits::eof();
      if(m_mode & std::ios_base::out){
         if (mp_high_water < base_t::pptr())
            mp_high_water = base_t::pptr();
         if (base_t::egptr() < mp_high_water)
            base_t::setg(base_t::eback(), base_t::gptr(), mp_high_water);
      }
      if (base_t::gptr() < base_t::egptr())
         return CharTraits::to_int_type(*base_t::gptr());
      return CharTraits::eof();
   }

   virtual std::streamsize showmanyc() BOOST_OVERRIDE
   {
      if (!(m_mode & std::ios_base::in))
         return -1;
      if (base_t::gptr() == 0)
         return 0;
      //Characters written after the last overflow() are not in the
      //read area yet, so update the end of the read area with the high water
      if(m_mode & std::ios_base::out){
         if (mp_high_water < base_t::pptr())
            mp_high_water = base_t::pptr();
         if (base_t::egptr() < mp_high_water)
            base_t::setg(base_t::eback(), base_t::gptr(), mp_high_water);
      }
      return std::streamsize(base_t::egptr() - base_t::gptr());
   }

   virtual int_type pbackfail(int_type c = CharTraits::eof()) BOOST_OVERRIDE
   {
      if(this->gptr() != this->eback()) {
         if(!CharTraits::eq_int_type(c, CharTraits::eof())) {
            if(CharTraits::eq(CharTraits::to_char_type(c), this->gptr()[-1])) {
               this->gbump(-1);
               return c;
            }
            else if(m_mode & std::ios_base::out) {
               this->gbump(-1);
               *this->gptr() = CharTraits::to_char_type(c);
               return c;
            }
            else
               return CharTraits::eof();
         }
         else {
            this->gbump(-1);
            return CharTraits::not_eof(c);
         }
      }
      else
         return CharTraits::eof();
   }

   virtual int_type overflow(int_type c = CharTraits::eof()) BOOST_OVERRIDE
   {
      if(m_mode & std::ios_base::out) {
         if(!CharTraits::eq_int_type(c, CharTraits::eof())) {
               typedef typename vector_type::difference_type dif_t;
               //The new output position is the previous one plus one
               //because 'overflow' requires putting 'c' on the buffer
               const dif_t new_outpos = base_t::pptr() - base_t::pbase() + 1;
               //Adjust high water if necessary
               dif_t hipos = mp_high_water - base_t::pbase();
               if (hipos < new_outpos)
                  hipos = new_outpos;
               //Insert the new data
               m_vect.push_back(CharTraits::to_char_type(c));
               this->resize_uninitialized(m_vect.capacity());
               BOOST_ASSERT(m_vect.size() == m_vect.capacity());
               char_type* const p = const_cast<char_type*>(&m_vect[0]);
               //A reallocation might have happened, update pointers
               base_t::setp(p, p + (dif_t)m_vect.size());
               mp_high_water = p + hipos;
               if (m_mode & std::ios_base::in)
                  base_t::setg(p, p + (base_t::gptr() - base_t::eback()), mp_high_water);
               //Update write position to the old position + 1
               this->pbump((off_type)new_outpos);
               return c;
         }
         else  // c is EOF, so we don't have to do anything
            return CharTraits::not_eof(c);
      }
      else     // Overflow always fails if it's read-only.
         return CharTraits::eof();
   }

   virtual std::streamsize xsputn(const char_type *s, std::streamsize n) BOOST_OVERRIDE
   {
      typedef typename vector_type::difference_type dif_t;
      //The default implementation copies to the put area and calls overflow()
      //when it is full, which grows the vector with its growth factor. Use it
      //unless the characters are more than the current size of the vector:
      //then grow the vector only one time for all the characters.
      if(!(m_mode & std::ios_base::out) || n <= 0 ||
         n <= base_t::epptr() - base_t::pbase()){
         return base_t::xsputn(s, n);
      }
      const dif_t outpos = base_t::pptr() - base_t::pbase();
      const dif_t inpos  = base_t::gptr() - base_t::eback();
      dif_t hipos = mp_high_water - base_t::pbase();
      if (hipos < outpos)
         hipos = outpos;
      this->resize_uninitialized(std::size_t(outpos + dif_t(n)));
      this->resize_uninitialized(m_vect.capacity());
      BOOST_ASSERT(m_vect.size() == m_vect.capacity());
      char_type* const p = &m_vect[0];
      //A reallocation might have happened, update pointers
      base_t::setp(p, p + (dif_t)m_vect.size());
      this->pbump((off_type)outpos);
      mp_high_water = p + hipos;
      if (m_mode & std::ios_base::in)
         base_t::setg(p, p + inpos, mp_high_water);
      CharTraits::copy(base_t::pptr(), s, std::size_t(n));
      this->pbump((off_type)n);
      return n;
   }

   virtual pos_type seekoff(off_type off, std::ios_base::seekdir dir,
                              std::ios_base::openmode mode
                                 = std::ios_base::in | std::ios_base::out) BOOST_OVERRIDE
   {
      //Get seek mode
      const bool in(0 != (mode & std::ios_base::in)), out(0 != (mode & std::ios_base::out));
      //Test for logic errors
      if(!in & !out)
         return pos_type(off_type(-1));
      else if((in && out) && (dir == std::ios_base::cur))
         return pos_type(off_type(-1));

      off_type newoff;
      //Just calculate the end of the stream. If the stream is read-only
      //the limit is the size of the vector. Otherwise, the high water mark
      //will mark the real size.
      off_type limit;
      if(m_mode & std::ios_base::out){
         //Update high water marking because pptr() is going to change and it might
         //have been updated since last overflow()
         if(mp_high_water < base_t::pptr())
            mp_high_water = base_t::pptr();
         //Update read limits in case high water mark was changed
         if(m_mode & std::ios_base::in){
            if (base_t::egptr() < mp_high_water)
               base_t::setg(base_t::eback(), base_t::gptr(), mp_high_water);
         }
         limit = static_cast<off_type>(mp_high_water - base_t::pbase());
      }
      else{
         limit = static_cast<off_type>(m_vect.size());
      }

      switch(dir) {
         case std::ios_base::beg:
            newoff = 0;
         break;
         case std::ios_base::end:
            newoff = limit;
         break;
         case std::ios_base::cur:
            newoff = in ? static_cast<std::streamoff>(this->gptr() - this->eback())
                        : static_cast<std::streamoff>(this->pptr() - this->pbase());
         break;
         default:
            return pos_type(off_type(-1));
      }

      //newoff is not negative: check before the addition to avoid an overflow
      if(off > off_type((std::numeric_limits<std::streamoff>::max)() - newoff))
         return pos_type(-1);
      newoff += off;

      if (newoff < 0 || newoff > limit)
         return pos_type(-1);
      //A sequence that is not open has a null next pointer, it can only be
      //positioned at 0 (like std::basic_stringbuf)
      if (newoff != 0 && ((in && this->gptr() == 0) || (out && this->pptr() == 0)))
         return pos_type(-1);
      //This can reassign pointers
      //if(m_vect.size() != m_vect.capacity())
         //this->initialize_pointers();
      if (in)
         base_t::setg(base_t::eback(), base_t::eback() + newoff, base_t::egptr());
      if (out){
         base_t::setp(base_t::pbase(), base_t::epptr());
         this->pbump(newoff);
      }
      return pos_type(newoff);
   }

   virtual pos_type seekpos(pos_type pos, std::ios_base::openmode mode
                                 = std::ios_base::in | std::ios_base::out) BOOST_OVERRIDE
   {  return seekoff(pos - pos_type(off_type(0)), std::ios_base::beg, mode);  }

   private:
   std::ios_base::openmode m_mode;
   mutable vector_type     m_vect;
   mutable char_type*      mp_high_water;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
};

//!A basic_istream class that holds a character vector specified by CharVector
//!template parameter as its formatting buffer. The vector must have
//!contiguous storage, like std::vector, boost::interprocess::vector or
//!boost::interprocess::basic_string
template <class CharVector, class CharTraits>
class basic_ivectorstream
   : public std::basic_istream<typename CharVector::value_type, CharTraits>
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   , private basic_vectorbuf<CharVector, CharTraits>
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
{
   public:
   typedef CharVector                                                   vector_type;
   typedef typename std::basic_ios
      <typename CharVector::value_type, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_vectorbuf<CharVector, CharTraits>    vectorbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_istream<char_type, CharTraits>  base_t;

   vectorbuf_t &       get_buf()      {  return *this;  }
   const vectorbuf_t & get_buf() const{  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_ivectorstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   using base_t::sync;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:

   //!Constructor. Throws if vector_type default
   //!constructor throws.
   basic_ivectorstream(std::ios_base::openmode mode = std::ios_base::in)
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(mode | std::ios_base::in)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Constructor. Throws if vector_type(const VectorParameter &param)
   //!throws.
   template<class VectorParameter>
   basic_ivectorstream(const VectorParameter &param,
                       std::ios_base::openmode mode = std::ios_base::in
                       BOOST_MOVE_DOCIGN(BOOST_MOVE_I typename dtl::vectorbuf_param<VectorParameter>::type * = 0))
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(param, mode | std::ios_base::in)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Move constructor. Takes the vector, the mode, the positions, the
   //!format and the stream state of other. other has an empty vector after
   //!the call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ivectorstream(BOOST_RV_REF(basic_ivectorstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  base_t(boost::move(static_cast<base_t&>(other)))
      ,  vectorbuf_t(boost::move(static_cast<basic_ivectorstream&>(other).get_buf()))
   {  base_t::set_rdbuf(&this->get_buf());  }
   #else
      :  base_t(0)
      ,  vectorbuf_t(boost::move(static_cast<basic_ivectorstream&>(other).get_buf()))
   {
      this->base_t::rdbuf(&this->get_buf());
      dtl::ios_move_state(*this, static_cast<basic_ivectorstream&>(other));
   }
   #endif

   //!Move assignment. Takes the vector, the mode, the positions, the format
   //!and the stream state of other. other has an empty vector after the
   //!call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ivectorstream &operator=(BOOST_RV_REF(basic_ivectorstream) other)
   {
      basic_ivectorstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::operator=(boost::move(static_cast<base_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_ivectorstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_ivectorstream &x, basic_ivectorstream &y)
   {  x.swap(y);  }

   public:
   //!Returns the address of the stored
   //!stream buffer.
   basic_vectorbuf<CharVector, CharTraits>* rdbuf() const
   { return const_cast<basic_vectorbuf<CharVector, CharTraits>*>(&get_buf()); }

   //!Swaps the underlying vector with the passed vector. The read position
   //!goes to the start of the new vector.
   //!Does not throw.
   void swap_vector(vector_type &vect)
   {  get_buf().swap_vector(vect);   }

   //!Returns a copy of the written characters. See basic_vectorbuf::vector().
   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   vector_type vector() const &
   #else
   vector_type vector() const
   #endif
   {  return get_buf().vector();   }

   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   //!Moves the written characters out of the stream (C++11).
   //!Same as extract_vector().
   vector_type vector() &&
   {  return boost::move(get_buf()).vector();   }
   #endif

   //!Moves the written characters out of the stream, in all standard
   //!versions. See basic_vectorbuf::extract_vector().
   vector_type extract_vector()
   {  return get_buf().extract_vector();   }

   //!Sets the content of the stream to a copy of v.
   //!See basic_vectorbuf::vector(const vector_type &).
   void vector(const vector_type &v)
   {  get_buf().vector(v);   }

   //!Sets the content of the stream moving v.
   //!See basic_vectorbuf::vector(vector_type &&).
   void vector(BOOST_RV_REF(vector_type) v)
   {  get_buf().vector(boost::move(v));   }

   //!Returns the pointer and size of the written characters. Unlike vector(),
   //!it does not change the internal vector. See
   //!basic_vectorbuf::written_buffer(). Does not throw.
   std::pair<const char_type*, std::size_t> written_buffer() const
   {  return get_buf().written_buffer();   }

   //!If the stream is in output mode and size is greater than the capacity of
   //!the internal vector, calls reserve() method of the internal vector.
   //!Keeps the read and write positions.
   //!Throws if the internals vector's reserve throws.
   void reserve(typename vector_type::size_type size)
   {  get_buf().reserve(size);   }

   //!Calls clear() method of the internal vector.
   //!Resets the stream to the first position.
   //!Note: unlike std::basic_stringstream::clear(), this function does not
   //!change the error state of the stream. Use clear(std::ios_base::iostate)
   //!to change the error state.
   void clear()
   {  get_buf().clear();   }

   //!Calls std::basic_ios::clear(state): sets the error state of the stream.
   //!Does not change the internal vector.
   void clear(std::ios_base::iostate state)
   {  basic_ios_t::clear(state);   }
};

//!A basic_ostream class that holds a character vector specified by CharVector
//!template parameter as its formatting buffer. The vector must have
//!contiguous storage, like std::vector, boost::interprocess::vector or
//!boost::interprocess::basic_string
template <class CharVector, class CharTraits>
class basic_ovectorstream
   : public std::basic_ostream<typename CharVector::value_type, CharTraits>
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   , private basic_vectorbuf<CharVector, CharTraits>
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
{
   public:
   typedef CharVector                                                   vector_type;
   typedef typename std::basic_ios
      <typename CharVector::value_type, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_vectorbuf<CharVector, CharTraits>    vectorbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_ostream<char_type, CharTraits>  base_t;

   vectorbuf_t &       get_buf()      {  return *this;  }
   const vectorbuf_t & get_buf()const {  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_ovectorstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor. Throws if vector_type default
   //!constructor throws.
   basic_ovectorstream(std::ios_base::openmode mode = std::ios_base::out)
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(mode | std::ios_base::out)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Constructor. Throws if vector_type(const VectorParameter &param)
   //!throws.
   template<class VectorParameter>
   basic_ovectorstream(const VectorParameter &param,
                        std::ios_base::openmode mode = std::ios_base::out
                        BOOST_MOVE_DOCIGN(BOOST_MOVE_I typename dtl::vectorbuf_param<VectorParameter>::type * = 0))
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(param, mode | std::ios_base::out)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Move constructor. Takes the vector, the mode, the positions, the
   //!format and the stream state of other. other has an empty vector after
   //!the call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ovectorstream(BOOST_RV_REF(basic_ovectorstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  base_t(boost::move(static_cast<base_t&>(other)))
      ,  vectorbuf_t(boost::move(static_cast<basic_ovectorstream&>(other).get_buf()))
   {  base_t::set_rdbuf(&this->get_buf());  }
   #else
      :  base_t(0)
      ,  vectorbuf_t(boost::move(static_cast<basic_ovectorstream&>(other).get_buf()))
   {
      this->base_t::rdbuf(&this->get_buf());
      dtl::ios_move_state(*this, static_cast<basic_ovectorstream&>(other));
   }
   #endif

   //!Move assignment. Takes the vector, the mode, the positions, the format
   //!and the stream state of other. other has an empty vector after the
   //!call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ovectorstream &operator=(BOOST_RV_REF(basic_ovectorstream) other)
   {
      basic_ovectorstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::operator=(boost::move(static_cast<base_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_ovectorstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_ovectorstream &x, basic_ovectorstream &y)
   {  x.swap(y);  }

   public:
   //!Returns the address of the stored
   //!stream buffer.
   basic_vectorbuf<CharVector, CharTraits>* rdbuf() const
   { return const_cast<basic_vectorbuf<CharVector, CharTraits>*>(&get_buf()); }

   //!Swaps the underlying vector with the passed vector. The write position
   //!goes to the start of the new vector, or to the end in
   //!std::ios_base::app and std::ios_base::ate modes.
   //!Does not throw.
   void swap_vector(vector_type &vect)
   {  get_buf().swap_vector(vect);   }

   //!Returns a copy of the written characters. See basic_vectorbuf::vector().
   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   vector_type vector() const &
   #else
   vector_type vector() const
   #endif
   {  return get_buf().vector();   }

   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   //!Moves the written characters out of the stream (C++11).
   //!Same as extract_vector().
   vector_type vector() &&
   {  return boost::move(get_buf()).vector();   }
   #endif

   //!Moves the written characters out of the stream, in all standard
   //!versions. See basic_vectorbuf::extract_vector().
   vector_type extract_vector()
   {  return get_buf().extract_vector();   }

   //!Sets the content of the stream to a copy of v.
   //!See basic_vectorbuf::vector(const vector_type &).
   void vector(const vector_type &v)
   {  get_buf().vector(v);   }

   //!Sets the content of the stream moving v.
   //!See basic_vectorbuf::vector(vector_type &&).
   void vector(BOOST_RV_REF(vector_type) v)
   {  get_buf().vector(boost::move(v));   }

   //!Returns the pointer and size of the written characters. Unlike vector(),
   //!it does not change the internal vector. See
   //!basic_vectorbuf::written_buffer(). Does not throw.
   std::pair<const char_type*, std::size_t> written_buffer() const
   {  return get_buf().written_buffer();   }

   //!If the stream is in output mode and size is greater than the capacity of
   //!the internal vector, calls reserve() method of the internal vector.
   //!Keeps the read and write positions.
   //!Throws if the internals vector's reserve throws.
   void reserve(typename vector_type::size_type size)
   {  get_buf().reserve(size);   }

   //!Calls clear() method of the internal vector.
   //!Resets the stream to the first position.
   //!Note: unlike std::basic_stringstream::clear(), this function does not
   //!change the error state of the stream. Use clear(std::ios_base::iostate)
   //!to change the error state.
   void clear()
   {  get_buf().clear();   }

   //!Calls std::basic_ios::clear(state): sets the error state of the stream.
   //!Does not change the internal vector.
   void clear(std::ios_base::iostate state)
   {  basic_ios_t::clear(state);   }
};

//!A basic_iostream class that holds a character vector specified by CharVector
//!template parameter as its formatting buffer. The vector must have
//!contiguous storage, like std::vector, boost::interprocess::vector or
//!boost::interprocess::basic_string
template <class CharVector, class CharTraits>
class basic_vectorstream
   : public std::basic_iostream<typename CharVector::value_type, CharTraits>
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   , private basic_vectorbuf<CharVector, CharTraits>
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
{
   public:
   typedef CharVector                                                   vector_type;
   typedef typename std::basic_ios
      <typename CharVector::value_type, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_vectorbuf<CharVector, CharTraits>    vectorbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_iostream<char_type, CharTraits> base_t;

   vectorbuf_t &       get_buf()      {  return *this;  }
   const vectorbuf_t & get_buf() const{  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_vectorstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   using base_t::sync;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor. Throws if vector_type default
   //!constructor throws.
   basic_vectorstream(std::ios_base::openmode mode
                      = std::ios_base::in | std::ios_base::out)
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(mode)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Constructor. Throws if vector_type(const VectorParameter &param)
   //!throws.
   template<class VectorParameter>
   basic_vectorstream(const VectorParameter &param, std::ios_base::openmode mode
                      = std::ios_base::in | std::ios_base::out
                      BOOST_MOVE_DOCIGN(BOOST_MOVE_I typename dtl::vectorbuf_param<VectorParameter>::type * = 0))
      : base_t(0) //Initializes first the base class to safely init the virtual basic_ios base
                  //(via basic_ios::init() call in base_t's constructor) without the risk of a
                  //previous throwing vectorbuf constructor. Set the streambuf after risk has gone.
      , vectorbuf_t(param, mode)
   {  this->base_t::rdbuf(&get_buf()); }

   //!Move constructor. Takes the vector, the mode, the positions, the
   //!format and the stream state of other. other has an empty vector after
   //!the call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_vectorstream(BOOST_RV_REF(basic_vectorstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  base_t(boost::move(static_cast<base_t&>(other)))
      ,  vectorbuf_t(boost::move(static_cast<basic_vectorstream&>(other).get_buf()))
   {  base_t::set_rdbuf(&this->get_buf());  }
   #else
      :  base_t(0)
      ,  vectorbuf_t(boost::move(static_cast<basic_vectorstream&>(other).get_buf()))
   {
      this->base_t::rdbuf(&this->get_buf());
      dtl::ios_move_state(*this, static_cast<basic_vectorstream&>(other));
   }
   #endif

   //!Move assignment. Takes the vector, the mode, the positions, the format
   //!and the stream state of other. other has an empty vector after the
   //!call. Throws if the copy constructor of the vector's allocator throws.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_vectorstream &operator=(BOOST_RV_REF(basic_vectorstream) other)
   {
      basic_vectorstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::operator=(boost::move(static_cast<base_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_vectorstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      base_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the vector, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_vectorstream &x, basic_vectorstream &y)
   {  x.swap(y);  }

   public:
   //!Returns the address of the stored stream buffer.
   basic_vectorbuf<CharVector, CharTraits>* rdbuf() const
   { return const_cast<basic_vectorbuf<CharVector, CharTraits>*>(&get_buf()); }

   //!Swaps the underlying vector with the passed vector. The read position
   //!goes to the start of the new vector. The write position goes to the
   //!start, or to the end in std::ios_base::app and std::ios_base::ate modes.
   //!Does not throw.
   void swap_vector(vector_type &vect)
   {  get_buf().swap_vector(vect);   }

   //!Returns a copy of the written characters. See basic_vectorbuf::vector().
   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   vector_type vector() const &
   #else
   vector_type vector() const
   #endif
   {  return get_buf().vector();   }

   #if defined(BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS) || defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   //!Moves the written characters out of the stream (C++11).
   //!Same as extract_vector().
   vector_type vector() &&
   {  return boost::move(get_buf()).vector();   }
   #endif

   //!Moves the written characters out of the stream, in all standard
   //!versions. See basic_vectorbuf::extract_vector().
   vector_type extract_vector()
   {  return get_buf().extract_vector();   }

   //!Sets the content of the stream to a copy of v.
   //!See basic_vectorbuf::vector(const vector_type &).
   void vector(const vector_type &v)
   {  get_buf().vector(v);   }

   //!Sets the content of the stream moving v.
   //!See basic_vectorbuf::vector(vector_type &&).
   void vector(BOOST_RV_REF(vector_type) v)
   {  get_buf().vector(boost::move(v));   }

   //!Returns the pointer and size of the written characters. Unlike vector(),
   //!it does not change the internal vector. See
   //!basic_vectorbuf::written_buffer(). Does not throw.
   std::pair<const char_type*, std::size_t> written_buffer() const
   {  return get_buf().written_buffer();   }

   //!If the stream is in output mode and size is greater than the capacity of
   //!the internal vector, calls reserve() method of the internal vector.
   //!Keeps the read and write positions.
   //!Throws if the internals vector's reserve throws.
   void reserve(typename vector_type::size_type size)
   {  get_buf().reserve(size);   }

   //!Calls clear() method of the internal vector.
   //!Resets the stream to the first position.
   //!Note: unlike std::basic_stringstream::clear(), this function does not
   //!change the error state of the stream. Use clear(std::ios_base::iostate)
   //!to change the error state.
   void clear()
   {  get_buf().clear();   }

   //!Calls std::basic_ios::clear(state): sets the error state of the stream.
   //!Does not change the internal vector.
   void clear(std::ios_base::iostate state)
   {  basic_ios_t::clear(state);   }
};

}} //namespace boost {  namespace interprocess {

#undef BOOST_INTERPROCESS_VECTORSTREAM_REF_QUALIFIERS

#include <boost/interprocess/detail/config_end.hpp>

#endif /* BOOST_INTERPROCESS_VECTORSTREAM_HPP */
