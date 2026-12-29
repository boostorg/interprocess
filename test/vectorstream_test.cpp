//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2006-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/container/string.hpp>
#include <boost/container/vector.hpp>
#include <boost/interprocess/streams/vectorstream.hpp>
#include <boost/interprocess/streams/bufferstream.hpp>
#include <boost/move/utility_core.hpp>
#include <boost/move/adl_move_swap.hpp>
#include <sstream>
#include <cstring>
#include <locale>
#include <limits>
#include <vector>
#include <string>
#include <iostream>
#include <stdio.h>

namespace boost {
namespace interprocess {

//Force instantiations to catch compile-time errors
typedef boost::container::basic_string<char> my_string;
typedef basic_vectorstream<my_string > my_stringstream_t;
typedef boost::container::vector<char> my_vector;
typedef basic_vectorstream<my_vector>  my_vectorstream_t;
template class basic_vectorstream<my_string>;
template class basic_vectorstream<std::vector<char> >;

}}

using namespace boost::interprocess;

static int vectorstream_test()
{
   {  //Test high watermarking initialization
      my_stringstream_t my_stringstream;

      if(my_stringstream.tellg() != std::streampos(0)){
         return 1;
      }
      if(my_stringstream.tellp() != std::streampos(0)){
         return 1;
      }

      int a (0);
      my_stringstream << 11;
      my_stringstream >> a;
      if(a != 11)
         return 1;
   }
   {  //Test high watermarking initialization
      my_vectorstream_t my_stringstream;
      int a (0);
      my_stringstream << 13;
      my_stringstream >> a;
      if(a != 13)
         return 1;
   }

   //Pre-reserved string
   {
      my_stringstream_t my_stringstream;
      std::stringstream std_stringstream;
      std::string str1, str2, str3("testline:");
      int number1, number2;

      my_stringstream.reserve(10000);
      for(int i = 0; i < 100; ++i){
         my_stringstream  << "testline: " << i << std::endl;
         std_stringstream << "testline: " << i << std::endl;
      }

      if(std::strcmp(my_stringstream.vector().c_str(), std_stringstream.str().c_str()) != 0){
         return 1;
      }

      for(int i = 0; i < 100; ++i){
         my_stringstream  >> str1 >> number1;
         std_stringstream >> str2 >> number2;
         if((str1 != str2) || (str1 != str3)){
            return 1;
         }
         if((number1 != number2) || (number1 != i)){
            return 1;
         }
      }
   }
   //Pre-reserved vector
   {
      basic_vectorstream<std::vector<char> > my_vectorstream;
      std::vector<char> myvector;
      std::stringstream std_stringstream;
      std::string str1, str2, str3("testline:");
      int number1, number2;

      my_vectorstream.reserve(10000);
      for(int i = 0; i < 100; ++i){
         my_vectorstream  << "testline: " << i << std::endl;
         std_stringstream << "testline: " << i << std::endl;
      }
      //Add final null to form a c string
      my_vectorstream.swap_vector(myvector);
      myvector.push_back(0);
      if(std::strcmp(&(myvector[0]), std_stringstream.str().c_str()) != 0){
         return 1;
      }
      myvector.pop_back();
      my_vectorstream.swap_vector(myvector);
      for(int i = 0; i < 100; ++i){
         my_vectorstream  >> str1 >> number1;
         std_stringstream >> str2 >> number2;
         if((str1 != str2) || (str1 != str3)){
            return 1;
         }
         if((number1 != number2) || (number1 != i)){
            return 1;
         }
      }
   }

   //No pre-reserved or pre-reserved string
   {
      my_stringstream_t my_stringstream;
      std::stringstream std_stringstream;
      std::string str1, str2, str3("testline:");
      int number1, number2;

      for(int i = 0; i < 100; ++i){
         my_stringstream  << "testline: " << i << std::endl;
         std_stringstream << "testline: " << i << std::endl;
      }
      if(std::strcmp(my_stringstream.vector().c_str(), std_stringstream.str().c_str()) != 0){
         return 1;
      }
      for(int i = 0; i < 100; ++i){
         my_stringstream  >> str1 >> number1;
         std_stringstream >> str2 >> number2;
         if((str1 != str2) || (str1 != str3)){
            return 1;
         }
         if((number1 != number2) || (number1 != i)){
            return 1;
         }
      }
   }

   //Test seek
   {
      my_stringstream_t my_stringstream;
      my_stringstream << "ABCDEFGHIJKLM";
      my_stringstream.seekp(0);
      my_stringstream << "PQRST";
      boost::container::string s("PQRSTFGHIJKLM");
      if(s != my_stringstream.vector()){
         return 1;
      }
      my_stringstream.seekp(0, std::ios_base::end);
      my_stringstream << "NOPQRST";
      s ="PQRSTFGHIJKLMNOPQRST";
      if(s != my_stringstream.vector()){
         return 1;
      }
      int size = static_cast<int>(my_stringstream.vector().size());
      my_stringstream.seekp(-size, std::ios_base::cur);
      my_stringstream << "ABCDE";
      s ="ABCDEFGHIJKLMNOPQRST";
      if(s != my_stringstream.vector()){
         return 1;
      }
   }
   return 0;
}

