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
// Changed internal SGI string to a buffer. Added efficient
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
//!This file defines basic_bufferbuf, basic_ibufferstream,
//!basic_obufferstream, and basic_bufferstream classes. These classes
//!represent streamsbufs and streams whose sources or destinations
//!are fixed size character buffers.

#ifndef BOOST_INTERPROCESS_BUFFERSTREAM_HPP
#define BOOST_INTERPROCESS_BUFFERSTREAM_HPP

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
#include <boost/interprocess/detail/stream_move.hpp>
#if !defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
#include <locale>    // std::locale in swap()
#endif
#include <boost/move/utility_core.hpp>
#include <boost/move/adl_move_swap.hpp>
#include <boost/intrusive/detail/minimal_pair_header.hpp>   //std::pair

namespace boost {  namespace interprocess {

//!A streambuf class that controls the transmission of elements to and from
//!a basic_xbufferstream. The elements are transmitted to and from a fixed
//!size buffer
template <class CharT, class CharTraits>
class basic_bufferbuf
   : public std::basic_streambuf<CharT, CharTraits>
{
   public:
   typedef CharT                                         char_type;
   typedef typename CharTraits::int_type                 int_type;
   typedef typename CharTraits::pos_type                 pos_type;
   typedef typename CharTraits::off_type                 off_type;
   typedef CharTraits                                    traits_type;
   typedef std::basic_streambuf<char_type, traits_type>  basic_streambuf_t;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   BOOST_INTERPROCESS_STATIC_ASSERT_MSG
      ((dtl::is_same<char_type, typename CharTraits::char_type>::value)
      , "CharTraits::char_type must be the character type of the buffer");

   //Non-copyable: a copy would use the same buffer (like std::basic_spanbuf)
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_bufferbuf)
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor.
   //!Does not throw.
   explicit basic_bufferbuf(std::ios_base::openmode mode
                            = std::ios_base::in | std::ios_base::out)
      :  basic_streambuf_t(), m_mode(mode), m_buffer(0), m_length(0)
      {}

   //!Constructor. Assigns formatting buffer.
   //!Does not throw.
   explicit basic_bufferbuf(CharT *buf, std::size_t length,
                            std::ios_base::openmode mode
                              = std::ios_base::in | std::ios_base::out)
      :  basic_streambuf_t(), m_mode(mode), m_buffer(buf), m_length(length)
      {  this->set_pointers();   }

   //!Move constructor. Takes the buffer, the mode, the positions and the
   //!locale of other. other has no buffer after the call. Does not throw.
   basic_bufferbuf(BOOST_RV_REF(basic_bufferbuf) other)
      :  basic_streambuf_t(), m_mode(static_cast<basic_bufferbuf&>(other).m_mode)
      ,  m_buffer(0), m_length(0)
   {  this->set_pointers();   this->swap(other);  }

   //!Move assignment. Takes the buffer, the mode, the positions and the
   //!locale of other. other has no buffer after the call. Does not throw.
   basic_bufferbuf &operator=(BOOST_RV_REF(basic_bufferbuf) other)
   {
      basic_bufferbuf tmp(boost::move(other));
      this->swap(tmp);
      return *this;
   }

   //!Swaps the buffer, the mode, the positions and the locale with other.
   //!Does not throw.
   void swap(basic_bufferbuf &other)
   {
      if(this == &other)
         return;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      //Exchanges the get and put pointers and the locale
      basic_streambuf_t::swap(other);
      #else
      CharT *const g_beg = this->eback(), *const g_cur = this->gptr(), *const g_end = this->egptr();
      CharT *const p_beg = this->pbase(), *const p_end = this->epptr();
      const off_type p_off = off_type(this->pptr() - this->pbase());
      const std::locale loc(this->getloc());

      this->setg(other.eback(), other.gptr(), other.egptr());
      this->setp(other.pbase(), other.epptr());
      this->pbump(off_type(other.pptr() - other.pbase()));
      this->pubimbue(other.getloc());

      other.setg(g_beg, g_cur, g_end);
      other.setp(p_beg, p_end);
      other.pbump(p_off);
      other.pubimbue(loc);
      #endif

      boost::adl_move_swap(m_mode,   other.m_mode);
      boost::adl_move_swap(m_buffer, other.m_buffer);
      boost::adl_move_swap(m_length, other.m_length);
   }

   //!Swaps the buffer, the mode, the positions and the locale of x and y.
   //!Does not throw.
   friend void swap(basic_bufferbuf &x, basic_bufferbuf &y)
   {  x.swap(y);  }

