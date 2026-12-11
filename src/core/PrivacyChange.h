#pragma once

#include "core/CoreLibExport.h"

struct CORELIB_EXPORT PrivacyChange {
    bool stripAll = false;
    bool stripCameraIdentity = false;
    bool stripGps = false;
    bool keepDates = true;

    [[nodiscard]] bool isNoop() const {
        return !stripAll && !stripCameraIdentity && !stripGps;
    }
};