template<class Vector>
static bool vector_equals(const Vector &v, const char *s)
{
   const std::size_t len = std::strlen(s);
   return v.size() == len && (len == 0 || std::memcmp(&v[0], s, len) == 0);
}

template<class Vector>
static int vectorstream_reserve_test()
{
   typedef basic_vectorstream<Vector>  vectorstream_t;
   typedef basic_ovectorstream<Vector> ovectorstream_t;

   {  //reserve before writing must not add characters
      vectorstream_t s;
      s.reserve(100);
      s << "abc";
      if(!vector_equals(s.vector(), "abc")){
         return 1;
      }
   }
   {  //reserve after writing must not add characters
      ovectorstream_t s;
      s << "abcdefghijklmnopqrstuvwxyz0123456789";
      s.reserve(1000);
      if(!vector_equals(s.vector(), "abcdefghijklmnopqrstuvwxyz0123456789")){
         return 1;
      }
      s << "ABC";
      if(!vector_equals(s.vector(), "abcdefghijklmnopqrstuvwxyz0123456789ABC")){
         return 1;
      }
   }
   {  //reserve keeps the read and write positions and the end of the stream
      vectorstream_t s;
      s << "abcdef";
      char c = 0;
      s.get(c);
      if(c != 'a'){
         return 1;
      }
      s.seekp(2);
      s.reserve(1000);
      if(s.tellp() != std::streampos(2) || s.tellg() != std::streampos(1)){
         return 1;
      }
      s << "C";
      s.get(c);
      if(c != 'b' || !vector_equals(s.vector(), "abCdef")){
         return 1;
      }
      s.seekg(-2, std::ios_base::end);
      s.get(c);
      if(c != 'e'){
         return 1;
      }
   }
   {  //reserve keeps the write position in ate mode
      Vector init;
      init.push_back('x');
      init.push_back('y');
      init.push_back('z');
      ovectorstream_t s(init, std::ios_base::out | std::ios_base::ate);
      s.reserve(1000);
      if(s.tellp() != std::streampos(3)){
         return 1;
      }
      s << "1";
      if(!vector_equals(s.vector(), "xyz1")){
         return 1;
      }
   }
   {  //reserve keeps the write position in app mode
      Vector init;
      init.push_back('x');
      vectorstream_t s(init, std::ios_base::in | std::ios_base::out | std::ios_base::app);
      s << "12";
      s.reserve(1000);
      if(s.tellp() != std::streampos(3)){
         return 1;
      }
      s << "3";
      if(!vector_equals(s.vector(), "x123")){
         return 1;
      }
   }
   {  //reserve after vector() must not add characters
      vectorstream_t s;
      s << "abc";
      if(!vector_equals(s.vector(), "abc")){
         return 1;
      }
      s.reserve(1000);
      s << "d";
      if(!vector_equals(s.vector(), "abcd")){
         return 1;
      }
   }
   return 0;
}

template<class Vector>
static int vectorstream_in_avail_test()
{
   typedef basic_vectorstream<Vector>  vectorstream_t;
   typedef basic_ivectorstream<Vector> ivectorstream_t;

   {  //Characters written without overflow() must be available for reading
      vectorstream_t s;
      s.reserve(100);
      s << "abcd";
      if(s.rdbuf()->in_avail() != 4){
         return 1;
      }
      char c = 0;
      s.get(c);
      s.get(c);
      if(c != 'b' || s.rdbuf()->in_avail() != 2){
         return 1;
      }
      //in_avail() calls showmanyc() only when the read area is empty, so
      //"ef" is available after "cd" is read (like std::stringstream)
      s << "ef";
      char buf[10];
      if(s.readsome(buf, 10) != 2 || std::memcmp(buf, "cd", 2) != 0){
         return 1;
      }
      if(s.readsome(buf, 10) != 2 || std::memcmp(buf, "ef", 2) != 0){
         return 1;
      }
      //At the end, nothing is available but the stream stays good
      if(s.rdbuf()->in_avail() != 0 || s.readsome(buf, 10) != 0 || !s.good()){
         return 1;
      }
   }
   {  //Input-only stream
      Vector init;
      init.push_back('x');
      init.push_back('y');
      ivectorstream_t s;
      s.swap_vector(init);
      if(s.rdbuf()->in_avail() != 2){
         return 1;
      }
   }
   {  //Empty input-only stream
      ivectorstream_t s;
      if(s.rdbuf()->in_avail() != 0){
         return 1;
      }
   }
   return 0;
}