   virtual ~basic_bufferbuf() BOOST_OVERRIDE {}

   public:
   //!Returns the pointer and size of the internal buffer.
   //!Does not throw.
   std::pair<CharT *, std::size_t> buffer() const
      { return std::pair<CharT *, std::size_t>(m_buffer, m_length); }

   //!Returns the pointer and size of the written part of the buffer: in
   //!std::ios_base::out mode, from the start of the buffer to the current
   //!write position. Otherwise, the whole buffer. Like
   //!std::basic_spanbuf::span(). Does not throw.
   std::pair<CharT *, std::size_t> written_buffer() const
   {
      if(m_mode & std::ios_base::out)
         return std::pair<CharT *, std::size_t>
            (this->pbase(), std::size_t(this->pptr() - this->pbase()));
      return this->buffer();
   }

   //!Sets the underlying buffer to a new value. The read position goes to
   //!the start of the buffer. The write position goes to the start of the
   //!buffer, or to the end of the buffer in std::ios_base::ate mode.
   //!Does not throw.
   void buffer(CharT *buf, std::size_t length)
      {  m_buffer = buf;   m_length = length;   this->set_pointers();   }

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   void set_pointers()
   {
      // The initial read position is the beginning of the buffer.
      if(m_mode & std::ios_base::in)
         this->setg(m_buffer, m_buffer, m_buffer + m_length);

      // The initial write position is the beginning of the buffer, or the
      // end of the buffer in ate mode (like std::basic_spanbuf).
      if(m_mode & std::ios_base::out) {
         this->setp(m_buffer, m_buffer + m_length);
         if(m_mode & std::ios_base::ate)
            this->pbump(off_type(m_length));
      }
   }

   // LWG255-inspired variant of basic_streambuf_t::pbump that takes a streamoff instead of an int.
   void pbump(off_type delta) {
      if (BOOST_UNLIKELY(delta > INT_MAX)) {
            for (off_type d = delta / INT_MAX; d > 0; d--)
                basic_streambuf_t::pbump(INT_MAX);
            delta %= INT_MAX;
      }
      basic_streambuf_t::pbump((int)delta);
   }

   protected:
   //!Calls buffer(s, n), like std::basic_spanbuf::setbuf. Returns this.
   virtual basic_streambuf_t* setbuf(CharT *s, std::streamsize n) BOOST_OVERRIDE
   {
      this->buffer(s, std::size_t(n));
      return this;
   }

   virtual int_type underflow() BOOST_OVERRIDE
   {
      // Precondition: gptr() >= egptr(). Returns a character, if available.
      return this->gptr() != this->egptr() ?
         CharTraits::to_int_type(*this->gptr()) : CharTraits::eof();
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
            if(this->pptr() == this->epptr()) {
               //We can't append to a static buffer
               return CharTraits::eof();
            }
            else {
               *this->pptr() = CharTraits::to_char_type(c);
               this->pbump(1);
               return c;
            }
         }
         else  // c is EOF, so we don't have to do anything
            return CharTraits::not_eof(c);
      }
      else     // Overflow always fails if it's read-only.
         return CharTraits::eof();
   }

   virtual pos_type seekoff(off_type off, std::ios_base::seekdir dir,
                              std::ios_base::openmode mode
                                 = std::ios_base::in | std::ios_base::out) BOOST_OVERRIDE
   {
      bool in  = false;
      bool out = false;

      const std::ios_base::openmode inout =
         std::ios_base::in | std::ios_base::out;

      if((mode & inout) == inout) {
         if(dir == std::ios_base::beg || dir == std::ios_base::end)
            in = out = true;
      }
      else if(mode & std::ios_base::in)
         in = true;
      else if(mode & std::ios_base::out)
         out = true;

      if(!in && !out)
         return pos_type(off_type(-1));

      std::streamoff newoff;
      switch(dir) {
         case std::ios_base::beg:
            newoff = 0;
         break;
         case std::ios_base::end:
            newoff = static_cast<std::streamoff>(m_length);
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
         return pos_type(off_type(-1));
      off += newoff;

      //Check both sequences before positioning them. A sequence that is not
      //open has a null next pointer, it can only be positioned at 0
      //(like std::basic_stringbuf and std::basic_spanbuf).
      const std::ptrdiff_t gn = this->egptr() - this->eback();
      const std::ptrdiff_t pn = this->epptr() - this->pbase();

      if(in && (off < 0 || off > gn || (off != 0 && this->gptr() == 0)))
         return pos_type(off_type(-1));
      if(out && (off < 0 || off > pn || (off != 0 && this->pptr() == 0)))
         return pos_type(off_type(-1));

      if(in)
         this->setg(this->eback(), this->eback() + off, this->egptr());

      if(out) {
         this->setp(this->pbase(), this->epptr());
         this->pbump(off);
      }

      return pos_type(off);
   }

   virtual pos_type seekpos(pos_type pos, std::ios_base::openmode mode
                                 = std::ios_base::in | std::ios_base::out) BOOST_OVERRIDE
   {  return seekoff(pos - pos_type(off_type(0)), std::ios_base::beg, mode);  }

   private:
   std::ios_base::openmode m_mode;
   CharT *                 m_buffer;
   std::size_t             m_length;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
};

