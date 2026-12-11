#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define EXIFTOOLLIB_EXPORT
#elif defined(_WIN32)
#  if defined(EXIFTOOLLIB_BUILD)
#    define EXIFTOOLLIB_EXPORT __declspec(dllexport)
#  else
#    define EXIFTOOLLIB_EXPORT __declspec(dllimport)
#  endif
#else
#  define EXIFTOOLLIB_EXPORT __attribute__((visibility("default")))
#endif