template<class Vector>
static Vector make_vector(const char *s)
{
   Vector v;
   for(; *s; ++s){
      v.push_back(*s);
   }
   return v;
}

template<class Vector>
static int vectorstream_param_ctor_test()
{
   {  //Input-only stream constructed from a vector
      basic_ivectorstream<Vector> s(make_vector<Vector>("12 34"));
      int a = 0, b = 0;
      s >> a >> b;
      if(a != 12 || b != 34 || s.fail()){
         return 1;
      }
   }
   {  //Output-only stream constructed from a vector: writes start at the beginning
      basic_ovectorstream<Vector> s(make_vector<Vector>("xyz"));
      s << "a";
      if(!vector_equals(s.vector(), "ayz") || s.fail()){
         return 1;
      }
   }
   {  //Input/output stream constructed from a vector
      basic_vectorstream<Vector> s(make_vector<Vector>("56 "));
      int a = 0;
      s >> a;
      s << "7";
      if(a != 56 || !vector_equals(s.vector(), "76 ") || s.fail()){
         return 1;
      }
   }
   return 0;
}

//A facet that makes the test locale different from the classic locale
struct test_numpunct
   : std::numpunct<char>
{
   protected:
   char do_decimal_point() const BOOST_OVERRIDE { return ','; }
};

//getloc(), imbue() and clear(state) are the members of the standard stream,
//not of the private stream buffer base
template<class Stream>
static bool stream_names_test(Stream &s)
{
   const std::locale loc(std::locale::classic(), new test_numpunct);
   s.imbue(loc);
   if(!(s.getloc() == loc) || !(s.rdbuf()->getloc() == loc)){
      return false;
   }
   s.clear(std::ios_base::badbit);
   if(!s.bad()){
      return false;
   }
   s.clear(std::ios_base::goodbit);
   return s.good();
}

//Input streams also have sync() of std::basic_istream
template<class Stream>
static bool istream_names_test(Stream &s)
{  return stream_names_test(s) && s.sync() == 0;  }

template<class Vector>
static int vectorstream_names_test()
{
   basic_ivectorstream<Vector> is;
   basic_ovectorstream<Vector> os;
   basic_vectorstream<Vector>  ios;
   if(!istream_names_test(is) || !stream_names_test(os) || !istream_names_test(ios)){
      return 1;
   }
   //clear() empties the vector and does not change the error state
   os << "abc";
   os.clear();
   if(!os.vector().empty() || !os.good()){
      return 1;
   }
   return 0;
}

template<class Pair>
static bool pair_equals(const Pair &p, const char *s)
{
   const std::size_t len = std::strlen(s);
   return p.second == len && (len == 0 || std::memcmp(p.first, s, len) == 0);
}

//written_buffer() returns the written characters, like
//std::basic_stringbuf::view(), and does not change the vector
template<class Vector>
static int vectorstream_written_buffer_test()
{
   {  //Empty stream
      basic_ovectorstream<Vector> os;
      if(os.written_buffer().second != 0){
         return 1;
      }
   }
   {  //Output: the end is the high water mark, not the write position
      basic_ovectorstream<Vector> os;
      os << "abcdef";
      if(!pair_equals(os.written_buffer(), "abcdef")){
         return 1;
      }
      os.seekp(2);
      if(!pair_equals(os.written_buffer(), "abcdef")){
         return 1;
      }
      os << "X";
      if(!pair_equals(os.written_buffer(), "abXdef") ||
         !vector_equals(os.vector(), "abXdef")){
         return 1;
      }
   }
   {  //Input and output with initial content: the initial size is written
      basic_vectorstream<Vector> ios(make_vector<Vector>("hello"));
      ios << "HE";
      if(!pair_equals(ios.written_buffer(), "HEllo")){
         return 1;
      }
   }
   {  //Input only: the whole vector
      basic_ivectorstream<Vector> is(make_vector<Vector>("xyz"));
      char c;
      is >> c;
      if(!pair_equals(is.written_buffer(), "xyz")){
         return 1;
      }
   }
   return 0;
}

