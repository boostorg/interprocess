//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2026. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

//This test applies the same random sequence of operations to an Interprocess
//stream and to a standard stream (the model) and checks that results, stream
//states and contents are equal after each operation:
// - basic_vectorstream is compared with std::stringstream.
// - basic_bufferstream is compared with C++23 std::spanstream. This part
//   does nothing if std::spanstream is not available.
#include <boost/config.hpp>
#if BOOST_CXX_VERSION >= 202002L
#include <version>
#endif

#include <boost/container/string.hpp>
#include <boost/container/vector.hpp>
#include <boost/interprocess/streams/vectorstream.hpp>
#include <boost/interprocess/streams/bufferstream.hpp>
#include <boost/move/utility_core.hpp>
#include <boost/move/adl_move_swap.hpp>
#include <sstream>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>

#if defined(__cpp_lib_spanstream)
#include <spanstream>
#include <span>
#endif

using namespace boost::interprocess;

namespace {

//Small deterministic generator, so that failures can be reproduced
class rand_gen
{
   public:
   explicit rand_gen(unsigned seed)
      : m_state(seed*2654435761u + 1u)
   {}

   //Returns a value in [0, n)
   unsigned next(unsigned n)
   {
      m_state = m_state*1103515245u + 12345u;
      return (m_state >> 8u) % n;
   }

   //Returns a value in [lo, hi]
   int range(int lo, int hi)
   {  return lo + int(this->next(unsigned(hi - lo + 1)));  }

   private:
   unsigned m_state;
};

enum operation
{  op_write, op_put, op_read, op_get, op_peek, op_putback, op_unget
,  op_seekg, op_seekp, op_tell, op_clear_state
   //basic_vectorstream only
,  op_content, op_reserve, op_swap
,  op_set_vector, op_move_set_vector, op_move_out_vector
,  op_extract_vector
   //basic_bufferstream only
,  op_buffer, op_written_buffer
   //Both
,  op_move_stream, op_swap_stream
,  op_count
};

const char *const op_names[op_count] =
{  "write", "put", "read", "get", "peek", "putback", "unget"
,  "seekg", "seekp", "tell", "clear_state"
,  "content", "reserve", "swap"
,  "set_vector", "move_set_vector", "move_out_vector"
,  "extract_vector"
,  "buffer", "written_buffer"
,  "move_stream", "swap_stream"
};

const unsigned MaxWrite = 40;
const unsigned MaxRead  = 64;

//Runs the random operations and checks the results. Derived must define:
// - bool apply(operation, Stream&, Model&): applies an operation to both
//   streams and returns false if the results are different.
// - bool equal_content(Stream&, Model&): compares the contents after each
//   operation.
template<class Derived, class Stream, class Model>
class model_test_base
{
   protected:
   model_test_base(const char *name, unsigned seed, std::ios_base::openmode mode)
      : m_gen(seed), m_name(name), m_mode(mode), m_seed(seed), m_step(0)
   {}

   int run_steps(Stream &s, Model &model, const operation *ops, std::size_t num_ops, int steps)
   {
      Derived &d = static_cast<Derived&>(*this);
      for(m_step = 0; m_step != steps; ++m_step){
         //Reads and seeks often fail, so clear the error state before most
         //operations to test more operations in a good stream
         if(!model.good() && m_gen.next(4u) != 0){
            this->apply_common(op_clear_state, s, model);
         }
         const operation op = ops[m_gen.next(unsigned(num_ops))];
         if(!d.apply(op, s, model)){
            return this->report(op, "different result");
         }
         if(s.rdstate() != model.rdstate()){
            return this->report(op, "different state");
         }
         if(!d.equal_content(s, model)){
            return this->report(op, "different content");
         }
      }
      return 0;
   }