//!A basic_istream class that uses a fixed size character buffer
//!as its formatting buffer.
template <class CharT, class CharTraits>
class basic_ibufferstream :
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private basic_bufferbuf<CharT, CharTraits>,
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
   public std::basic_istream<CharT, CharTraits>
{
   public:                         // Typedefs
   typedef typename std::basic_ios
      <CharT, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_bufferbuf<CharT, CharTraits>         bufferbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_istream<char_type, CharTraits>  basic_istream_t;
   bufferbuf_t &       get_buf()      {  return *this;  }
   const bufferbuf_t & get_buf() const{  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_ibufferstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   using basic_istream_t::sync;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor. std::ios_base::out in mode is ignored, as the buffer is
   //!never written. Does not throw.
   basic_ibufferstream(std::ios_base::openmode mode = std::ios_base::in)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_istream. The class will be initialized when
         //basic_istream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
        bufferbuf_t((mode & ~std::ios_base::out) | std::ios_base::in)
      , basic_istream_t(this)
      {}

   //!Constructor. Assigns formatting buffer. std::ios_base::out in mode
   //!is ignored, as the buffer is never written. Does not throw.
   basic_ibufferstream(const CharT *buf, std::size_t length,
                       std::ios_base::openmode mode = std::ios_base::in)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_istream. The class will be initialized when
         //basic_istream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
        bufferbuf_t(const_cast<CharT*>(buf), length, (mode & ~std::ios_base::out) | std::ios_base::in)
      , basic_istream_t(this)
      {}

   //!Move constructor. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ibufferstream(BOOST_RV_REF(basic_ibufferstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  bufferbuf_t(boost::move(static_cast<basic_ibufferstream&>(other).get_buf()))
      ,  basic_istream_t(boost::move(static_cast<basic_istream_t&>(other)))
   {  basic_istream_t::set_rdbuf(&this->get_buf());  }
   #else
      :  bufferbuf_t(boost::move(static_cast<basic_ibufferstream&>(other).get_buf()))
      ,  basic_istream_t(this)
   {  dtl::ios_move_state(*this, static_cast<basic_ibufferstream&>(other));  }
   #endif

   //!Move assignment. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_ibufferstream &operator=(BOOST_RV_REF(basic_ibufferstream) other)
   {
      basic_ibufferstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_istream_t::operator=(boost::move(static_cast<basic_istream_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_ibufferstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_istream_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_ibufferstream &x, basic_ibufferstream &y)
   {  x.swap(y);  }

   ~basic_ibufferstream(){}

   public:
   //!Returns the address of the stored
   //!stream buffer.
   basic_bufferbuf<CharT, CharTraits>* rdbuf() const
      { return const_cast<basic_bufferbuf<CharT, CharTraits>*>(&get_buf()); }

   //!Returns the pointer and size of the internal buffer.
   //!Does not throw.
   std::pair<const CharT *, std::size_t> buffer() const
      { return get_buf().buffer(); }

   //!Returns the pointer and size of the whole buffer, as the stream is not
   //!in std::ios_base::out mode. Like std::basic_ispanstream::span().
   //!Does not throw.
   std::pair<const CharT *, std::size_t> written_buffer() const
      { return get_buf().written_buffer(); }

   //!Sets the underlying buffer to a new value. The read position goes to
   //!the start of the buffer. Does not throw.
   void buffer(const CharT *buf, std::size_t length)
      {  get_buf().buffer(const_cast<CharT*>(buf), length);  }
};

//!A basic_ostream class that uses a fixed size character buffer
//!as its formatting buffer.
template <class CharT, class CharTraits>
class basic_obufferstream :
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private basic_bufferbuf<CharT, CharTraits>,
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
   public std::basic_ostream<CharT, CharTraits>
{
   public:
   typedef typename std::basic_ios
      <CharT, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_bufferbuf<CharT, CharTraits>         bufferbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_ostream<char_type, CharTraits>  basic_ostream_t;
   bufferbuf_t &       get_buf()      {  return *this;  }
   const bufferbuf_t & get_buf() const{  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_obufferstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor.
   //!Does not throw.
   basic_obufferstream(std::ios_base::openmode mode = std::ios_base::out)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_ostream. The class will be initialized when
         //basic_ostream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
         bufferbuf_t(mode | std::ios_base::out)
      ,  basic_ostream_t(this)
      {}

   //!Constructor. Assigns formatting buffer.
   //!Does not throw.
   basic_obufferstream(CharT *buf, std::size_t length,
                       std::ios_base::openmode mode = std::ios_base::out)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_ostream. The class will be initialized when
         //basic_ostream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
         bufferbuf_t(buf, length, mode | std::ios_base::out)
      ,  basic_ostream_t(this)
      {}

   //!Move constructor. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_obufferstream(BOOST_RV_REF(basic_obufferstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  bufferbuf_t(boost::move(static_cast<basic_obufferstream&>(other).get_buf()))
      ,  basic_ostream_t(boost::move(static_cast<basic_ostream_t&>(other)))
   {  basic_ostream_t::set_rdbuf(&this->get_buf());  }
   #else
      :  bufferbuf_t(boost::move(static_cast<basic_obufferstream&>(other).get_buf()))
      ,  basic_ostream_t(this)
   {  dtl::ios_move_state(*this, static_cast<basic_obufferstream&>(other));  }
   #endif

   //!Move assignment. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_obufferstream &operator=(BOOST_RV_REF(basic_obufferstream) other)
   {
      basic_obufferstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_ostream_t::operator=(boost::move(static_cast<basic_ostream_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_obufferstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_ostream_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_obufferstream &x, basic_obufferstream &y)
   {  x.swap(y);  }

   ~basic_obufferstream(){}

   public:
   //!Returns the address of the stored
   //!stream buffer.
   basic_bufferbuf<CharT, CharTraits>* rdbuf() const
      { return const_cast<basic_bufferbuf<CharT, CharTraits>*>(&get_buf()); }

   //!Returns the pointer and size of the internal buffer.
   //!Does not throw.
   std::pair<CharT *, std::size_t> buffer() const
      { return get_buf().buffer(); }

   //!Returns the pointer and size of the written part of the buffer: in
   //!std::ios_base::out mode, from the start of the buffer to the current
   //!write position. Otherwise, the whole buffer. Like
   //!std::basic_spanstream::span(). Does not throw.
   std::pair<CharT *, std::size_t> written_buffer() const
      { return get_buf().written_buffer(); }

   //!Sets the underlying buffer to a new value. The write position goes to
   //!the start of the buffer, or to the end of the buffer in
   //!std::ios_base::ate mode. Does not throw.
   void buffer(CharT *buf, std::size_t length)
      {  get_buf().buffer(buf, length);  }
};


//!A basic_iostream class that uses a fixed size character buffer
//!as its formatting buffer.
template <class CharT, class CharTraits>
class basic_bufferstream :
   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private basic_bufferbuf<CharT, CharTraits>,
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED
   public std::basic_iostream<CharT, CharTraits>
{
   public:                         // Typedefs
   typedef typename std::basic_ios
      <CharT, CharTraits>::char_type          char_type;
   typedef typename std::basic_ios<char_type, CharTraits>::int_type     int_type;
   typedef typename std::basic_ios<char_type, CharTraits>::pos_type     pos_type;
   typedef typename std::basic_ios<char_type, CharTraits>::off_type     off_type;
   typedef typename std::basic_ios<char_type, CharTraits>::traits_type  traits_type;

   #if !defined(BOOST_INTERPROCESS_DOXYGEN_INVOKED)
   private:
   typedef basic_bufferbuf<CharT, CharTraits>         bufferbuf_t;
   typedef std::basic_ios<char_type, CharTraits>      basic_ios_t;
   typedef std::basic_iostream<char_type, CharTraits> basic_iostream_t;
   bufferbuf_t &       get_buf()      {  return *this;  }
   const bufferbuf_t & get_buf() const{  return *this;  }
   BOOST_MOVABLE_BUT_NOT_COPYABLE(basic_bufferstream)

   public:
   //The private stream buffer base has members with the same names:
   //select the members of the standard stream
   using basic_ios_t::getloc;
   using basic_ios_t::imbue;
   using basic_iostream_t::sync;
   #endif   //#ifndef BOOST_INTERPROCESS_DOXYGEN_INVOKED

   public:
   //!Constructor.
   //!Does not throw.
   basic_bufferstream(std::ios_base::openmode mode
                      = std::ios_base::in | std::ios_base::out)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_iostream. The class will be initialized when
         //basic_iostream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
         bufferbuf_t(mode)
      ,  basic_iostream_t(this)
      {}

   //!Constructor. Assigns formatting buffer.
   //!Does not throw.
   basic_bufferstream(CharT *buf, std::size_t length,
                      std::ios_base::openmode mode
                        = std::ios_base::in | std::ios_base::out)
      :  //basic_ios_t() is called first (leaving it uninitialized) as it's a
         //virtual base of basic_iostream. The class will be initialized when
         //basic_iostream is constructed calling basic_ios_t::init().
         //As bufferbuf_t's constructor does not throw there is no risk of
         //calling the basic_ios_t's destructor without calling basic_ios_t::init()
         bufferbuf_t(buf, length, mode)
      ,  basic_iostream_t(this)
      {}

   //!Move constructor. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_bufferstream(BOOST_RV_REF(basic_bufferstream) other)
   #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      :  bufferbuf_t(boost::move(static_cast<basic_bufferstream&>(other).get_buf()))
      ,  basic_iostream_t(boost::move(static_cast<basic_iostream_t&>(other)))
   {  basic_iostream_t::set_rdbuf(&this->get_buf());  }
   #else
      :  bufferbuf_t(boost::move(static_cast<basic_bufferstream&>(other).get_buf()))
      ,  basic_iostream_t(this)
   {  dtl::ios_move_state(*this, static_cast<basic_bufferstream&>(other));  }
   #endif

   //!Move assignment. Takes the buffer, the mode, the positions, the format
   //!and the stream state of other. other has no buffer after the call.
   //!Note: without C++11 standard streams, the format and the state are
   //!copied with copyfmt() and clear().
   basic_bufferstream &operator=(BOOST_RV_REF(basic_bufferstream) other)
   {
      basic_bufferstream &o = other;
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_iostream_t::operator=(boost::move(static_cast<basic_iostream_t&>(o)));
      #else
      dtl::ios_move_state(*this, o);
      #endif
      this->get_buf() = boost::move(o.get_buf());
      return *this;
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state with other.
   //!Note: without C++11 standard streams, the format and the state are
   //!exchanged with copyfmt() and clear().
   void swap(basic_bufferstream &other)
   {
      #if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)
      basic_iostream_t::swap(other);
      #else
      dtl::ios_swap_state(*this, other);
      #endif
      this->get_buf().swap(other.get_buf());
   }

   //!Swaps the buffer, the mode, the positions, the format and the stream
   //!state of x and y.
   friend void swap(basic_bufferstream &x, basic_bufferstream &y)
   {  x.swap(y);  }

   ~basic_bufferstream(){}

   public:
   //!Returns the address of the stored
   //!stream buffer.
   basic_bufferbuf<CharT, CharTraits>* rdbuf() const
      { return const_cast<basic_bufferbuf<CharT, CharTraits>*>(&get_buf()); }

   //!Returns the pointer and size of the internal buffer.
   //!Does not throw.
   std::pair<CharT *, std::size_t> buffer() const
      { return get_buf().buffer(); }

   //!Returns the pointer and size of the written part of the buffer: in
   //!std::ios_base::out mode, from the start of the buffer to the current
   //!write position. Otherwise, the whole buffer. Like
   //!std::basic_spanstream::span(). Does not throw.
   std::pair<CharT *, std::size_t> written_buffer() const
      { return get_buf().written_buffer(); }

   //!Sets the underlying buffer to a new value. The read position goes to
   //!the start of the buffer. The write position goes to the start of the
   //!buffer, or to the end of the buffer in std::ios_base::ate mode.
   //!Does not throw.
   void buffer(CharT *buf, std::size_t length)
      {  get_buf().buffer(buf, length);  }
};

//Some typedefs to simplify usage
typedef basic_bufferbuf<char>        bufferbuf;
typedef basic_bufferstream<char>     bufferstream;
typedef basic_ibufferstream<char>    ibufferstream;
typedef basic_obufferstream<char>    obufferstream;

typedef basic_bufferbuf<wchar_t>     wbufferbuf;
typedef basic_bufferstream<wchar_t>  wbufferstream;
typedef basic_ibufferstream<wchar_t> wibufferstream;
typedef basic_obufferstream<wchar_t> wobufferstream;


}} //namespace boost {  namespace interprocess {

#include <boost/interprocess/detail/config_end.hpp>

#endif /* BOOST_INTERPROCESS_BUFFERSTREAM_HPP */
