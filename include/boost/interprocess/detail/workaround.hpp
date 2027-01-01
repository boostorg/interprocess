//////////////////////////////////////////////////////////////////////////////
//
// (C) Copyright Ion Gaztanaga 2005-2015. Distributed under the Boost
// Software License, Version 1.0. (See accompanying file
// LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// See http://www.boost.org/libs/interprocess for documentation.
//
//////////////////////////////////////////////////////////////////////////////

#ifndef BOOST_INTERPROCESS_DETAIL_WORKAROUND_HPP
#define BOOST_INTERPROCESS_DETAIL_WORKAROUND_HPP

#ifndef BOOST_CONFIG_HPP
#  include <boost/config.hpp>
#endif
#
#if defined(BOOST_HAS_PRAGMA_ONCE)
#  pragma once
#endif

#include <limits.h>  //ULONG_MAX

#if defined(BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION) && defined(BOOST_INTERPROCESS_FORCE_GENERIC_EMULATION) 
#error "BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION && BOOST_INTERPROCESS_FORCE_GENERIC_EMULATION can't be defined at the same time"
#endif

//BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION is EXPERIMENTAL and NOT ABI STABLE: on Windows
//it uses native kernel objects for process-shared synchronization primitives. The layout and
//the kernel object names can change between versions. All modules and processes sharing
//synchronization primitives must use the same value and the same Boost version.
//#define BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION

#if !defined(__CYGWIN__) && (defined(_WIN32) || defined(__WIN32__) || defined(WIN32))
   #define BOOST_INTERPROCESS_WINDOWS
   #if !defined(BOOST_INTERPROCESS_FORCE_NATIVE_EMULATION) && !defined(BOOST_INTERPROCESS_FORCE_GENERIC_EMULATION)
      #define BOOST_INTERPROCESS_FORCE_GENERIC_EMULATION
   #endif
   #define BOOST_INTERPROCESS_HAS_KERNEL_BOOTTIME
