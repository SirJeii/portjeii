#include <ui/SettingsTab.hpp>
#include <app/I18n.hpp>

#include <switch.h>

namespace pinx::ui {
namespace {

const std::string kFontMedium = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Medium);
const std::string kFontSmall  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Small);

std::string LangLabel(const std::string &lang) {
    if (lang == "en-US") return pinx::i18n::tr("settings.lang_en");
    return pinx::i18n::tr("settings.lang_ptbr");
}

std::string UrlLabel(const std::string &url) {
    return url.empty() ? pinx::i18n::tr("settings.default_server") : url;
}

} // namespace

SettingsTab::SettingsTab(pinx::app::Config *cfg,
                         std::function<void()> on_url_changed,
                         std::function<void()> on_lang_changed,
                         std::function<void()> on_storage_changed)
    : config_(cfg),
      on_url_changed_(std::move(on_url_changed)),
      on_lang_changed_(std::move(on_lang_changed)),
      on_storage_changed_(std::move(on_storage_changed)) {}

void SettingsTab::AddElementsTo(pu::ui::Layout *layout) {
    for (s32 i = 0; i < kCardCount; ++i) {
        const s32 cy = CardY(i);

        card_focus_[i] = pu::ui::elm::Rectangle::New(kCardX - 4, cy - 4, kCardW + 8, kCardH + 8, theme::kAccent, 18);
        card_focus_[i]->SetVisible(false);
        layout->Add(card_focus_[i]);

        card_bg_[i] = pu::ui::elm::Rectangle::New(kCardX, cy, kCardW, kCardH, theme::kSurface, 16);
        layout->Add(card_bg_[i]);

        card_title_[i] = pu::ui::elm::TextBlock::New(kCardX + 34, cy + 28, "");
        card_title_[i]->SetColor(theme::kWhite);
        card_title_[i]->SetFont(kFontMedium);
        layout->Add(card_title_[i]);

        card_desc_[i] = pu::ui::elm::TextBlock::New(kCardX + 34, cy + 80, "");
        card_desc_[i]->SetColor(theme::kTextSecondary);
        card_desc_[i]->SetFont(kFontSmall);
        layout->Add(card_desc_[i]);

        card_val_bg_[i] = pu::ui::elm::Rectangle::New(kCardX + kCardW - 360, cy + 40, 320, 56, theme::kAccentSoft, 12);
        layout->Add(card_val_bg_[i]);

        card_val_tb_[i] = pu::ui::elm::TextBlock::New(kCardX + kCardW - 340, cy + 54, "");
        card_val_tb_[i]->SetColor(theme::kAccent);
        card_val_tb_[i]->SetFont(kFontSmall);
        layout->Add(card_val_tb_[i]);
    }

    // Controls & Info card
    about_bg_ = pu::ui::elm::Rectangle::New(kCardX, kAboutY, kCardW, kAboutH, theme::kSurfaceDeep, 16);
    layout->Add(about_bg_);

    about_title_tb_ = pu::ui::elm::TextBlock::New(kCardX + 34, kAboutY + 30, "");
    about_title_tb_->SetColor(theme::kTextPrimary);
    about_title_tb_->SetFont(kFontMedium);
    layout->Add(about_title_tb_);

    about_body_tb_ = pu::ui::elm::TextBlock::New(kCardX + 34, kAboutY + 92, "");
    about_body_tb_->SetColor(theme::kTextSecondary);
    about_body_tb_->SetFont(kFontSmall);
    layout->Add(about_body_tb_);

    UpdateCards();
    Hide();
}

void SettingsTab::Show() {
    visible_ = true;
    for (s32 i = 0; i < kCardCount; ++i) {
        card_bg_[i]->SetVisible(true);
        card_title_[i]->SetVisible(true);
        card_desc_[i]->SetVisible(true);
        card_val_bg_[i]->SetVisible(true);
        card_val_tb_[i]->SetVisible(true);
    }
    about_bg_->SetVisible(true);
    about_title_tb_->SetVisible(true);
    about_body_tb_->SetVisible(true);
    UpdateCards();
}

void SettingsTab::Hide() {
    visible_ = false;
    for (s32 i = 0; i < kCardCount; ++i) {
        if (card_focus_[i])  card_focus_[i]->SetVisible(false);
        if (card_bg_[i])     card_bg_[i]->SetVisible(false);
        if (card_title_[i])  card_title_[i]->SetVisible(false);
        if (card_desc_[i])   card_desc_[i]->SetVisible(false);
        if (card_val_bg_[i]) card_val_bg_[i]->SetVisible(false);
        if (card_val_tb_[i]) card_val_tb_[i]->SetVisible(false);
    }
    if (about_bg_)       about_bg_->SetVisible(false);
    if (about_title_tb_) about_title_tb_->SetVisible(false);
    if (about_body_tb_)  about_body_tb_->SetVisible(false);
}

