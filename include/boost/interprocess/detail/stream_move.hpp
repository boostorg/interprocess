//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_STREAM_MOVE_HPP
#define BOOST_INTERPROCESS_DETAIL_STREAM_MOVE_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <boost/interprocess/detail/config_begin.hpp>
#include <boost/interprocess/detail/workaround.hpp>
#include <ios>
#include <streambuf>

namespace boost {
namespace interprocess {
namespace ipcdetail {

#if !defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)

//Emulation of std::basic_ios::move() and std::basic_ios::swap() for standard
//libraries without them (C++03). The format (flags, width, precision, fill,
//locale, tie, iword/pword and the exception mask) is copied with copyfmt(),
//so registered callbacks receive erase_event and copyfmt_event. The stream
//buffer pointers are not changed.

//Copies the format and the state of src to dst. Throws std::ios_base::failure
//only if the state of src has a bit that is in its exception mask.
template<class CharT, class CharTraits>
void ios_move_state(std::basic_ios<CharT, CharTraits> &dst, const std::basic_ios<CharT, CharTraits> &src)
{
   if(&dst == &src)
      return;
   //A good state, so that copyfmt() does not throw when it sets the exception mask
   dst.clear();
   dst.copyfmt(src);
   dst.clear(src.rdstate());
}

//A stream buffer that does nothing, used by the temporary basic_ios of ios_swap_state
template<class CharT, class CharTraits>
class null_streambuf
   : public std::basic_streambuf<CharT, CharTraits>
{};

//Swaps the format and the state of x and y.
template<class CharT, class CharTraits>
void ios_swap_state(std::basic_ios<CharT, CharTraits> &x, std::basic_ios<CharT, CharTraits> &y)
{
   if(&x == &y)
      return;
   null_streambuf<CharT, CharTraits> buf;
   std::basic_ios<CharT, CharTraits> tmp(&buf);
   ipcdetail::ios_move_state(tmp, x);
   ipcdetail::ios_move_state(x, y);
   ipcdetail::ios_move_state(y, tmp);
}

#endif   //#if !defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS)

}  //namespace ipcdetail {
}  //namespace interprocess {
}  //namespace boost {

#include <boost/interprocess/detail/config_end.hpp>

#endif   //#ifndef BOOST_INTERPROCESS_DETAIL_STREAM_MOVE_HPP