#else
   #include <unistd.h>

   #if defined (__CYGWIN__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200112L))
   #error "Error: Compiling on Cygwin without POSIX is not supported. Please define _XOPEN_SOURCE >= 600 or _POSIX_C_SOURCE >= 200112 when compiling"
   #endif

   //////////////////////////////////////////////////////
   //Check for XSI shared memory objects. They are available in nearly all UNIX platforms
   //////////////////////////////////////////////////////
   #if !defined(__QNXNTO__) && !defined(__ANDROID__) && !defined(__HAIKU__) && !defined(__VXWORKS__) && !defined(__EMSCRIPTEN__)
      #define BOOST_INTERPROCESS_XSI_SHARED_MEMORY_OBJECTS
   #endif

   //////////////////////////////////////////////////////
   // From SUSv3/UNIX 98, pthread_mutexattr_settype is mandatory
   //////////////////////////////////////////////////////
   #if defined(_XOPEN_UNIX) && ((_XOPEN_VERSION + 0) >= 500)
      #define BOOST_INTERPROCESS_POSIX_RECURSIVE_MUTEXES
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_THREAD_PROCESS_SHARED (POSIX.1b/POSIX.4)
   //////////////////////////////////////////////////////
   #if defined(_POSIX_THREAD_PROCESS_SHARED) && ((_POSIX_THREAD_PROCESS_SHARED + 0) > 0)
      //Cygwin defines _POSIX_THREAD_PROCESS_SHARED but does not implement it.
      #if defined(__CYGWIN__)
         #define BOOST_INTERPROCESS_BUGGY_POSIX_PROCESS_SHARED
      #elif defined(__APPLE__)
         //The pthreads implementation of darwin stores a pointer to a mutex inside the condition
         //structure so real sharing between processes is broken. See:
         //https://opensource.apple.com/source/libpthread/libpthread-301.30.1/src/pthread_cond.c.auto.html
         //in method pthread_cond_wait
         #define BOOST_INTERPROCESS_BUGGY_POSIX_PROCESS_SHARED
      #elif defined(__FreeBSD__)
         //The FreeBSD implementation is not workable for Interprocess as data structures
         //hold raw pointers and even "kern.ipc.umtx_vnode_persistent" does not solve this issue
         //because de vnode will be recycled anyway since it is only useful when:
         // - Multiple processes have the file mapped **simultaneously**
         // - The kernel needs to coordinate their wait queues
         //See (https://man.freebsd.org/cgi/man.cgi?query=libthr) for details
         #define BOOST_INTERPROCESS_BUGGY_POSIX_PROCESS_SHARED
      #endif

      //If buggy _POSIX_THREAD_PROCESS_SHARED is detected avoid using it
      #if defined(BOOST_INTERPROCESS_BUGGY_POSIX_PROCESS_SHARED)
         #undef BOOST_INTERPROCESS_BUGGY_POSIX_PROCESS_SHARED
      #else
         #define BOOST_INTERPROCESS_POSIX_PROCESS_SHARED
      #endif
   #endif

   //////////////////////////////////////////////////////
   //    BOOST_INTERPROCESS_POSIX_ROBUST_MUTEXES
   //////////////////////////////////////////////////////
   #if ( defined(_XOPEN_SOURCE) && (_XOPEN_SOURCE >= 700) ) || ( defined(_POSIX_C_SOURCE) && (_POSIX_C_SOURCE >= 200809L) )
      #define BOOST_INTERPROCESS_POSIX_ROBUST_MUTEXES
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_SHARED_MEMORY_OBJECTS (POSIX.1b/POSIX.4)
   //////////////////////////////////////////////////////
   #if ( defined(_POSIX_SHARED_MEMORY_OBJECTS) && ((_POSIX_SHARED_MEMORY_OBJECTS + 0) > 0) ) ||\
         (defined(__vms) && __CRTL_VER >= 70200000)
      #define BOOST_INTERPROCESS_POSIX_SHARED_MEMORY_OBJECTS
      //Some systems have filesystem-based resources, so the
      //portable "/shmname" format does not work due to permission issues
      //For those systems we need to form a path to a temporary directory:
      //          hp-ux               tru64               vms               freebsd
      #if defined(__hpux) || defined(__osf__) || defined(__vms) || (defined(__FreeBSD__) && (__FreeBSD__ < 7))
         #define BOOST_INTERPROCESS_FILESYSTEM_BASED_POSIX_SHARED_MEMORY
      //Some systems have "jailed" environments where shm usage is restricted at runtime
      //and temporary file based shm is possible in those executions.
      #elif defined(__FreeBSD__)
         #define BOOST_INTERPROCESS_RUNTIME_FILESYSTEM_BASED_POSIX_SHARED_MEMORY
      #endif
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_MAPPED_FILES (POSIX.1b/POSIX.4)
   //////////////////////////////////////////////////////
   #if defined(_POSIX_MAPPED_FILES) && ((_POSIX_MAPPED_FILES + 0) > 0)
      #define BOOST_INTERPROCESS_POSIX_MAPPED_FILES
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_SEMAPHORES (POSIX.1b/POSIX.4)
   //////////////////////////////////////////////////////
   #if ( defined(_POSIX_SEMAPHORES) && ((_POSIX_SEMAPHORES + 0) > 0) ) ||\
       ( defined(__FreeBSD__) && (__FreeBSD__ >= 4)) || \
         defined(__APPLE__)
      #define BOOST_INTERPROCESS_POSIX_NAMED_SEMAPHORES
      //MacOsX declares _POSIX_SEMAPHORES but sem_init returns ENOSYS
      #if !defined(__APPLE__)
         #define BOOST_INTERPROCESS_POSIX_UNNAMED_SEMAPHORES
      #endif
      #if defined(__osf__) || defined(__vms)
         #define BOOST_INTERPROCESS_FILESYSTEM_BASED_POSIX_SEMAPHORES
      #endif
   #endif

   //////////////////////////////////////////////////////
   // Application group qualified POSIX names (Apple platforms)
   //////////////////////////////////////////////////////
   //Sandboxed Apple applications must name POSIX shared memory objects and POSIX
   //named semaphores "<application group identifier>/<name>". The leading slash used
   //by the portable POSIX form is rejected by the sandbox and Darwin does not require
   //it (the kernel only enforces it when PSXSEM_NAME_RESTRICT is enabled, which is not
   //the case in shipping systems). When this macro is defined, a name that already
   //contains a separator is considered already qualified and is passed to
   //shm_open/sem_open verbatim.
   #if defined(__APPLE__)
      #define BOOST_INTERPROCESS_POSIX_APP_GROUP_QUALIFIED_NAMES
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_BARRIERS (SUSv3/Unix03)
   //////////////////////////////////////////////////////
   #if defined(_POSIX_BARRIERS) && ((_POSIX_BARRIERS + 0) >= 200112L)
      #define BOOST_INTERPROCESS_POSIX_BARRIERS
   #endif

   //////////////////////////////////////////////////////
   // _POSIX_TIMEOUTS (SUSv3/Unix03)
   //////////////////////////////////////////////////////
   #if defined(_POSIX_TIMEOUTS) && ((_POSIX_TIMEOUTS + 0L) >= 200112L)
      #define BOOST_INTERPROCESS_POSIX_TIMEOUTS
   #endif

   //////////////////////////////////////////////////////
   // Detect BSD derivatives to detect sysctl
   //////////////////////////////////////////////////////
   #if defined(__FreeBSD__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__APPLE__)
      #define BOOST_INTERPROCESS_BSD_DERIVATIVE
      //Some *BSD systems (OpenBSD & NetBSD) need sys/param.h before sys/sysctl.h, whereas
      //others (FreeBSD & Darwin) need sys/types.h
      #include <sys/types.h>
      #include <sys/param.h>
      #include <sys/sysctl.h>
      #if defined(CTL_KERN) && defined (KERN_BOOTTIME)
         //#define BOOST_INTERPROCESS_HAS_KERNEL_BOOTTIME
      #endif
   #endif

   //////////////////////////////////////////////////////
   //64 bit offset
   //////////////////////////////////////////////////////
   #if (defined (_V6_ILP32_OFFBIG)  &&(_V6_ILP32_OFFBIG   - 0 > 0)) ||\
       (defined (_V6_LP64_OFF64)    &&(_V6_LP64_OFF64     - 0 > 0)) ||\
       (defined (_V6_LPBIG_OFFBIG)  &&(_V6_LPBIG_OFFBIG   - 0 > 0)) ||\
       (defined (_XBS5_ILP32_OFFBIG)&&(_XBS5_ILP32_OFFBIG - 0 > 0)) ||\
       (defined (_XBS5_LP64_OFF64)  &&(_XBS5_LP64_OFF64   - 0 > 0)) ||\
       (defined (_XBS5_LPBIG_OFFBIG)&&(_XBS5_LPBIG_OFFBIG - 0 > 0)) ||\
       (defined (_FILE_OFFSET_BITS) &&(_FILE_OFFSET_BITS  - 0 >= 64))||\
       (defined (_FILE_OFFSET_BITS) &&(_FILE_OFFSET_BITS  - 0 >= 64))
      #define BOOST_INTERPROCESS_UNIX_64_BIT_OR_BIGGER_OFF_T
   #endif

   //////////////////////////////////////////////////////
   //posix_fallocate (macOS and OpenBSD don't have it)
   //////////////////////////////////////////////////////
   #if !defined(__APPLE__) && !defined(__OpenBSD__)
      #if ( defined(_XOPEN_SOURCE) && (_XOPEN_SOURCE >= 600) ) || ( defined(_POSIX_C_SOURCE) && (_POSIX_C_SOURCE >= 200112L) )
      #define BOOST_INTERPROCESS_POSIX_FALLOCATE
      #endif
   #endif

