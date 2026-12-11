#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define IMAGINGLIB_EXPORT
#elif defined(_WIN32)
#  if defined(IMAGINGLIB_BUILD)
#    define IMAGINGLIB_EXPORT __declspec(dllexport)
#  else
#    define IMAGINGLIB_EXPORT __declspec(dllimport)
#  endif
#else
#  define IMAGINGLIB_EXPORT __attribute__((visibility("default")))
#endif