void SettingsTab::Poll() {
    if (!visible_) return;
    if (pending_lang_refresh_) {
        pending_lang_refresh_ = false;
        if (on_lang_changed_) on_lang_changed_();
    }
}

void SettingsTab::HandleInput(u64 kd) {
    if (!visible_) return;

    if ((kd & HidNpadButton_Up) || (kd & HidNpadButton_StickLUp) || (kd & HidNpadButton_StickRUp)) {
        if (selected_ > 0) { --selected_; UpdateCards(); }
    }
    if ((kd & HidNpadButton_Down) || (kd & HidNpadButton_StickLDown) || (kd & HidNpadButton_StickRDown)) {
        if (selected_ < kCardCount - 1) { ++selected_; UpdateCards(); }
    }
    if (kd & HidNpadButton_A) {
        ActivateCard(selected_);
    }
}

void SettingsTab::HandleTouch(const pu::ui::TouchPoint &tp) {
    if (!visible_) return;
    for (s32 i = 0; i < kCardCount; ++i) {
        if (tp.HitsRegion(kCardX, CardY(i), kCardW, kCardH)) {
            selected_ = i;
            UpdateCards();
            ActivateCard(i);
            return;
        }
    }
}

void SettingsTab::ActivateCard(s32 idx) {
    if (idx == 0) {
        // Install Destination
        config_->install_to_nand = !config_->install_to_nand;
        config_->Save();
        UpdateCards();
        if (on_storage_changed_) on_storage_changed_();
    } else if (idx == 1) {
        // Catalog Server URL
        SwkbdConfig swkbd;
        swkbdCreate(&swkbd, 0);
        swkbdConfigMakePresetDefault(&swkbd);
        swkbdConfigSetHeaderText(&swkbd, "Index URL");
        swkbdConfigSetInitialText(&swkbd, config_->server_url.c_str());
        swkbdConfigSetStringLenMax(&swkbd, 512);
        char out[512] = {};
        if (R_SUCCEEDED(swkbdShow(&swkbd, out, sizeof(out)))) {
            config_->server_url = out;
            config_->Save();
            UpdateCards();
            if (on_url_changed_) on_url_changed_();
        }
        swkbdClose(&swkbd);
    } else if (idx == 2) {
        // Display Language
        std::string &lang = config_->language;
        if (lang == "en-US") lang = "pt-BR";
        else                 lang = "en-US";
        config_->Save();
        pending_lang_refresh_ = true;
    }
}

void SettingsTab::RefreshStrings() {
    UpdateCards();
}

void SettingsTab::UpdateCards() {
    const std::string titles[kCardCount] = {
        pinx::i18n::tr("settings.destination"),
        pinx::i18n::tr("settings.server_url"),
        pinx::i18n::tr("settings.language"),
    };
    const std::string descs[kCardCount] = {
        pinx::i18n::tr("settings.destination_desc"),
        pinx::i18n::tr("settings.server_url_desc"),
        pinx::i18n::tr("settings.language_desc"),
    };
    const std::string values[kCardCount] = {
        config_->install_to_nand ? pinx::i18n::tr("settings.nand")
                                 : pinx::i18n::tr("settings.sd_card"),
        theme::TruncateToWidth(kFontSmall, UrlLabel(config_->server_url), 460),
        LangLabel(config_->language),
    };

    for (s32 i = 0; i < kCardCount; ++i) {
        const bool sel = (i == selected_);
        const s32 cy   = CardY(i);

        card_focus_[i]->SetVisible(visible_ && sel);
        card_bg_[i]->SetColor(sel ? theme::kSurfaceFocus : theme::kSurface);
        card_title_[i]->SetText(titles[i]);
        card_desc_[i]->SetText(theme::TruncateToWidth(kFontSmall, descs[i], kCardW - 560));

        card_val_tb_[i]->SetText(values[i]);
        const s32 vw = card_val_tb_[i]->GetWidth() + 44;
        const s32 vx = kCardX + kCardW - vw - 34;
        card_val_bg_[i]->SetX(vx);
        card_val_bg_[i]->SetWidth(vw);
        card_val_bg_[i]->SetColor(sel ? theme::kAccentBtn : theme::kAccentSoft);
        card_val_tb_[i]->SetColor(sel ? theme::kWhite : theme::kAccent);
        card_val_tb_[i]->SetX(vx + 22);
        card_val_tb_[i]->SetY(cy + 40 + (56 - card_val_tb_[i]->GetHeight()) / 2);
    }

    about_title_tb_->SetText(pinx::i18n::tr("settings.about_title") + "  ·  " + APP_TITLE + " v" + APP_VERSION);
    about_body_tb_->SetText(theme::TruncateToWidth(kFontSmall, pinx::i18n::tr("settings.about_body"), kCardW - 68));
}

} // namespace pinx::ui
