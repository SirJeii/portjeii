#pragma once

#include <pu/Plutonium>

#include <ui/BrowseTab.hpp>
#include <ui/Theme.hpp>

namespace pinx::ui {

class DetailsTab {
    public:
        void AddElementsTo(pu::ui::Layout *layout);
        void Show(const BrowseTab::GridEntry &entry, bool queued, bool installed, bool install_to_nand);
        void Hide();
        void RefreshStrings();

        bool IsVisible() const { return visible_; }
        bool CanQueue() const { return !queued_ && !installed_; }
        const BrowseTab::GridEntry &Entry() const { return entry_; }
        bool HitsAction(const pu::ui::TouchPoint &tp) const;

    private:
        static constexpr s32 kPanelX   = theme::kInnerX;
        static constexpr s32 kPanelY   = 116;
        static constexpr s32 kPanelW   = theme::kInnerW;
        static constexpr s32 kPanelH   = 872;

        static constexpr s32 kCoverX   = kPanelX + 40;
        static constexpr s32 kCoverY   = kPanelY + 40;
        static constexpr s32 kCoverSz  = 420;
        static constexpr s32 kActionY  = kCoverY + kCoverSz + 24;
        static constexpr s32 kActionH  = 82;
        static constexpr s32 kInfoBoxY = kActionY + kActionH + 24;
        static constexpr s32 kInfoBoxH = kPanelY + kPanelH - kInfoBoxY - 40;

        static constexpr s32 kTextX    = kCoverX + kCoverSz + 44;
        static constexpr s32 kTextW    = kPanelX + kPanelW - kTextX - 44;

        BrowseTab::GridEntry entry_;
        bool visible_         = false;
        bool queued_          = false;
        bool installed_       = false;
        bool install_to_nand_ = false;

        pu::ui::elm::Rectangle::Ref panel_bg_;
        pu::ui::elm::Rectangle::Ref cover_bg_;
        pu::ui::elm::Image::Ref     cover_img_;
        pu::ui::elm::TextBlock::Ref cover_fallback_;
        pu::ui::elm::Rectangle::Ref action_bg_;
        pu::ui::elm::TextBlock::Ref action_tb_;

        pu::ui::elm::Rectangle::Ref info_bg_;
        pu::ui::elm::TextBlock::Ref info_tb_;

        pu::ui::elm::TextBlock::Ref title_tb_;
        pu::ui::elm::TextBlock::Ref facts_tb_;
        pu::ui::elm::Rectangle::Ref divider_;
        pu::ui::elm::TextBlock::Ref desc_tb_;
        pu::ui::elm::Rectangle::Ref notes_bg_;
        pu::ui::elm::TextBlock::Ref notes_tb_;

        void Populate();
};

} // namespace pinx::ui