   //Use op_count if the failure is not caused by an operation
   int report(operation op, const char *what)
   {
      std::printf( "%s failed: seed %u, mode %d, step %d, operation %s: %s\n"
                 , m_name, m_seed, int(m_mode), m_step
                 , op < op_count ? op_names[op] : "none", what);
      return 1;
   }

   //Random offset that can be outside the stream limits
   std::streamoff random_offset(std::size_t size)
   {
      const int isize = int(size);
      return std::streamoff(m_gen.range(-isize - 3, isize + 3));
   }

   std::ios_base::seekdir random_dir(bool allow_end)
   {
      switch(m_gen.next(allow_end ? 3u : 2u)){
         case 0:  return std::ios_base::beg;
         case 1:  return std::ios_base::cur;
         default: return std::ios_base::end;
      }
   }

   //Applies the operations that are equal for all streams
   bool apply_common(operation op, Stream &s, Model &model)
   {
      switch(op){
         case op_write:{
            char str[MaxWrite];
            const std::streamsize n = std::streamsize(m_gen.next(MaxWrite + 1u));
            for(std::streamsize i = 0; i != n; ++i){
               str[i] = char('A' + m_gen.next(26u));
            }
            s.write(str, n);
            model.write(str, n);
            return true;
         }
         case op_put:{
            const char c = char('A' + m_gen.next(26u));
            s.put(c);
            model.put(c);
            return true;
         }
         case op_read:{
            char buf1[MaxRead], buf2[MaxRead];
            const std::streamsize n = std::streamsize(m_gen.next(MaxRead));
            s.read(buf1, n);
            model.read(buf2, n);
            return s.gcount() == model.gcount() &&
                   std::memcmp(buf1, buf2, std::size_t(model.gcount())) == 0;
         }
         case op_get:{
            return s.get() == model.get();
         }
         case op_peek:{
            return s.peek() == model.peek();
         }
         case op_unget:{
            s.unget();
            model.unget();
            return true;
         }
         case op_clear_state:{
            //basic_vectorstream::clear() clears the vector, use clear(iostate)
            s.clear(std::ios_base::goodbit);
            model.clear();
            return true;
         }
         default:
            return false;
      }
   }