#endif   //!defined(BOOST_INTERPROCESS_WINDOWS)

#if defined(BOOST_INTERPROCESS_WINDOWS) || defined(BOOST_INTERPROCESS_POSIX_MAPPED_FILES)
#  define BOOST_INTERPROCESS_MAPPED_FILES
#endif

//////////////////////////////////////////////////////
//    BOOST_INTERPROCESS_THREAD_SANITIZER
//////////////////////////////////////////////////////
#if defined(__has_feature)
   #if __has_feature(thread_sanitizer)
      #define BOOST_INTERPROCESS_THREAD_SANITIZER
   #endif
#endif
#if !defined(BOOST_INTERPROCESS_THREAD_SANITIZER) && defined(__SANITIZE_THREAD__)
   #define BOOST_INTERPROCESS_THREAD_SANITIZER
#endif

//////////////////////////////////////////////////////
//    BOOST_INTERPROCESS_TSAN_ROBUST_TIMEDLOCK_WORKAROUND
//////////////////////////////////////////////////////
//ThreadSanitizer's pthread_mutex_lock and pthread_mutex_trylock interceptors
//know that an EOWNERDEAD return from a robust mutex means the mutex *was*
//acquired, but its pthread_mutex_timedlock interceptor does not. The mutex is
//not registered as owned by the caller and the mandatory unlock that marks it
//as unrecoverable is then reported as "unlock of an unlocked mutex". Emulate
//the timed lock with try_lock while that limitation lasts.
#if defined(BOOST_INTERPROCESS_THREAD_SANITIZER)
   #if defined(BOOST_INTERPROCESS_POSIX_TIMEOUTS) && defined(BOOST_INTERPROCESS_POSIX_ROBUST_MUTEXES)
      #define BOOST_INTERPROCESS_TSAN_ROBUST_TIMEDLOCK_WORKAROUND
   #endif
