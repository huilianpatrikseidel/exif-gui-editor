#pragma once
#include <QtCore/qglobal.h>

#if defined(EXIFTOOLLIB_BUILD)
#  define EXIFTOOLLIB_EXPORT Q_DECL_EXPORT
#else
#  define EXIFTOOLLIB_EXPORT Q_DECL_IMPORT
#endif