   rand_gen                m_gen;
   const char             *m_name;
   std::ios_base::openmode m_mode;
   unsigned                m_seed;
   int                     m_step;
};

//////////////////////////////////////////////////////////////////////////////
//
//    basic_vectorstream compared with std::stringstream
//
//////////////////////////////////////////////////////////////////////////////

template<class Vector>
Vector to_vector(const std::string &s)
{
   Vector v;
   for(std::size_t i = 0; i != s.size(); ++i){
      v.push_back(s[i]);
   }
   return v;
}

template<class Vector>
bool equal_vector(const Vector &v, const std::string &s)
{
   return v.size() == s.size() && (s.empty() || std::memcmp(&v[0], s.data(), s.size()) == 0);
}

//MSVC's std::stringbuf writes in input-only mode, but the standard says
//that overflow() fails, so writes are not tested in that mode with MSVC
#if defined(_MSVC_STL_VERSION)
const bool model_writes_in_input_only = true;
#else
const bool model_writes_in_input_only = false;
#endif

//libstdc++ < 6 loses the characters written after the end of the string
//(in its small buffer or in its capacity) when std::stringbuf is moved or
//swapped, so the model is moved or swapped only with other libraries.
#if defined(BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS) && \
    (!defined(BOOST_LIBSTDCXX_VERSION) || (BOOST_LIBSTDCXX_VERSION >= 60000))
#  define BOOST_INTERPROCESS_TEST_MOVE_STRINGSTREAM
#endif

template<class Vector>
class vector_model_test
   : public model_test_base< vector_model_test<Vector>
                           , basic_vectorstream<Vector>, std::stringstream>
{
   typedef basic_vectorstream<Vector>                                  stream_t;
   typedef model_test_base<vector_model_test, stream_t, std::stringstream> base_t;
   friend class model_test_base<vector_model_test, stream_t, std::stringstream>;

   public:
   vector_model_test(unsigned seed, std::ios_base::openmode mode)
      : base_t("vectorstream_model_test", seed, mode)
   {}

   int run(int steps)
   {
      static const operation ops[] =
      {  op_write, op_put, op_read, op_get, op_peek, op_putback, op_unget
      ,  op_seekg, op_seekp, op_tell, op_clear_state
      ,  op_content, op_reserve, op_swap
      ,  op_set_vector, op_move_set_vector, op_move_out_vector
      ,  op_extract_vector
      ,  op_move_stream, op_swap_stream
      };

      //Random initial content, lower case to be different from written characters
      std::string init;
      const int len = this->m_gen.range(0, 20);
      for(int i = 0; i != len; ++i){
         init.push_back(char('a' + this->m_gen.next(26u)));
      }
      std::stringstream model(init, this->m_mode);
      stream_t          vs(to_vector<Vector>(init), this->m_mode);

      if(this->run_steps(vs, model, ops, sizeof(ops)/sizeof(ops[0]), steps)){
         return 1;
      }
      if(!equal_vector(vs.vector(), model.str())){
         return this->report(op_count, "different final content");
      }
      return 0;
   }

   private:

   //written_buffer() does not change the stream, so the content is compared
   //after each operation. vector() is compared in op_content and at the end.
   bool equal_content(stream_t &vs, std::stringstream &model)
   {
      const std::pair<const char*, std::size_t> w = vs.written_buffer();
      const std::string s(model.str());
      return w.second == s.size() &&
             (s.empty() || std::memcmp(w.first, s.data(), s.size()) == 0);
   }

   bool apply(operation op, stream_t &vs, std::stringstream &model)
   {
      switch(op){
         case op_write:
         case op_put:{
            if(model_writes_in_input_only && !(this->m_mode & std::ios_base::out)){
               return true;
            }
            return this->apply_common(op, vs, model);
         }
         case op_putback:{
            //Same character or a different one
            const char c = this->m_gen.next(2u)
               ? char('A' + this->m_gen.next(26u))
               : char('a' + this->m_gen.next(26u));
            vs.putback(c);
            model.putback(c);
            return true;
         }
         case op_seekg:{
            //A sequence that is not open is not tested: basic_vectorbuf can
            //position it at 0 (like the standard says), libstdc++'s
            //std::stringbuf always fails.
            if(!(this->m_mode & std::ios_base::in)){
               return true;
            }
            const std::streamoff off = this->random_offset(model.str().size());
            const std::ios_base::seekdir dir = this->random_dir(true);
            vs.seekg(off, dir);
            model.seekg(off, dir);
            return true;
         }
         case op_seekp:{
            //See op_seekg
            if(!(this->m_mode & std::ios_base::out)){
               return true;
            }
            const std::streamoff off = this->random_offset(model.str().size());
            const std::ios_base::seekdir dir = this->random_dir(true);
            vs.seekp(off, dir);
            model.seekp(off, dir);
            return true;
         }
         case op_tell:{
            //See op_seekg
            if((this->m_mode & std::ios_base::in) && vs.tellg() != model.tellg()){
               return false;
            }
            if((this->m_mode & std::ios_base::out) && vs.tellp() != model.tellp()){
               return false;
            }
            return true;
         }
         case op_move_stream:{
            //Move to a temporary stream and back: vector, mode, positions
            //and state must not change. Without C++11 standard streams the
            //model does not move (see BOOST_INTERPROCESS_TEST_MOVE_STRINGSTREAM).
            //The moved-to stream must have the vector and the positions
            const Vector before(vs.vector());
            const std::streampos gpos = vs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in);
            const std::streampos ppos = vs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out);
            stream_t tmp(boost::move(vs));
            if(!(tmp.vector() == before) || !vs.vector().empty() ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in)  != gpos ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out) != ppos){
               return false;
            }
            vs = boost::move(tmp);
            #if defined(BOOST_INTERPROCESS_TEST_MOVE_STRINGSTREAM)
            std::stringstream mtmp(std::move(model));
            model = std::move(mtmp);
            #endif
            //The moved-from stream has an empty vector, basic_ios must use
            //the stream buffer of the new stream
            return tmp.vector().empty() &&
                   static_cast<std::iostream&>(vs).rdbuf() == vs.rdbuf() &&
                   static_cast<std::iostream&>(tmp).rdbuf() == tmp.rdbuf();
         }
         case op_swap_stream:{
            //Swap with an empty stream and back
            //After the first swap tmp must have the vector and the positions
            const Vector before(vs.vector());
            const std::streampos gpos = vs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in);
            const std::streampos ppos = vs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out);
            stream_t tmp;
            tmp.swap(vs);
            if(!(tmp.vector() == before) || !vs.vector().empty() ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in)  != gpos ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out) != ppos){
               return false;
            }
            boost::adl_move_swap(tmp, vs);
            #if defined(BOOST_INTERPROCESS_TEST_MOVE_STRINGSTREAM)
            std::stringstream mtmp;
            mtmp.swap(model);
            swap(mtmp, model);
            #endif
            return tmp.vector().empty();
         }
         case op_content:{
            return equal_vector(vs.vector(), model.str());
         }
         case op_extract_vector:{
            //Like std::move(model).str(): written characters, then an empty
            //stream with the positions at the start, as after str("")
            const Vector v(vs.extract_vector());
            const std::string s(model.str());
            model.str(std::string());
            return equal_vector(v, s);
         }
         case op_set_vector:
         case op_move_set_vector:{
            //Like str(s): new content, positions at the start (or at the
            //end for writes in app/ate modes)
            std::string s;
            const unsigned len = this->m_gen.next(20u);
            for(unsigned i = 0; i != len; ++i){
               s.push_back(char('a' + this->m_gen.next(26u)));
            }
            Vector v(to_vector<Vector>(s));
            if(op == op_set_vector){
               vs.vector(v);
               if(!equal_vector(v, s)){
                  return false;
               }
            }
            else{
               vs.vector(boost::move(v));
            }
            model.str(s);
            return true;
         }
         case op_move_out_vector:{
            //Like std::move(model).str() (C++20): the stream is empty after it.
            //The model uses str() and str("") because some standard libraries
            //(libstdc++ < 11, libc++ < 17) do not have the rvalue str() and
            //do not empty the stream.
            #if !defined(BOOST_NO_CXX11_RVALUE_REFERENCES) && !defined(BOOST_NO_CXX11_REF_QUALIFIERS)                 && (BOOST_CXX_VERSION >= 202002L)
            const Vector v(boost::move(vs).vector());
            const std::string s(model.str());
            model.str(std::string());
            return equal_vector(v, s);
            #else
            return true;
            #endif
         }
         case op_reserve:{
            //No change in the observable state
            vs.reserve(typename Vector::size_type(this->m_gen.next(200u)));
            return true;
         }
         case op_swap:{
            //Takes the content and gives it back, positions go to the
            //start (or to the end for the write position in app/ate modes),
            //like std::stringstream::str(const string&)
            Vector v;
            vs.swap_vector(v);
            if(!equal_vector(v, model.str())){
               return false;
            }
            vs.swap_vector(v);
            model.str(model.str());
            return true;
         }
         default:
            return this->apply_common(op, vs, model);
      }
   }
};