#endif

//////////////////////////////////////////////////////
//    BOOST_INTERPROCESS_POSIX_MUTCOND_CLOCKWAIT
//    BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT
//    BOOST_INTERPROCESS_POSIX_MONOTONIC_WAIT
//////////////////////////////////////////////////////
//POSIX 2024 functions that can wait until a CLOCK_MONOTONIC time:
// - MUTCOND: pthread_mutex_clocklock and pthread_cond_clockwait.
// - SEM: sem_clockwait.
//The user can define the macros for other systems that have the functions. They are not used
//with ThreadSanitizer, because some versions do not intercept them.
#if !defined(BOOST_INTERPROCESS_WINDOWS) && !defined(BOOST_INTERPROCESS_THREAD_SANITIZER)
   #if (defined(_POSIX_VERSION) && ((_POSIX_VERSION + 0L) >= 202405L)) ||\
       (defined(__ANDROID_API__) && (__ANDROID_API__ >= 30)) ||\
       (defined(__QNX__) && (__QNX__ >= 710)) ||\
       (defined(__GLIBC__) && defined(__USE_GNU) &&\
         ((__GLIBC__ > 2) || ((__GLIBC__ == 2) && (__GLIBC_MINOR__ >= 30))))
      #if !defined(BOOST_INTERPROCESS_POSIX_MUTCOND_CLOCKWAIT)
         #define BOOST_INTERPROCESS_POSIX_MUTCOND_CLOCKWAIT
      #endif
      #if !defined(BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT)
         #define BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT
      #endif
   #elif defined(__CYGWIN__) && ((__GNU_VISIBLE + 0) > 0) && !defined(BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT)
      #include <cygwin/version.h>
      #if (CYGWIN_VERSION_API_MAJOR > 0) || (CYGWIN_VERSION_API_MINOR >= 341)
         #define BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT
      #endif
   #elif defined(__FreeBSD_version) && (__FreeBSD_version >= 1101000) && !defined(BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT)
      #define BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT
      //The same operation as sem_clockwait, with other name and parameters
      #define BOOST_INTERPROCESS_FREEBSD_SEM_CLOCKWAIT_NP
   #endif
