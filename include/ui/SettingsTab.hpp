#pragma once

#include <array>
#include <functional>

#include <pu/Plutonium>

#include <app/Config.hpp>
#include <ui/Theme.hpp>

namespace pinx::ui {

class SettingsTab {
    public:
        SettingsTab(pinx::app::Config *config,
                    std::function<void()> on_url_changed,
                    std::function<void()> on_lang_changed,
                    std::function<void()> on_storage_changed);

        void AddElementsTo(pu::ui::Layout *layout);
        void Show();
        void Hide();
        void Poll();
        void HandleInput(u64 kd);
        void HandleTouch(const pu::ui::TouchPoint &tp);
        void RefreshStrings();

    private:
        static constexpr s32 kCardCount = 3; // 0=Destination, 1=Server URL, 2=Language
        static constexpr s32 kCardX     = theme::kInnerX;
        static constexpr s32 kCardY0    = 118;
        static constexpr s32 kCardW     = theme::kInnerW;
        static constexpr s32 kCardH     = 136;
        static constexpr s32 kCardGap   = 20;

        static constexpr s32 kAboutY    = kCardY0 + kCardCount * (kCardH + kCardGap) + 24;
        static constexpr s32 kAboutH    = 170;

        pinx::app::Config    *config_;
        std::function<void()> on_url_changed_;
        std::function<void()> on_lang_changed_;
        std::function<void()> on_storage_changed_;
        bool                  pending_lang_refresh_ = false;
        bool                  visible_              = false;
        s32                   selected_             = 0;

        std::array<pu::ui::elm::Rectangle::Ref, kCardCount> card_focus_;
        std::array<pu::ui::elm::Rectangle::Ref, kCardCount> card_bg_;
        std::array<pu::ui::elm::TextBlock::Ref, kCardCount> card_title_;
        std::array<pu::ui::elm::TextBlock::Ref, kCardCount> card_desc_;
        std::array<pu::ui::elm::Rectangle::Ref, kCardCount> card_val_bg_;
        std::array<pu::ui::elm::TextBlock::Ref, kCardCount> card_val_tb_;

        pu::ui::elm::Rectangle::Ref about_bg_;
        pu::ui::elm::TextBlock::Ref about_title_tb_;
        pu::ui::elm::TextBlock::Ref about_body_tb_;

        static s32 CardY(s32 idx) { return kCardY0 + idx * (kCardH + kCardGap); }
        void ActivateCard(s32 idx);
        void UpdateCards();
};

} // namespace pinx::ui