//vector() returns a copy, vector(v) sets the content and, with rvalue
//reference qualifiers, std::move(stream).vector() moves the vector out, like
//str(), str(s) and std::move(stream).str() of std::basic_stringstream.
template<class Vector>
static int vectorstream_vector_test()
{
   {  //Copy: later writes do not change it
      basic_ovectorstream<Vector> os;
      os << "abc";
      const Vector v(os.vector());
      os << "d";
      const basic_ovectorstream<Vector> &cos = os;
      if(!vector_equals(v, "abc") || !vector_equals(cos.vector(), "abcd")){
         return 1;
      }
   }
   {  //Set a copy: the write position goes to the start...
      const Vector src(make_vector<Vector>("hello"));
      basic_ovectorstream<Vector> os;
      os << "previous content";
      os.vector(src);
      os << "J";
      if(!vector_equals(src, "hello") || !vector_equals(os.vector(), "Jello")){
         return 1;
      }
      //...or to the end in ate mode
      basic_ovectorstream<Vector> ate_os(std::ios_base::out | std::ios_base::ate);
      ate_os.vector(src);
      ate_os << "!";
      if(!vector_equals(ate_os.vector(), "hello!")){
         return 1;
      }
   }
   {  //Set moving the vector, then read it
      Vector src(make_vector<Vector>("12 34"));
      basic_ivectorstream<Vector> is;
      is.vector(boost::move(src));
      int i = 0, j = 0;
      is >> i >> j;
      if(i != 12 || j != 34 || !vector_equals(is.vector(), "12 34")){
         return 1;
      }
   }
   {  //Extract: the stream is empty after it. A long content, so that the
      //characters are not in a small buffer of the vector object
      basic_vectorstream<Vector> s;
      s << "extracted content that is not short";
      const char *const data = s.written_buffer().first;
      const Vector v(s.extract_vector());
      if(!vector_equals(v, "extracted content that is not short") ||
         s.written_buffer().second != 0){
         return 1;
      }
      //The characters are not copied (in C++03 this needs NRVO for
      //standard containers, which all tested compilers do)
      if(&v[0] != data){
         return 1;
      }
      s << "y";
      if(!vector_equals(s.vector(), "y")){
         return 1;
      }
   }
   #if !defined(BOOST_NO_CXX11_RVALUE_REFERENCES) && !defined(BOOST_NO_CXX11_REF_QUALIFIERS)
   {  //Move out: the stream is empty and can be used again
      basic_vectorstream<Vector> s;
      s << "moved out";
      const Vector v(boost::move(s).vector());
      if(!vector_equals(v, "moved out") || s.written_buffer().second != 0){
         return 1;
      }
      s << "x";
      if(!vector_equals(s.vector(), "x")){
         return 1;
      }
      basic_ivectorstream<Vector> is(make_vector<Vector>("xyz"));
      char c;
      is >> c;
      const Vector w(boost::move(is).vector());
      if(!vector_equals(w, "xyz") || is.written_buffer().second != 0 || (is >> c)){
         return 1;
      }
   }
   #endif
   return 0;
}

//Move and swap keep the vector, the positions, the format and the state.
//The moved-from stream has an empty vector. Short contents test strings
//with small buffer optimization, where the characters move to a new address.
template<class Vector>
static int vectorstream_move_test()
{
   typedef basic_vectorstream<Vector>  vectorstream_t;
   typedef basic_ovectorstream<Vector> ovectorstream_t;
   typedef basic_ivectorstream<Vector> ivectorstream_t;
   {  //Move constructor and move assignment
      vectorstream_t a(make_vector<Vector>("12 34"));
      int i = 0;
      a >> i;
      a << "9";
      a.precision(3);
      vectorstream_t b(boost::move(a));
      if(b.tellg() != std::streampos(2) || b.tellp() != std::streampos(1) ||
         b.precision() != 3 || !a.vector().empty() ||
         static_cast<std::iostream&>(b).rdbuf() != b.rdbuf()){
         return 1;
      }
      b >> i;
      if(i != 34 || !vector_equals(b.vector(), "92 34")){
         return 1;
      }
      b >> i;
      if(!b.fail()){
         return 1;
      }
      a = boost::move(b);
      if(!a.fail() || !vector_equals(a.vector(), "92 34") || !b.vector().empty() ||
         static_cast<std::iostream&>(a).rdbuf() != a.rdbuf()){
         return 1;
      }
   }
   {  //Swap
      ovectorstream_t a;
      a << "XY";
      a.setstate(std::ios_base::eofbit);
      ovectorstream_t b;
      b.width(7);
      boost::adl_move_swap(a, b);
      if(!vector_equals(b.vector(), "XY") || !b.eof() || a.width() != 7 ||
         !a.vector().empty() || !a.good()){
         return 1;
      }
      b.clear(std::ios_base::goodbit);
      b << "Z";
      a.swap(b);
      if(!vector_equals(a.vector(), "XYZ") || b.width() != 7){
         return 1;
      }
   }
   {  //Input stream and stream buffer
      ivectorstream_t a(make_vector<Vector>("12"));
      ivectorstream_t b(boost::move(a));
      int i = 0;
      b >> i;
      if(i != 12 || !a.vector().empty()){
         return 1;
      }
      basic_vectorbuf<Vector> x(make_vector<Vector>("ab"));
      x.sbumpc();
      basic_vectorbuf<Vector> y(boost::move(x));
      if(y.sgetc() != 'b' || !x.vector().empty()){
         return 1;
      }
      boost::adl_move_swap(x, y);
      if(x.sgetc() != 'b' || !y.vector().empty()){
         return 1;
      }
   }
   return 0;
}

