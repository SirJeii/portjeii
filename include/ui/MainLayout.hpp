#pragma once

#include <array>
#include <memory>
#include <string>

#include <pu/Plutonium>

#include <ui/BrowseTab.hpp>
#include <ui/DetailsTab.hpp>
#include <ui/QueueTab.hpp>
#include <ui/SettingsTab.hpp>
#include <ui/Theme.hpp>

namespace pinx::ui {

class MainApplication;

enum class Tab : u8 { Browse = 0, Queue, Settings, Count };

class MainLayout : public pu::ui::Layout {
public:
    PU_SMART_CTOR(MainLayout)
    explicit MainLayout(MainApplication *app);
    void OnSettingsChanged();

private:
    static constexpr s32 kTabCount = static_cast<s32>(Tab::Count);

    // Sidebar nav geometry
    static constexpr s32 kNavX   = 18;
    static constexpr s32 kNavW   = theme::kSidebarW - 36;
    static constexpr s32 kNavY0  = 148;
    static constexpr s32 kNavH   = 74;
    static constexpr s32 kNavGap = 12;

    // Sidebar mini-download widget geometry
    static constexpr s32 kMiniX = 18;
    static constexpr s32 kMiniY = 824;
    static constexpr s32 kMiniW = theme::kSidebarW - 36;
    static constexpr s32 kMiniH = 228;

    MainApplication *app_;
    Tab  current_tab_ = Tab::Browse;

    // Shell backgrounds & dividers
    pu::ui::elm::Rectangle::Ref sidebar_bg_;
    pu::ui::elm::Rectangle::Ref sidebar_divider_;
    pu::ui::elm::Rectangle::Ref topbar_bg_;
    pu::ui::elm::Rectangle::Ref topbar_divider_;
    pu::ui::elm::Rectangle::Ref footer_bg_;
    pu::ui::elm::Rectangle::Ref footer_divider_;

    // Brand header
    pu::ui::elm::Image::Ref     brand_logo_;
    pu::ui::elm::TextBlock::Ref brand_title_;
    pu::ui::elm::TextBlock::Ref brand_version_;

    // Sidebar navigation buttons
    std::array<pu::ui::elm::Rectangle::Ref, kTabCount> nav_bg_;
    std::array<pu::ui::elm::Rectangle::Ref, kTabCount> nav_accent_;
    std::array<pu::ui::elm::Image::Ref,     kTabCount> nav_icon_;
    std::array<pu::ui::elm::TextBlock::Ref, kTabCount> nav_label_;

    // Live download count pill on the Downloads nav item
    pu::ui::elm::Rectangle::Ref queue_badge_bg_;
    pu::ui::elm::TextBlock::Ref queue_badge_tb_;

    // Live mini-downloader card in sidebar
    pu::ui::elm::Rectangle::Ref   mini_card_bg_;
    pu::ui::elm::Rectangle::Ref   mini_status_dot_;
    pu::ui::elm::TextBlock::Ref   mini_status_tb_;
    pu::ui::elm::TextBlock::Ref   mini_name_tb_;
    pu::ui::elm::ProgressBar::Ref mini_progress_;
    pu::ui::elm::TextBlock::Ref   mini_meta_tb_;

    // Top bar elements
    pu::ui::elm::TextBlock::Ref content_title_;
    pu::ui::elm::Rectangle::Ref storage_pill_bg_;
    pu::ui::elm::TextBlock::Ref storage_pill_tb_;

    // Footer hint bar
    pu::ui::elm::TextBlock::Ref footer_hint_tb_;

    // Content tabs
    std::unique_ptr<BrowseTab>   browse_;
    std::unique_ptr<QueueTab>    queue_;
    std::unique_ptr<SettingsTab> settings_;
    std::unique_ptr<DetailsTab>  details_;

    s32 status_poll_frame_ = 0;

    void BuildShell();
    void BuildTabs();
    void SelectTab(Tab t);
    void ShowDetails(const BrowseTab::GridEntry &entry);
    void HideDetails();
    void QueueFromDetails();
    void UpdateSidebarNav();
    void UpdateStorageBadge();
    void UpdateFooterHints();
    void PollLiveStatus();
    void RefreshStrings();
    static s32 NavY(s32 idx);
    void OnInput(u64 kd, u64 ku, u64 kh, pu::ui::TouchPoint tp);
};

} // namespace pinx::ui
