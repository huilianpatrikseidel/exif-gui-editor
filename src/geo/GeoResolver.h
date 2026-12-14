#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "common/DateTime.h"
#include "geo/GeoLibExport.h"
#include "geo/GeoPoint.h"

// Places a file in space by matching its capture time against a sorted list of
// timed positions (from a GPX track, or from other files in the same batch).
class GEOLIB_EXPORT GeoResolver {
public:
    struct Options {
        // ExifTool's own GeoMaxIntSecs / GeoMaxExtSecs defaults.
        int maxInterpolationSecs = 1800;
        int maxExtrapolationSecs = 1800;
        bool unlimitedTimeWindow = false;
    };

    struct IndexedAnchor {
        GeoPoint point;
        size_t order = 0;
    };

    struct Result {
        GeoPoint position;
        bool interpolated = false;  // false when extrapolated from an endpoint
        std::string reason;         // why no position was assigned; empty on success

        [[nodiscard]] bool ok() const { return position.isValid(); }
    };

    static Result resolve(const std::vector<GeoPoint>& anchors, const ege::DateTime& when);
    static Result resolve(const std::vector<GeoPoint>& anchors, const ege::DateTime& when,
                          const Options& options);

    // Neighbours resolution: uses effective timestamps when available and falls back
    // to gallery sequence order when timestamps match or are missing.
    static Result resolveIndexed(const std::vector<IndexedAnchor>& anchors,
                                 const ege::DateTime& when,
                                 size_t order,
                                 const Options& options);
};
