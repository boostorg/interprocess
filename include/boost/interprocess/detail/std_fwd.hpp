//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2014-2015. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////
#ifndef BOOST_INTERPROCESS_DETAIL_STD_FWD_HPP
#define BOOST_INTERPROCESS_DETAIL_STD_FWD_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

//////////////////////////////////////////////////////////////////////////////
//                        Standard predeclarations
//////////////////////////////////////////////////////////////////////////////

#include <boost/move/detail/std_ns_begin.hpp>
BOOST_MOVE_STD_NS_BEG

struct input_iterator_tag;
struct forward_iterator_tag;
struct bidirectional_iterator_tag;
struct random_access_iterator_tag;

template<class T>
struct char_traits;

//libstdc++ (new ABI) declares basic_string in the inline namespace __cxx11.
//_GLIBCXX_BEGIN_NAMESPACE_CXX11 reopens it without "inline", like libstdc++
//headers do. Clang warns about that outside system headers.
#if defined(BOOST_GNU_STDLIB) && defined(_GLIBCXX_BEGIN_NAMESPACE_CXX11)
#  define BOOST_INTERPROCESS_STD_FWD_GLIBCXX_CXX11
#  if defined(__clang__) && defined(__has_warning)
#     if __has_warning("-Winline-namespace-reopened-noninline")
#        define BOOST_INTERPROCESS_STD_FWD_CLANG_DIAG
#        pragma clang diagnostic push
#        pragma clang diagnostic ignored "-Winline-namespace-reopened-noninline"
#     endif
#  endif
_GLIBCXX_BEGIN_NAMESPACE_CXX11
#endif

template<class CharT, class Traits, class Allocator>
class basic_string;

#if defined(BOOST_INTERPROCESS_STD_FWD_GLIBCXX_CXX11)
_GLIBCXX_END_NAMESPACE_CXX11
#  if defined(BOOST_INTERPROCESS_STD_FWD_CLANG_DIAG)
#     pragma clang diagnostic pop
#     undef BOOST_INTERPROCESS_STD_FWD_CLANG_DIAG
#  endif
#  undef BOOST_INTERPROCESS_STD_FWD_GLIBCXX_CXX11
#endif

#if defined(BOOST_MSVC) && (BOOST_MSVC >= 1800) &&defined(BOOST_DINKUMWARE_STDLIB)
#define BOOST_INTERPROCESS_STD_FWD_MSVC_IOS_BUG
// Compiler bug workaround. Previous versions (<= VC11)
// used dummy virtual functions
#  pragma vtordisp(push, 2)
#endif

template<class CharT, class Traits>
class basic_ostream;

template<class CharT, class Traits>
class basic_istream;

#ifdef BOOST_INTERPROCESS_STD_FWD_MSVC_IOS_BUG
#  pragma vtordisp(pop)
#  undef BOOST_INTERPROCESS_STD_FWD_MSVC_IOS_BUG
#endif

BOOST_MOVE_STD_NS_END
#include <boost/move/detail/std_ns_end.hpp>

#endif //#ifndef BOOST_INTERPROCESS_DETAIL_STD_FWD_HPP
