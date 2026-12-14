#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/DateChange.h"
#include "core/GeoChange.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "core/RenameMask.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"

namespace ege {

struct APPLIB_EXPORT FileEditState {
    DateChange date;
    uint64_t dateGroupId = 0;
    std::string renameMaskText;
    RenameMask renameMask{std::string{}};
    GeoChange geo;
    MetadataChange metadata;
    PrivacyChange privacy;
    WatermarkRenderer::Options watermark;
};

template <typename ModelT, typename T, typename Getter, typename Eq>
std::pair<T, bool> inspectEditField(const ModelT* model,
                                    uint64_t selectedId,
                                    const T& fallback,
                                    Getter&& getter,
                                    Eq&& eq) {
    if (!model) return {fallback, false};
    if (selectedId != 0) {
        if (const auto* st = model->editStateForId(selectedId)) {
            return {getter(*st), false};
        }
        return {fallback, false};
    }
    const size_t vis = model->visibleRowCount();
    if (vis == 0) return {fallback, false};
    const size_t r0 = model->sourceRowForVisible(0);
    const auto* e0 = model->editStateAtRow(r0);
    if (!e0) return {fallback, false};
    const T first = getter(*e0);
    for (size_t i = 1; i < vis; ++i) {
        const auto* ei = model->editStateAtRow(model->sourceRowForVisible(i));
        if (!ei || !eq(first, getter(*ei))) {
            return {fallback, true};
        }
    }
    return {first, false};
}

}  // namespace ege
