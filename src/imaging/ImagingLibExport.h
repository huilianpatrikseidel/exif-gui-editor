#pragma once
#include <QtCore/qglobal.h>

#if defined(IMAGINGLIB_BUILD)
#  define IMAGINGLIB_EXPORT Q_DECL_EXPORT
#else
#  define IMAGINGLIB_EXPORT Q_DECL_IMPORT
#endif