#endif

//Defined if at least one primitive can wait until a CLOCK_MONOTONIC time
#if defined(BOOST_INTERPROCESS_POSIX_MUTCOND_CLOCKWAIT) || defined(BOOST_INTERPROCESS_POSIX_SEM_CLOCKWAIT)
   #define BOOST_INTERPROCESS_POSIX_MONOTONIC_WAIT
#endif

//Now declare some Boost.Interprocess features depending on the implementation
#if defined(BOOST_INTERPROCESS_POSIX_NAMED_SEMAPHORES) && !defined(BOOST_INTERPROCESS_POSIX_SEMAPHORES_NO_UNLINK)
   #define BOOST_INTERPROCESS_NAMED_MUTEX_USES_POSIX_SEMAPHORES
   #define BOOST_INTERPROCESS_NAMED_SEMAPHORE_USES_POSIX_SEMAPHORES
#endif

#if    !defined(BOOST_NO_CXX11_RVALUE_REFERENCES) && !defined(BOOST_NO_CXX11_VARIADIC_TEMPLATES)
   #define BOOST_INTERPROCESS_PERFECT_FORWARDING
#endif

// Timeout duration use if BOOST_INTERPROCESS_ENABLE_TIMEOUT_WHEN_LOCKING is set
#ifndef BOOST_INTERPROCESS_TIMEOUT_WHEN_LOCKING_DURATION_MS
   #define BOOST_INTERPROCESS_TIMEOUT_WHEN_LOCKING_DURATION_MS 10000
#endif


// Max exclusive-create then open retries for open_or_create races
// (managed segments, shared_memory_object, and file-based helpers)
#ifndef BOOST_INTERPROCESS_MANAGED_OPEN_OR_CREATE_INITIALIZE_MAX_TRIES
   #define BOOST_INTERPROCESS_MANAGED_OPEN_OR_CREATE_INITIALIZE_MAX_TRIES 20u
#endif

// Maximum timeout in seconds with open or create tries with managed memory segments
// waiting the creator to initialize the shared memory
#ifndef BOOST_INTERPROCESS_MANAGED_OPEN_OR_CREATE_INITIALIZE_TIMEOUT_SEC
   #define BOOST_INTERPROCESS_MANAGED_OPEN_OR_CREATE_INITIALIZE_TIMEOUT_SEC 300u
#endif

//Macros for documentation purposes. For code, expands to the argument
#define BOOST_INTERPROCESS_IMPDEF(TYPE) TYPE
#define BOOST_INTERPROCESS_SEEDOC(TYPE) TYPE
#define BOOST_INTERPROCESS_DOC1ST(TYPE1, TYPE2) TYPE2
#define BOOST_INTERPROCESS_I ,
#define BOOST_INTERPROCESS_DOCIGN(T1) T1

//#define BOOST_INTERPROCESS_DISABLE_FORCEINLINE

#if defined(BOOST_INTERPROCESS_DISABLE_FORCEINLINE)
   #define BOOST_INTERPROCESS_FORCEINLINE inline
#elif defined(BOOST_INTERPROCESS_FORCEINLINE_IS_BOOST_FORCELINE)
   #define BOOST_INTERPROCESS_FORCEINLINE BOOST_FORCEINLINE
#elif defined(BOOST_MSVC) && (_MSC_VER < 1900 || defined(_DEBUG))
   //"__forceinline" and MSVC seems to have some bugs in old versions and in debug mode
   #define BOOST_INTERPROCESS_FORCEINLINE inline
