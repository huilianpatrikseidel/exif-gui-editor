#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define CORELIB_EXPORT
#elif defined(_WIN32)
#  if defined(CORELIB_BUILD)
#    define CORELIB_EXPORT __declspec(dllexport)
#  else
#    define CORELIB_EXPORT __declspec(dllimport)
#  endif
#else
#  define CORELIB_EXPORT __attribute__((visibility("default")))
#endif
