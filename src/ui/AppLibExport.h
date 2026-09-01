#pragma once
#include <QtCore/qglobal.h>

#if defined(APPLIB_BUILD)
#  define APPLIB_EXPORT Q_DECL_EXPORT
#else
#  define APPLIB_EXPORT Q_DECL_IMPORT
#endif