#elif defined(BOOST_GCC) && (__GNUC__ <= 5)
   //Older GCCs have problems with forceinline
   //Clang can have code bloat issues with forceinline, see
   //https://lists.boost.org/boost-users/2023/04/91445.php and
   //https://github.com/llvm/llvm-project/issues/62202
   #define BOOST_INTERPROCESS_FORCEINLINE inline
#else
   #define BOOST_INTERPROCESS_FORCEINLINE BOOST_FORCEINLINE
#endif

#ifdef __has_builtin
#define BOOST_INTERPROCESS_HAS_BUILTIN(x) __has_builtin(x)
#else
#define BOOST_INTERPROCESS_HAS_BUILTIN(x) 0
#endif

//Tells the optimizer that "cond" is always true in release builds. It does
//not evaluate "cond" in debug builds, so pair it with BOOST_ASSERT.
#if !defined(NDEBUG)
#define BOOST_INTERPROCESS_ASSUME(cond)
#elif BOOST_INTERPROCESS_HAS_BUILTIN(__builtin_assume)
#define BOOST_INTERPROCESS_ASSUME(cond) __builtin_assume(cond)
#elif defined(BOOST_GCC) && defined(__SEH__) && (BOOST_GCC < 150000)
//With SEH unwinding (x64 MinGW), GCC 14 breaks exception handling at -O3
//with "if(!(cond)) __builtin_unreachable()". GCC 15 is not affected.
//The attribute is not used on other platforms because it gives slower
//offset_ptr code than the __builtin_unreachable form. GCCs older than 13
//do not have the attribute.
#if BOOST_GCC >= 130000
#define BOOST_INTERPROCESS_ASSUME(cond) __attribute__((assume(cond)))
#else
#define BOOST_INTERPROCESS_ASSUME(cond)
#endif
#elif defined(__GNUC__) || \
      BOOST_INTERPROCESS_HAS_BUILTIN(__builtin_unreachable)
#define BOOST_INTERPROCESS_ASSUME(cond) \
  do{                                    \
    if(!(cond)) __builtin_unreachable(); \
  } while(0)
#elif defined(_MSC_VER) && (_MSC_VER >= 1910)
//MSVC 14.0 miscompiles __assume
#define BOOST_INTERPROCESS_ASSUME(cond) __assume(cond)
#else
#define BOOST_INTERPROCESS_ASSUME(cond) \
  do{                                    \
    static_cast<void>(false && (cond));  \
  } while(0)
#endif

#ifdef BOOST_WINDOWS

#define BOOST_INTERPROCESS_WCHAR_NAMED_RESOURCES

#ifdef __clang__
   #define BOOST_INTERPROCESS_DISABLE_DEPRECATED_WARNING _Pragma("clang diagnostic push") \
                                                         _Pragma("clang diagnostic ignored \"-Wdeprecated-declarations\"")
   #define BOOST_INTERPROCESS_RESTORE_WARNING            _Pragma("clang diagnostic pop")
#else // __clang__
   #define BOOST_INTERPROCESS_DISABLE_DEPRECATED_WARNING __pragma(warning(push)) \
                                                         __pragma(warning(disable : 4996))
   #define BOOST_INTERPROCESS_RESTORE_WARNING            __pragma(warning(pop))
#endif // __clang__

#endif

#if defined(BOOST_HAS_THREADS) 
#  if defined(_MSC_VER) || defined(__MWERKS__) || defined(__MINGW32__) ||  defined(__BORLANDC__)
     //no reentrant posix functions (eg: localtime_r)
#  elif (!defined(__hpux) || (defined(__hpux) && defined(_REENTRANT)))
#   define BOOST_INTERPROCESS_HAS_REENTRANT_STD_FUNCTIONS
#  endif
#endif

