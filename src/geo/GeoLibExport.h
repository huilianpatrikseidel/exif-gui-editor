#pragma once
#include <QtCore/qglobal.h>

#if defined(GEOLIB_BUILD)
#  define GEOLIB_EXPORT Q_DECL_EXPORT
#else
#  define GEOLIB_EXPORT Q_DECL_IMPORT
#endif