template<class Vector>
int vectorstream_model_test()
{
   const std::ios_base::openmode modes[] =
   {  std::ios_base::in | std::ios_base::out
   ,  std::ios_base::in | std::ios_base::out | std::ios_base::ate
   ,  std::ios_base::in | std::ios_base::out | std::ios_base::app
   ,  std::ios_base::in
   ,  std::ios_base::out
   ,  std::ios_base::out | std::ios_base::ate
   };
   for(std::size_t m = 0; m != sizeof(modes)/sizeof(modes[0]); ++m){
      for(unsigned seed = 0; seed != 200u; ++seed){
         vector_model_test<Vector> t(seed, modes[m]);
         if(t.run(300)){
            return 1;
         }
      }
   }
   return 0;
}

//////////////////////////////////////////////////////////////////////////////
//
//    basic_bufferstream compared with std::spanstream
//
//////////////////////////////////////////////////////////////////////////////

#if defined(__cpp_lib_spanstream)

const std::size_t MaxBufSize = 64;

class buffer_model_test
   : public model_test_base<buffer_model_test, bufferstream, std::spanstream>
{
   typedef model_test_base<buffer_model_test, bufferstream, std::spanstream> base_t;
   friend class model_test_base<buffer_model_test, bufferstream, std::spanstream>;

   public:
   buffer_model_test(unsigned seed, std::ios_base::openmode mode)
      : base_t("bufferstream_model_test", seed, mode), m_size(0)
   {}

   int run(int steps)
   {
      static const operation ops[] =
      {  op_write, op_put, op_read, op_get, op_peek, op_putback, op_unget
      ,  op_seekg, op_seekp, op_tell, op_clear_state
      ,  op_buffer, op_written_buffer
      ,  op_move_stream, op_swap_stream
      };

      //Random size and content, equal in both buffers
      m_size = std::size_t(m_gen.next(unsigned(MaxBufSize + 1u)));
      for(std::size_t i = 0; i != MaxBufSize; ++i){
         m_buf[i] = m_model_buf[i] = char('a' + m_gen.next(26u));
      }
      bufferstream    bs(m_buf, m_size, m_mode);
      std::spanstream model(std::span<char>(m_model_buf, m_size), m_mode);

      return this->run_steps(bs, model, ops, sizeof(ops)/sizeof(ops[0]), steps);
   }

   private:

   bool equal_content(bufferstream &, std::spanstream &)
   {  return std::memcmp(m_buf, m_model_buf, MaxBufSize) == 0;  }

   bool apply(operation op, bufferstream &bs, std::spanstream &model)
   {
      switch(op){
         case op_putback:{
            //Only the previous character (or any character at the start
            //of the buffer, where both fail), see the known differences
            //tellg() can set failbit, read the position from the stream buffer
            const std::streampos pos = model.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in);
            const char c = (pos > std::streampos(0))
               ? m_model_buf[std::size_t(std::streamoff(pos)) - 1u]
               : char('a' + m_gen.next(26u));
            bs.putback(c);
            model.putback(c);
            return true;
         }
         case op_seekg:{
            //A sequence that is not open can only be positioned at 0.
            const bool open = (m_mode & std::ios_base::in) != 0;
            const std::streamoff off = open ? this->random_offset(m_size) : 0;
            const std::ios_base::seekdir dir = this->random_dir(open);
            bs.seekg(off, dir);
            model.seekg(off, dir);
            return true;
         }
         case op_seekp:{
            //No std::ios_base::end, std::spanbuf uses the number of written
            //characters as the end. A sequence that is not open can only be
            //positioned at 0
            const bool open = (m_mode & std::ios_base::out) != 0;
            const std::streamoff off = open ? this->random_offset(m_size) : 0;
            const std::ios_base::seekdir dir = this->random_dir(false);
            bs.seekp(off, dir);
            model.seekp(off, dir);
            return true;
         }
         case op_tell:{
            return bs.tellg() == model.tellg() && bs.tellp() == model.tellp();
         }
         case op_buffer:{
            //New buffer (the same memory, a new size), positions go to the start
            //(or to the end for the write position in ate mode)
            m_size = std::size_t(m_gen.next(unsigned(MaxBufSize + 1u)));
            if(m_gen.next(2u)){
               bs.buffer(m_buf, m_size);
               model.span(std::span<char>(m_model_buf, m_size));
            }
            else if(bs.rdbuf()->pubsetbuf(m_buf, std::streamsize(m_size)) != bs.rdbuf() ||
                    model.rdbuf()->pubsetbuf(m_model_buf, std::streamsize(m_size)) != model.rdbuf()){
               return false;
            }
            return bs.buffer().first == m_buf && bs.buffer().second == m_size;
         }
         case op_move_stream:{
            //Move to a temporary stream and back: buffer, mode, positions
            //and state must not change
            //The moved-to stream must have the buffer and the positions
            const std::pair<char*, std::size_t> before = bs.written_buffer();
            const std::streampos gpos = bs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in);
            const std::streampos ppos = bs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out);
            bufferstream tmp(boost::move(bs));
            if(tmp.written_buffer() != before || bs.written_buffer().second != 0 ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in)  != gpos ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out) != ppos){
               return false;
            }
            bs = boost::move(tmp);
            std::spanstream mtmp(std::move(model));
            model = std::move(mtmp);
            //The moved-from stream has no buffer, basic_ios must use the
            //stream buffer of the new stream
            return tmp.written_buffer().second == 0 &&
                   static_cast<std::iostream&>(bs).rdbuf() == bs.rdbuf() &&
                   static_cast<std::iostream&>(tmp).rdbuf() == tmp.rdbuf();
         }
         case op_swap_stream:{
            //Swap with an empty stream and back
            //After the first swap tmp must have the buffer and the positions
            const std::pair<char*, std::size_t> before = bs.written_buffer();
            const std::streampos gpos = bs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in);
            const std::streampos ppos = bs.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out);
            bufferstream tmp;
            tmp.swap(bs);
            if(tmp.written_buffer() != before || bs.written_buffer().second != 0 ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::in)  != gpos ||
               tmp.rdbuf()->pubseekoff(0, std::ios_base::cur, std::ios_base::out) != ppos){
               return false;
            }
            boost::adl_move_swap(tmp, bs);
            std::spanstream mtmp(std::span<char>(), m_mode);
            mtmp.swap(model);
            swap(mtmp, model);
            return tmp.written_buffer().second == 0;
         }
         case op_written_buffer:{
            //Same offset and size as std::spanbuf::span()
            const std::pair<char*, std::size_t> w = bs.written_buffer();
            const std::span<char> s = model.span();
            return w.first - m_buf == s.data() - m_model_buf && w.second == s.size();
         }
         default:
            return this->apply_common(op, bs, model);
      }
   }

   std::size_t m_size;
   char        m_buf[MaxBufSize];
   char        m_model_buf[MaxBufSize];
};

int bufferstream_model_test()
{
   const std::ios_base::openmode modes[] =
   {  std::ios_base::in | std::ios_base::out
   ,  std::ios_base::in
   ,  std::ios_base::out
   ,  std::ios_base::in | std::ios_base::out | std::ios_base::ate
   ,  std::ios_base::out | std::ios_base::ate
   };
   for(std::size_t m = 0; m != sizeof(modes)/sizeof(modes[0]); ++m){
      for(unsigned seed = 0; seed != 500u; ++seed){
         buffer_model_test t(seed, modes[m]);
         if(t.run(300)){
            return 1;
         }
      }
   }
   return 0;
}

#else //#if defined(__cpp_lib_spanstream)

int bufferstream_model_test()
{
   return 0;
}

#endif   //#if defined(__cpp_lib_spanstream)

}  //namespace {

int main ()
{
   if(vectorstream_model_test<std::string>()){
      return 1;
   }
   if(vectorstream_model_test<std::vector<char> >()){
      return 1;
   }
   if(vectorstream_model_test<boost::container::string>()){
      return 1;
   }
   if(vectorstream_model_test<boost::container::vector<char> >()){
      return 1;
   }
   if(bufferstream_model_test()){
      return 1;
   }
   return 0;
}