namespace boost {
namespace interprocess {

template <typename T1>
BOOST_FORCEINLINE BOOST_CXX14_CONSTEXPR void ignore(T1 const&)
{}

//Implementation details. The old name "ipcdetail" is an alias, so that
//code that uses it (for example, Boost.Flyweight) still compiles.
namespace dtl {}
namespace ipcdetail = dtl;

}} //namespace boost::interprocess {

#if !(defined BOOST_NO_EXCEPTIONS)
#    define BOOST_INTERPROCESS_TRY { try
#    define BOOST_INTERPROCESS_CATCH(x) catch(x)
#    define BOOST_INTERPROCESS_RETHROW throw;
#    define BOOST_INTERPROCESS_CATCH_END }
#else
#    if !defined(BOOST_MSVC) || BOOST_MSVC >= 1900
#        define BOOST_INTERPROCESS_TRY { if (true)
#        define BOOST_INTERPROCESS_CATCH(x) else if (false)
#    else
// warning C4127: conditional expression is constant
#        define BOOST_INTERPROCESS_TRY { \
             __pragma(warning(push)) \
             __pragma(warning(disable: 4127)) \
             if (true) \
             __pragma(warning(pop))
#        define BOOST_INTERPROCESS_CATCH(x) else \
             __pragma(warning(push)) \
             __pragma(warning(disable: 4127)) \
             if (false) \
             __pragma(warning(pop))
#    endif
#    define BOOST_INTERPROCESS_RETHROW
#    define BOOST_INTERPROCESS_CATCH_END }
#endif

#ifndef BOOST_NO_CXX11_STATIC_ASSERT
#  ifndef BOOST_NO_CXX11_VARIADIC_MACROS
#     define BOOST_INTERPROCESS_STATIC_ASSERT( ... ) static_assert(__VA_ARGS__, #__VA_ARGS__)
#  else
#     define BOOST_INTERPROCESS_STATIC_ASSERT( B ) static_assert(B, #B)
#  endif
#else
namespace boost {
   namespace interprocess {
      namespace dtl {

         template<bool B>
         struct STATIC_ASSERTION_FAILURE;

         template<>
         struct STATIC_ASSERTION_FAILURE<true> {};

         template<unsigned> struct static_assert_test {};

      }
   }
}

#define BOOST_INTERPROCESS_STATIC_ASSERT(B) \
         typedef ::boost::interprocess::dtl::static_assert_test<\
            (unsigned)sizeof(::boost::interprocess::dtl::STATIC_ASSERTION_FAILURE<bool(B)>)>\
               BOOST_JOIN(boost_container_static_assert_typedef_, __LINE__) BOOST_ATTRIBUTE_UNUSED

#endif

#ifndef BOOST_NO_CXX11_STATIC_ASSERT
#  ifndef BOOST_NO_CXX11_VARIADIC_MACROS
#     define BOOST_INTERPROCESS_STATIC_ASSERT_MSG( ... ) static_assert(__VA_ARGS__)
#  else
#     define BOOST_INTERPROCESS_STATIC_ASSERT_MSG( B, Msg ) static_assert( B, Msg )
#  endif
#else
#     define BOOST_INTERPROCESS_STATIC_ASSERT_MSG( B, Msg ) BOOST_INTERPROCESS_STATIC_ASSERT( B )
#endif

//Standard streams and stream buffers have move and swap operations
//(C++11 library; libstdc++ added them in GCC 5)
#if !defined(BOOST_NO_CXX11_RVALUE_REFERENCES) && \
    (!defined(BOOST_LIBSTDCXX_VERSION) || (BOOST_LIBSTDCXX_VERSION >= 50000))
#  define BOOST_INTERPROCESS_HAS_MOVABLE_STREAMS
#endif

#if !defined(BOOST_NO_CXX17_INLINE_VARIABLES)
#  define BOOST_INTERPROCESS_CONSTANT_VAR BOOST_INLINE_CONSTEXPR
#else
#  define BOOST_INTERPROCESS_CONSTANT_VAR static BOOST_CONSTEXPR_OR_CONST
#endif

