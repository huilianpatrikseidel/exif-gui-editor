#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define GEOLIB_EXPORT
#elif defined(_WIN32)
#  if defined(GEOLIB_BUILD)
#    define GEOLIB_EXPORT __declspec(dllexport)
#  else
#    define GEOLIB_EXPORT __declspec(dllimport)
#  endif
#else
#  define GEOLIB_EXPORT __attribute__((visibility("default")))
#endif
