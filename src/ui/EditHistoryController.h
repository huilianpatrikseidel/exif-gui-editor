#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <guik/core/command_undo.hpp>
#include <guik/core/signal.hpp>

#include "core/DateChange.h"
#include "core/GeoChange.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"

class FileGridModel;

namespace ege {
class GeoController;

/// Manages undo/redo command history and edit-patch diffing for AppController.
class APPLIB_EXPORT EditHistoryController {
public:
    struct DraftBindings {
        DateChange& draftDate;
        GeoController& geo;
        WatermarkRenderer::Options& draftWatermark;
        uint64_t& activeDateGroupId;
        std::vector<uint64_t>& lastDateTargetIds;
    };

    EditHistoryController();

    void record(FileGridModel& model,
                DraftBindings& drafts,
                std::string desc,
                uint64_t mergeId,
                const std::function<void()>& apply);

    bool undo();
    bool redo();
    bool jumpTo(size_t targetCursor);
    void clear();

    [[nodiscard]] bool canUndo() const noexcept { return m_undoStack.canUndo(); }
    [[nodiscard]] bool canRedo() const noexcept { return m_undoStack.canRedo(); }
    [[nodiscard]] std::string undoDescription() const { return m_undoStack.undoDescription(); }
    [[nodiscard]] std::string redoDescription() const { return m_undoStack.redoDescription(); }
    [[nodiscard]] std::vector<std::string> descriptions() const { return m_undoStack.descriptions(); }
    [[nodiscard]] size_t cursor() const noexcept { return m_undoStack.cursor(); }

    [[nodiscard]] static bool sameDate(const DateChange& a, const DateChange& b);
    [[nodiscard]] static bool sameMetadata(const MetadataChange& a, const MetadataChange& b);
    [[nodiscard]] static bool samePrivacy(const PrivacyChange& a, const PrivacyChange& b);
    [[nodiscard]] static bool sameWatermark(const WatermarkRenderer::Options& a,
                                            const WatermarkRenderer::Options& b);
    [[nodiscard]] static bool sameGeo(const GeoChange& a, const GeoChange& b);
    [[nodiscard]] static bool sameEditState(const FileEditState& a, const FileEditState& b);

    guik::Signal<> onStackChanged;
    guik::Signal<> onHistoryApplied;

private:
    guik::UndoStack m_undoStack;
};

}  // namespace ege
