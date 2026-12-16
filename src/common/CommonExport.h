#pragma once

#if defined(EGE_STATIC) || (defined(_WIN32) && defined(__MINGW32__))
#  define EGECOMMON_EXPORT
#elif defined(_WIN32)
#  if defined(EGECOMMON_BUILD)
#    define EGECOMMON_EXPORT __declspec(dllexport)
#  else
#    define EGECOMMON_EXPORT __declspec(dllimport)
#  endif
#else
#  define EGECOMMON_EXPORT __attribute__((visibility("default")))
#endif
