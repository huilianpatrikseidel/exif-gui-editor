#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define APPLIB_EXPORT
#elif defined(_WIN32)
#  if defined(APPLIB_BUILD)
#    define APPLIB_EXPORT __declspec(dllexport)
#  else
#    define APPLIB_EXPORT __declspec(dllimport)
#  endif
#else
#  define APPLIB_EXPORT __attribute__((visibility("default")))
#endif
