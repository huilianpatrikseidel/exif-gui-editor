#pragma once

#include <string>
#include <vector>

#include <guik/guik.hpp>

class AppController;

namespace ege {

class FilterBarView {
public:
    FilterBarView(guik::ApplicationContext& app, guik::Widget* parent,
                  guik::Widget* overlayRoot, AppController& controller);

    void syncFromController();
    void refreshTexts();

private:
    void openFiltersDialog();
    void updateFiltersButton();

    AppController& m_ctrl;

    guik::Container* m_bar = nullptr;
    guik::SegmentedButton* m_kindsSeg = nullptr;
    guik::Textbox* m_searchBox = nullptr;
    guik::DropdownList* m_sortDrop = nullptr;
    guik::Button* m_sortDirBtn = nullptr;
    guik::Button* m_filtersBtn = nullptr;
    guik::Button* m_clearBtn = nullptr;
    guik::Label* m_statusLbl = nullptr;

    // Unified Meta-Filter modal dialog
    guik::Dialog* m_filtersDlg = nullptr;
    guik::Label* m_editStatusLbl = nullptr;
    guik::SegmentedButton* m_editStatusSeg = nullptr;
    guik::Label* m_gpsLbl = nullptr;
    guik::SegmentedButton* m_gpsSeg = nullptr;
    guik::Label* m_cameraLbl = nullptr;
    guik::DropdownList* m_cameraDrop = nullptr;
    guik::Label* m_dateSecLbl = nullptr;
    guik::SegmentedButton* m_dateTargetSeg = nullptr;
    guik::Label* m_rangeLbl = nullptr;
    guik::CalendarPicker* m_calendar = nullptr;
    guik::Label* m_futureLbl = nullptr;

    std::vector<std::string> m_cameraOptions;
    bool m_syncing = false;
};

}  // namespace ege