//A reserve() that throws must not change the stream
static int vectorstream_reserve_throw_test()
{
   typedef std::vector<char> vector_t;
   basic_vectorstream<vector_t> vs;
   vs.reserve(100u);
   vs << "abc";
   bool thrown = false;
   BOOST_INTERPROCESS_TRY{
      vs.reserve(vector_t::size_type(-1));
   }
   BOOST_INTERPROCESS_CATCH(...){
      thrown = true;
   } BOOST_INTERPROCESS_CATCH_END
   if(!thrown)
      return 1;
   //Write in the free capacity, then more characters than the free capacity
   vs << "def";
   const std::string more(1000u, 'x');
   vs << more;
   const vector_t v = vs.extract_vector();
   if(v.size() != 1006u || std::memcmp(&v[0], "abcdef", 6u) != 0 ||
      std::memcmp(&v[6], more.data(), more.size()) != 0)
      return 1;
   return 0;
}

//Very large offsets must fail without overflow
static int vectorstream_seekoff_overflow_test()
{
   basic_vectorbuf<std::string> sb;
   sb.sputn("0123456789", 10);
   const std::streamoff max_off = (std::numeric_limits<std::streamoff>::max)();
   if(sb.pubseekoff(max_off, std::ios_base::cur, std::ios_base::out) != std::streampos(std::streamoff(-1)))
      return 1;
   if(sb.pubseekoff(max_off, std::ios_base::end, std::ios_base::out) != std::streampos(std::streamoff(-1)))
      return 1;
   return 0;
}

int main ()
{
   if(vectorstream_vector_test<std::string>()){
      return 1;
   }
   if(vectorstream_vector_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_vector_test<my_string>()){
      return 1;
   }
   if(vectorstream_vector_test<my_vector>()){
      return 1;
   }
   if(vectorstream_written_buffer_test<std::string>()){
      return 1;
   }
   if(vectorstream_written_buffer_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_written_buffer_test<my_string>()){
      return 1;
   }
   if(vectorstream_written_buffer_test<my_vector>()){
      return 1;
   }
   if(vectorstream_names_test<std::string>()){
      return 1;
   }
   if(vectorstream_names_test<my_vector>()){
      return 1;
   }
   if(vectorstream_move_test<std::string>()){
      return 1;
   }
   if(vectorstream_move_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_move_test<my_string>()){
      return 1;
   }
   if(vectorstream_move_test<my_vector>()){
      return 1;
   }
   if(vectorstream_test()){
      return 1;
   }
   if(vectorstream_reserve_test<std::string>()){
      return 1;
   }
   if(vectorstream_reserve_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_reserve_test<my_string>()){
      return 1;
   }
   if(vectorstream_reserve_test<my_vector>()){
      return 1;
   }
   if(vectorstream_in_avail_test<std::string>()){
      return 1;
   }
   if(vectorstream_in_avail_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_in_avail_test<my_string>()){
      return 1;
   }
   if(vectorstream_in_avail_test<my_vector>()){
      return 1;
   }
   if(vectorstream_param_ctor_test<std::string>()){
      return 1;
   }
   if(vectorstream_param_ctor_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_param_ctor_test<my_string>()){
      return 1;
   }
   if(vectorstream_param_ctor_test<my_vector>()){
      return 1;
   }
   if(vectorstream_reserve_throw_test()){
      return 1;
   }
   if(vectorstream_seekoff_overflow_test()){
      return 1;
   }
   return 0;
}
