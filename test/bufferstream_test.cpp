//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2006-2012. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#include <boost/interprocess/streams/bufferstream.hpp>
#include <boost/move/utility_core.hpp>
#include <boost/move/adl_move_swap.hpp>
#include <sstream>
#include <cstring>
#include <locale>
#include <limits>

namespace boost{
namespace interprocess{

//Force instantiations to catch compile-time errors
template class basic_bufferbuf<char>;
template class basic_bufferstream<char>;
template class basic_ibufferstream<char>;
template class basic_obufferstream<char>;

}}

using namespace boost::interprocess;

static int bufferstream_test()
{
   //Static big enough buffer
   {
      const int BufSize = 10001;
      //This will be zero-initialized
      static char buffer [BufSize];
      bufferstream bufstream;
      if(bufstream.tellg() != std::streampos(0)){
         return 1;
      }
      if(bufstream.tellp() != std::streampos(0)){
         return 1;
      }
      std::stringstream std_stringstream;
      std::string str1, str2, str3("testline:");
      int number1, number2;

      //Make sure we have null in the last byte
      bufstream.buffer(buffer, BufSize-1);
      for(int i = 0; i < 100; ++i){
         bufstream         << "testline: " << i << std::endl;
         std_stringstream  << "testline: " << i << std::endl;
      }

      if(std::strcmp(buffer, std_stringstream.str().c_str()) != 0){
         return 1;
      }

      //We shouldn't have reached the end of the buffer writing
      if(bufstream.bad()){
         return 1;
      }

      bufstream.buffer(buffer, BufSize-1);
      for(int i = 0; i < 100; ++i){
         bufstream         >> str1 >> number1;
         std_stringstream  >> str2 >> number2;
         if((str1 != str2) || (str1 != str3)){
            return 1;
         }
         if((number1 != number2) || (number1 != i)){
            return 1;
         }
      }
      //We shouldn't have reached the end of the buffer reading
      if(bufstream.eof()){
         return 1;
      }
   }

   //Static small buffer. Check if buffer
   //overflow protection works.
   {
      const int BufSize = 101;
      //This will be zero-initialized
      static char buffer [BufSize];
      bufferstream bufstream;
      std::stringstream std_stringstream;
      std::string str1;
      int number1;

      //Make sure we have null in the last byte
      bufstream.buffer(buffer, BufSize-1);
      for(int i = 0; i < 100; ++i){
         bufstream         << "testline: " << i << std::endl;
         std_stringstream  << "testline: " << i << std::endl;
      }

      //Contents should be different
      if(std::strcmp(buffer, std_stringstream.str().c_str()) == 0){
         return 1;
      }
      //The stream shouldn't be in good health
      if(bufstream.good()){
         return 1;
      }
         //The bad flag should be active. This indicates overflow attempt
      if(!bufstream.bad()){
         return 1;
      }

      //Now let's test read overflow
      bufstream.clear();
      bufstream.buffer(buffer, BufSize-1);
      for(int i = 0; i < 100; ++i){
         bufstream         >> str1 >> number1;
      }
      //The stream shouldn't be in good health
      if(bufstream.good()){
         return 1;
      }
      //The eof flag indicates we have reached the end of the
      //buffer while reading
      if(!bufstream.eof()){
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

static int bufferstream_names_test()
{
   char buf[8] = {};
   ibufferstream is(buf, sizeof(buf));
   obufferstream os(buf, sizeof(buf));
   bufferstream ios(buf, sizeof(buf));
   if(!istream_names_test(is) || !stream_names_test(os) || !istream_names_test(ios)){
      return 1;
   }
   return 0;
}

//Move and swap keep the buffer, the positions, the format and the state.
//The moved-from stream has no buffer.
static int bufferstream_move_test()
{
   char buf1[] = "12 34 56";
   char buf2[] = "abcdef";
   {  //Move constructor and move assignment
      bufferstream a(buf1, 8);
      int i = 0;
      a >> i;
      a.precision(3);
      a.setf(std::ios_base::hex, std::ios_base::basefield);
      bufferstream b(boost::move(a));
      if(b.buffer().first != buf1 || b.tellg() != std::streampos(2) ||
         b.precision() != 3 || (b.flags() & std::ios_base::hex) == 0 ||
         a.buffer().first != 0 || a.buffer().second != 0){
         return 1;
      }
      //basic_ios must use the stream buffer of b
      if(static_cast<std::iostream&>(b).rdbuf() != b.rdbuf()){
         return 1;
      }
      b.setf(std::ios_base::dec, std::ios_base::basefield);
      b >> i;
      if(i != 34){
         return 1;
      }
      b >> i >> i;
      if(!b.fail()){
         return 1;
      }
      a = boost::move(b);
      if(a.buffer().first != buf1 || !a.fail() || b.buffer().first != 0 ||
         static_cast<std::iostream&>(a).rdbuf() != a.rdbuf()){
         return 1;
      }
   }
   {  //Swap
      obufferstream a(buf2, 6);
      a << "XY";
      a.setstate(std::ios_base::eofbit);
      obufferstream b;
      b.width(7);
      boost::adl_move_swap(a, b);
      if(b.buffer().first != buf2 || b.written_buffer().second != 2 ||
         !b.eof() || a.width() != 7 || a.buffer().first != 0 || !a.good()){
         return 1;
      }
      b.clear();
      b << "Z";
      if(std::memcmp(buf2, "XYZdef", 6) != 0){
         return 1;
      }
      a.swap(b);
      if(a.written_buffer().second != 3 || b.width() != 7){
         return 1;
      }
   }
   {  //Input stream and stream buffer
      ibufferstream a(buf1, 8);
      ibufferstream b(boost::move(a));
      int i = 0;
      b >> i;
      if(i != 12 || a.buffer().first != 0){
         return 1;
      }
      bufferbuf x(buf2, 6);
      bufferbuf y(boost::move(x));
      if(y.sgetc() != 'X' || x.buffer().first != 0){
         return 1;
      }
      boost::adl_move_swap(x, y);
      if(x.sgetc() != 'X' || y.buffer().first != 0){
         return 1;
      }
   }
   return 0;
}

//Very large offsets must fail without overflow
static int bufferstream_seekoff_overflow_test()
{
   char buf[10];
   bufferbuf sb(buf, sizeof(buf));
   if(sb.pubseekoff(5, std::ios_base::beg) != std::streampos(5))
      return 1;
   const std::streamoff max_off = (std::numeric_limits<std::streamoff>::max)();
   if(sb.pubseekoff(max_off, std::ios_base::cur) != std::streampos(std::streamoff(-1)))
      return 1;
   if(sb.pubseekoff(max_off, std::ios_base::end) != std::streampos(std::streamoff(-1)))
      return 1;
   return 0;
}

int main ()
{
   if(bufferstream_names_test()){
      return 1;
   }
   if(bufferstream_move_test()){
      return 1;
   }
   if(bufferstream_test()){
      return 1;
   }
   if(bufferstream_seekoff_overflow_test()){
      return 1;
   }
   return 0;
}

