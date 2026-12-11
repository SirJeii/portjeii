#pragma once

#include <string>
#include <vector>

#include <pu/Plutonium>

#include <download/DownloadManager.hpp>
#include <install/InstallManager.hpp>
#include <ui/Theme.hpp>

namespace pinx::ui {

class QueueTab {
    public:
        QueueTab(pinx::download::DownloadManager *dl,
                 pinx::install::InstallManager   *inst);

        void AddElementsTo(pu::ui::Layout *layout);
        void Show();
        void Hide();
        void Poll();
        void RefreshStrings();
        void CancelCurrent();
        void HandleTouch(const pu::ui::TouchPoint &tp);
        bool IsActive() const;

    private:
        static constexpr s32 kHeroX = theme::kInnerX;
        static constexpr s32 kHeroY = 116;
        static constexpr s32 kHeroW = theme::kInnerW;
        static constexpr s32 kHeroH = 320;

        static constexpr s32 kCancelW = 200;
        static constexpr s32 kCancelH = 54;
        static constexpr s32 kCancelX = kHeroX + kHeroW - kCancelW - 36;
        static constexpr s32 kCancelY = kHeroY + 32;

        static constexpr s32 kColGap = 24;
        static constexpr s32 kColY   = kHeroY + kHeroH + 26;
        static constexpr s32 kColW   = (theme::kInnerW - kColGap) / 2;
        static constexpr s32 kColH   = 526;

        pinx::download::DownloadManager *downloader_;
        pinx::install::InstallManager   *installer_;
        bool                             visible_ = false;

        enum class Phase { Idle, Downloading, Installing, Done, Failed };
        Phase phase_ = Phase::Idle;

        std::string              display_name_;
        float                    progress_     = 0.0f;
        bool                     has_warning_  = false;
        std::string              status_text_;
        std::vector<std::string> queue_names_;
        std::vector<std::string> completed_names_;

        // Hero active-download card
        pu::ui::elm::Rectangle::Ref   hero_bg_;
        pu::ui::elm::Rectangle::Ref   hero_accent_;
        pu::ui::elm::Rectangle::Ref   phase_pill_bg_;
        pu::ui::elm::TextBlock::Ref   phase_pill_tb_;
        pu::ui::elm::Rectangle::Ref   cancel_btn_bg_;
        pu::ui::elm::TextBlock::Ref   cancel_btn_tb_;
        pu::ui::elm::TextBlock::Ref   display_name_text_;
        pu::ui::elm::ProgressBar::Ref progress_bar_;
        pu::ui::elm::TextBlock::Ref   status_text_elm_;

        // Pending queue card (left)
        pu::ui::elm::Rectangle::Ref   pending_card_bg_;
        pu::ui::elm::TextBlock::Ref   pending_hdr_tb_;
        pu::ui::elm::Rectangle::Ref   pending_divider_;
        pu::ui::elm::TextBlock::Ref   pending_list_tb_;

        // Completed installs card (right)
        pu::ui::elm::Rectangle::Ref   done_card_bg_;
        pu::ui::elm::TextBlock::Ref   done_hdr_tb_;
        pu::ui::elm::Rectangle::Ref   done_divider_;
        pu::ui::elm::TextBlock::Ref   done_list_tb_;

        void UpdateElements();
        void SetText(pu::ui::elm::TextBlock::Ref &tb, const std::string &text);
};

} // namespace pinx::ui