#if defined(__GNUC__) && ((__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__) >= 40600)
#define BOOST_INTERPROCESS_GCC_COMPATIBLE_HAS_DIAGNOSTIC_IGNORED
#elif defined(__clang__)
#define BOOST_INTERPROCESS_GCC_COMPATIBLE_HAS_DIAGNOSTIC_IGNORED
#endif


////////////////////////////////////////////
//
//    BOOST_INTERPROCESS_EINTR_RETRY
//
////////////////////////////////////////////

//#define DISABLE_BOOST_INTERPROCESS_EINTR_RETRY
#if !defined(DISABLE_BOOST_INTERPROCESS_EINTR_RETRY) && defined(__GNUC__)

/* taken from glibc unistd.h and fixes musl */
#define BOOST_INTERPROCESS_EINTR_RETRY(RESULTTYPE, FAILUREVALUE, EXPRESSION) \
  (__extension__                                   \
    ({ RESULTTYPE __result;                        \
       do __result = (RESULTTYPE) (EXPRESSION);    \
       while (__result == FAILUREVALUE && errno == EINTR);  \
       __result; }))

#else    //!defined(DISABLE_BOOST_INTERPROCESS_EINTR_RETRY) && defined(__GNUC__)

#define BOOST_INTERPROCESS_EINTR_RETRY(RESULTTYPE, FAILUREVALUE, EXPRESSION) ((RESULTTYPE)(EXPRESSION))

#endif   //!defined(DISABLE_BOOST_INTERPROCESS_EINTR_RETRY) && defined(__GNUC__)

#if !defined(BOOST_INTERPROCESS_ATEXIT)
   #define BOOST_INTERPROCESS_ATEXIT(f) std::atexit((f))
#endif   //!defined(BOOST_INTERPROCESS_ATEXIT)

#if defined(BOOST_INTERPROCESS_DISABLE_ATTRIBUTE_NODISCARD)
   #define BOOST_INTERPROCESS_ATTRIBUTE_NODISCARD
#else
   #if   defined(BOOST_GCC) && ((BOOST_GCC < 100000) || (__cplusplus < 201703L))
      //Avoid using it in C++ < 17 and GCC < 10 because it warns in SFINAE contexts
      //(see https://gcc.gnu.org/bugzilla/show_bug.cgi?id=89070)
      #define BOOST_INTERPROCESS_NODISCARD
   #else
      #define BOOST_INTERPROCESS_NODISCARD BOOST_ATTRIBUTE_NODISCARD
   #endif
#endif

//Pointers have 64 bits or more. UINTPTR_MAX is not available in old compilers.
//In 64 bit Windows long has 32 bits, in other platforms long and pointers have the same size.
#if defined(_WIN64) || (((ULONG_MAX >> 16) >> 16) != 0)
   #define BOOST_INTERPROCESS_64_BIT_POINTERS
#endif

//Marks a function that returns a new block pointer that does not alias any 
//pointer that is valid when the function returns
//Never use it on a function that can return a block that is already in use
//(expansion in place, allocation_command).
//Put it before the return type of the declaration.
#if defined(__has_attribute)
   #if __has_attribute(malloc)
      #define BOOST_INTERPROCESS_MALLOC_LIKE __attribute__((malloc))
   #endif
#endif
#if !defined(BOOST_INTERPROCESS_MALLOC_LIKE) && defined(_MSC_VER)
   #define BOOST_INTERPROCESS_MALLOC_LIKE __declspec(restrict)
#endif
#if !defined(BOOST_INTERPROCESS_MALLOC_LIKE)
   #define BOOST_INTERPROCESS_MALLOC_LIKE
#endif



#endif   //#ifndef BOOST_INTERPROCESS_DETAIL_WORKAROUND_HPP
