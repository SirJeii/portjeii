#include <ui/MainLayout.hpp>
#include <ui/MainApplication.hpp>
#include <app/Format.hpp>
#include <app/I18n.hpp>

#include <cstdio>

namespace pinx::ui {
namespace {

static constexpr const char *kTabKeys[3] = {
    "tabs.ports", "tabs.queue", "tabs.settings"
};

static const std::string kFontLarge  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Large);
static const std::string kFontMedium = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Medium);
static const std::string kFontSmall  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Small);

void SetTextIfChanged(pu::ui::elm::TextBlock::Ref &tb, const std::string &text) {
    if (tb && tb->GetText() != text) tb->SetText(text);
}

} // namespace

s32 MainLayout::NavY(const s32 idx) {
    return kNavY0 + idx * (kNavH + kNavGap);
}

MainLayout::MainLayout(MainApplication *app)
    : pu::ui::Layout(), app_(app)
{
    this->SetBackgroundColor(theme::kBgCanvas);
    BuildShell();
    BuildTabs();
    SelectTab(Tab::Browse);
    UpdateStorageBadge();
    PollLiveStatus();

    this->SetOnInput([this](const u64 kd, const u64 ku, const u64 kh,
                             const pu::ui::TouchPoint tp) {
        OnInput(kd, ku, kh, tp);
    });
}

void MainLayout::BuildShell() {
    // Sidebar background & divider
    sidebar_bg_ = pu::ui::elm::Rectangle::New(0, 0, theme::kSidebarW, theme::kScreenH, theme::kSidebarBg);
    this->Add(sidebar_bg_);

    sidebar_divider_ = pu::ui::elm::Rectangle::New(theme::kSidebarW, 0, 2, theme::kScreenH, theme::kDivider);
    this->Add(sidebar_divider_);

    // Top bar & divider
    topbar_bg_ = pu::ui::elm::Rectangle::New(theme::kContentX, 0, theme::kContentW, theme::kTopBarH, theme::kTopBarBg);
    this->Add(topbar_bg_);

    topbar_divider_ = pu::ui::elm::Rectangle::New(theme::kContentX, theme::kTopBarH, theme::kContentW, 2, theme::kDivider);
    this->Add(topbar_divider_);

    // Footer bar & divider
    footer_divider_ = pu::ui::elm::Rectangle::New(theme::kContentX, theme::kFooterY - 2, theme::kContentW, 2, theme::kDivider);
    this->Add(footer_divider_);

    footer_bg_ = pu::ui::elm::Rectangle::New(theme::kContentX, theme::kFooterY, theme::kContentW, theme::kFooterH, theme::kFooterBg);
    this->Add(footer_bg_);

    // Brand header inside sidebar
    {
        auto raw = pu::ui::render::LoadImageFromFile("romfs:/icon.jpg");
        pu::sdl2::TextureHandle::Ref th = raw ? pu::sdl2::TextureHandle::New(raw) : nullptr;
        brand_logo_ = pu::ui::elm::Image::New(24, 30, th);
        brand_logo_->SetWidth(60);
        brand_logo_->SetHeight(60);
        if (!th) brand_logo_->SetVisible(false);
        this->Add(brand_logo_);
    }

    brand_title_ = pu::ui::elm::TextBlock::New(98, 28, APP_TITLE);
    brand_title_->SetColor(theme::kWhite);
    brand_title_->SetFont(kFontMedium);
    this->Add(brand_title_);

    brand_version_ = pu::ui::elm::TextBlock::New(98, 66, std::string("v") + APP_VERSION);
    brand_version_->SetColor(theme::kTextMuted);
    brand_version_->SetFont(kFontSmall);
    this->Add(brand_version_);

    // Sidebar navigation items
    static constexpr const char *kIconPaths[3] = {
        "romfs:/download.png",
        "romfs:/queue.png",
        "romfs:/settings.png",
    };

    for (s32 i = 0; i < kTabCount; ++i) {
        const s32 ny = NavY(i);

        nav_bg_[i] = pu::ui::elm::Rectangle::New(kNavX, ny, kNavW, kNavH, theme::kSidebarBg, 14);
        this->Add(nav_bg_[i]);

        nav_accent_[i] = pu::ui::elm::Rectangle::New(kNavX, ny + 15, 5, kNavH - 30, theme::kAccent, 3);
        nav_accent_[i]->SetVisible(false);
        this->Add(nav_accent_[i]);

        auto raw = pu::ui::render::LoadImageFromFile(kIconPaths[i]);
        pu::sdl2::TextureHandle::Ref th = raw ? pu::sdl2::TextureHandle::New(raw) : nullptr;
        nav_icon_[i] = pu::ui::elm::Image::New(kNavX + 18, ny + 19, th);
        nav_icon_[i]->SetWidth(36);
        nav_icon_[i]->SetHeight(36);
        if (!th) nav_icon_[i]->SetVisible(false);
        this->Add(nav_icon_[i]);

        nav_label_[i] = pu::ui::elm::TextBlock::New(kNavX + 68, ny + 22, pinx::i18n::tr(kTabKeys[i]));
        nav_label_[i]->SetColor(theme::kTextSecondary);
        nav_label_[i]->SetFont(kFontSmall);
        this->Add(nav_label_[i]);
    }

    // Downloads count badge (on Queue nav item)
    {
        const s32 qy = NavY(static_cast<s32>(Tab::Queue));
        queue_badge_bg_ = pu::ui::elm::Rectangle::New(kNavX + kNavW - 52, qy + 20, 38, 34, theme::kAccentBtn, 12);
        queue_badge_bg_->SetVisible(false);
        this->Add(queue_badge_bg_);

        queue_badge_tb_ = pu::ui::elm::TextBlock::New(kNavX + kNavW - 40, qy + 25, "");
        queue_badge_tb_->SetColor(theme::kWhite);
        queue_badge_tb_->SetFont(kFontSmall);
        queue_badge_tb_->SetVisible(false);
        this->Add(queue_badge_tb_);
    }

    // Mini live-download monitor card pinned at bottom of sidebar
    mini_card_bg_ = pu::ui::elm::Rectangle::New(kMiniX, kMiniY, kMiniW, kMiniH, theme::kSurface, 16);
    this->Add(mini_card_bg_);

    mini_status_dot_ = pu::ui::elm::Rectangle::New(kMiniX + 18, kMiniY + 24, 12, 12, theme::kTextMuted, 6);
    this->Add(mini_status_dot_);

    mini_status_tb_ = pu::ui::elm::TextBlock::New(kMiniX + 40, kMiniY + 18, pinx::i18n::tr("sidebar.dl_idle"));
    mini_status_tb_->SetColor(theme::kTextSecondary);
    mini_status_tb_->SetFont(kFontSmall);
    this->Add(mini_status_tb_);

    mini_name_tb_ = pu::ui::elm::TextBlock::New(kMiniX + 18, kMiniY + 62, pinx::i18n::tr("sidebar.no_active"));
    mini_name_tb_->SetColor(theme::kTextPrimary);
    mini_name_tb_->SetFont(kFontSmall);
    this->Add(mini_name_tb_);

    mini_progress_ = pu::ui::elm::ProgressBar::New(kMiniX + 18, kMiniY + 122, kMiniW - 36, 16, 1.0);
    mini_progress_->SetProgressColor(theme::kAccent);
    mini_progress_->SetProgress(0.0);
    this->Add(mini_progress_);

    mini_meta_tb_ = pu::ui::elm::TextBlock::New(kMiniX + 18, kMiniY + 156, pinx::i18n::tr("sidebar.tap_queue"));
    mini_meta_tb_->SetColor(theme::kTextMuted);
    mini_meta_tb_->SetFont(kFontSmall);
    this->Add(mini_meta_tb_);

    // Top bar title + storage destination pill
    content_title_ = pu::ui::elm::TextBlock::New(theme::kInnerX, 20, "");
    content_title_->SetColor(theme::kWhite);
    content_title_->SetFont(kFontLarge);
    this->Add(content_title_);

    storage_pill_bg_ = pu::ui::elm::Rectangle::New(theme::kScreenW - 260, 22, 220, 44, theme::kSurface, 12);
    this->Add(storage_pill_bg_);

    storage_pill_tb_ = pu::ui::elm::TextBlock::New(theme::kScreenW - 240, 31, "");
    storage_pill_tb_->SetColor(theme::kAccent);
    storage_pill_tb_->SetFont(kFontSmall);
    this->Add(storage_pill_tb_);

    // Footer control hints
    footer_hint_tb_ = pu::ui::elm::TextBlock::New(theme::kInnerX, theme::kFooterY + 18, "");
    footer_hint_tb_->SetColor(theme::kTextSecondary);
    footer_hint_tb_->SetFont(kFontSmall);
    this->Add(footer_hint_tb_);
}

void MainLayout::BuildTabs() {
    browse_   = std::make_unique<BrowseTab>(app_->GetConfig(),
                                            app_->GetDownloader(),
                                            app_->GetInstaller());
    queue_    = std::make_unique<QueueTab>(app_->GetDownloader(),
                                           app_->GetInstaller());
    settings_ = std::make_unique<SettingsTab>(app_->GetConfig(), [this]() {
        browse_->reload();
    }, [this]() {
        pinx::i18n::Init(app_->GetConfig()->language);
        RefreshStrings();
    }, [this]() {
        UpdateStorageBadge();
    });

    details_ = std::make_unique<DetailsTab>();
    browse_->SetOnShowDetails([this](const BrowseTab::GridEntry &entry) {
        ShowDetails(entry);
    });

    browse_->AddElementsTo(this);
    queue_->AddElementsTo(this);
    settings_->AddElementsTo(this);
    details_->AddElementsTo(this);
}

void MainLayout::SelectTab(Tab t) {
    current_tab_ = t;

    browse_->Hide();
    queue_->Hide();
    settings_->Hide();
    details_->Hide();

    switch (t) {
        case Tab::Browse:   browse_->Show();   break;
        case Tab::Queue:    queue_->Show();    break;
        case Tab::Settings: settings_->Show(); break;
        default: break;
    }

    content_title_->SetText(pinx::i18n::tr(kTabKeys[static_cast<u8>(t)]));
    UpdateSidebarNav();
    UpdateFooterHints();
}

void MainLayout::ShowDetails(const BrowseTab::GridEntry &entry) {
    browse_->Hide();
    details_->Show(entry,
                   browse_->IsQueued(entry.url),
                   browse_->IsInstalled(entry.url),
                   app_->GetConfig()->install_to_nand);
    content_title_->SetText(pinx::i18n::tr("tabs.details"));
    UpdateFooterHints();
}

void MainLayout::HideDetails() {
    details_->Hide();
    browse_->Show();
    content_title_->SetText(pinx::i18n::tr(kTabKeys[static_cast<u8>(Tab::Browse)]));
    UpdateFooterHints();
}

void MainLayout::QueueFromDetails() {
    if (!details_->CanQueue()) return;
    browse_->Enqueue(details_->Entry());
    HideDetails();
}

void MainLayout::OnSettingsChanged() {
    UpdateStorageBadge();
    browse_->reload();
    SelectTab(Tab::Browse);
}

void MainLayout::UpdateSidebarNav() {
    for (s32 i = 0; i < kTabCount; ++i) {
        const bool active = (i == static_cast<s32>(current_tab_));
        nav_bg_[i]->SetColor(active ? theme::kSurfaceFocus : theme::kSidebarBg);
        nav_accent_[i]->SetVisible(active);
        nav_label_[i]->SetColor(active ? theme::kWhite : theme::kTextSecondary);
    }
}

void MainLayout::UpdateStorageBadge() {
    const std::string label = app_->GetConfig()->install_to_nand
        ? pinx::i18n::tr("settings.nand")
        : pinx::i18n::tr("settings.sd_card");
    const std::string pill = pinx::i18n::tr("details.info_dest") + ": " + label;
    storage_pill_tb_->SetText(pill);
    const s32 tw = storage_pill_tb_->GetWidth();
    const s32 pw = tw + 36;
    const s32 px = theme::kScreenW - theme::kPadX - pw;
    storage_pill_bg_->SetX(px);
    storage_pill_bg_->SetWidth(pw);
    storage_pill_tb_->SetX(px + 18);
    storage_pill_tb_->SetY(22 + (44 - storage_pill_tb_->GetHeight()) / 2);
}

void MainLayout::UpdateFooterHints() {
    std::string h;
    if (details_->IsVisible()) {
        if (details_->CanQueue()) {
            const std::string verb = details_->Entry().is_installable
                ? pinx::i18n::tr("details.install")
                : pinx::i18n::tr("details.download");
            h += "\xEE\x82\xA0 " + verb + "     ";
        }
        h += "\xEE\x82\xA1 " + pinx::i18n::tr("hints.back") +
             "     \xEE\x82\xB5 " + pinx::i18n::tr("hints.exit");
    } else if (current_tab_ == Tab::Browse) {
        h = std::string("\xEE\x82\xA0 ") + pinx::i18n::tr("hints.queue_open") +
            "     \xEE\x82\xA2 " + pinx::i18n::tr("hints.quick_queue") +
            "     \xEE\x82\xA3 " + pinx::i18n::tr("hints.view") +
            "     L/R " + pinx::i18n::tr("hints.page") +
            "     ZL/ZR " + pinx::i18n::tr("hints.tabs") +
            "     \xEE\x82\xB5 " + pinx::i18n::tr("hints.exit");
    } else if (current_tab_ == Tab::Queue) {
        if (queue_->IsActive()) {
            h += "\xEE\x82\xA2 " + pinx::i18n::tr("queue.cancel") + "     ";
        }
        h += "\xEE\x82\xA1 " + pinx::i18n::tr("hints.back_menu") +
             "     ZL/ZR " + pinx::i18n::tr("hints.tabs") +
             "     \xEE\x82\xB5 " + pinx::i18n::tr("hints.exit");
    } else {
        h = std::string("\xEE\x82\xA0 ") + pinx::i18n::tr("hints.edit") +
            "     \xEE\x82\xA1 " + pinx::i18n::tr("hints.back_menu") +
            "     ZL/ZR " + pinx::i18n::tr("hints.tabs") +
            "     \xEE\x82\xB5 " + pinx::i18n::tr("hints.exit");
    }
    SetTextIfChanged(footer_hint_tb_, h);
}

void MainLayout::PollLiveStatus() {
    using DState = pinx::download::DownloadManager::State;
    using IState = pinx::install::InstallManager::State;

    const auto dl   = app_->GetDownloader()->snapshot();
    const auto inst = app_->GetInstaller()->snapshot();

    const bool dl_active   = (dl.state == DState::Running || dl.state == DState::Verifying);
    const bool inst_active = (inst.state == IState::Running);
    const std::size_t pending_count = inst.queue_names.size() + (dl_active || inst_active ? 1 : 0);

    // Update live Downloads nav count badge
    if (pending_count > 0) {
        const std::string badge_str = pending_count > 99 ? "99+" : std::to_string(pending_count);
        SetTextIfChanged(queue_badge_tb_, badge_str);
        const s32 bw = queue_badge_tb_->GetWidth() + 20;
        const s32 bx = kNavX + kNavW - bw - 12;
        const s32 qy = NavY(static_cast<s32>(Tab::Queue));
        queue_badge_bg_->SetX(bx);
        queue_badge_bg_->SetWidth(bw);
        queue_badge_tb_->SetX(bx + (bw - queue_badge_tb_->GetWidth()) / 2);
        queue_badge_tb_->SetY(qy + 20 + (34 - queue_badge_tb_->GetHeight()) / 2);
        queue_badge_bg_->SetVisible(true);
        queue_badge_tb_->SetVisible(true);
    } else {
        queue_badge_bg_->SetVisible(false);
        queue_badge_tb_->SetVisible(false);
    }

    // Update sidebar mini-downloader widget
    const s32 max_text_w = kMiniW - 36;
    if (dl_active) {
        mini_status_dot_->SetColor(theme::kAccent);
        mini_progress_->SetProgressColor(theme::kAccent);
        SetTextIfChanged(mini_status_tb_, pinx::i18n::tr("sidebar.dl_active"));
        const std::string nm = dl.name.empty() ? pinx::i18n::tr("queue.downloading") : dl.name;
        SetTextIfChanged(mini_name_tb_, theme::TruncateToWidth(kFontSmall, nm, max_text_w));
        if (dl.total > 0) {
            const double p = static_cast<double>(dl.done) / static_cast<double>(dl.total);
            mini_progress_->SetProgress(p);
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%d%%  ·  %s",
                          static_cast<int>(p * 100.0),
                          pinx::app::HumanSize(dl.total).c_str());
            SetTextIfChanged(mini_meta_tb_, buf);
        } else {
            mini_progress_->SetProgress(0.0);
            SetTextIfChanged(mini_meta_tb_, pinx::app::HumanSize(dl.done));
        }
    } else if (inst_active) {
        mini_status_dot_->SetColor(theme::kAccent);
        mini_progress_->SetProgressColor(theme::kAccent);
        SetTextIfChanged(mini_status_tb_, pinx::i18n::tr("sidebar.dl_installing"));
        const std::string nm = inst.display_name.empty() ? pinx::i18n::tr("queue.installing") : inst.display_name;
        SetTextIfChanged(mini_name_tb_, theme::TruncateToWidth(kFontSmall, nm, max_text_w));
        if (inst.bytes_total > 0) {
            const double p = static_cast<double>(inst.bytes_done) / static_cast<double>(inst.bytes_total);
            mini_progress_->SetProgress(p);
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%d%%  ·  %s",
                          static_cast<int>(p * 100.0),
                          pinx::app::HumanSize(inst.bytes_total).c_str());
            SetTextIfChanged(mini_meta_tb_, buf);
        } else {
            mini_progress_->SetProgress(0.0);
            SetTextIfChanged(mini_meta_tb_, pinx::app::HumanSize(inst.bytes_done));
        }
    } else if (inst.state == IState::Done || dl.state == DState::Done) {
        mini_status_dot_->SetColor(theme::kSuccess);
        mini_progress_->SetProgressColor(theme::kSuccess);
        mini_progress_->SetProgress(1.0);
        SetTextIfChanged(mini_status_tb_, pinx::i18n::tr("sidebar.dl_done"));
        const std::string nm = !inst.display_name.empty() ? inst.display_name
                             : (!dl.name.empty() ? dl.name : pinx::i18n::tr("queue.all_done"));
        SetTextIfChanged(mini_name_tb_, theme::TruncateToWidth(kFontSmall, nm, max_text_w));
        SetTextIfChanged(mini_meta_tb_, theme::TruncateToWidth(kFontSmall, pinx::i18n::tr("sidebar.tap_queue"), max_text_w));
    } else if (inst.state == IState::Failed || dl.state == DState::Failed || dl.state == DState::Canceled) {
        mini_status_dot_->SetColor(theme::kDanger);
        mini_progress_->SetProgressColor(theme::kDanger);
        mini_progress_->SetProgress(0.0);
        SetTextIfChanged(mini_status_tb_, pinx::i18n::tr("sidebar.dl_failed"));
        const std::string err = inst.error.empty() ? dl.error : inst.error;
        SetTextIfChanged(mini_name_tb_, theme::TruncateToWidth(kFontSmall, err.empty() ? pinx::i18n::tr("sidebar.dl_failed") : err, max_text_w));
        SetTextIfChanged(mini_meta_tb_, theme::TruncateToWidth(kFontSmall, pinx::i18n::tr("sidebar.tap_queue"), max_text_w));
    } else {
        mini_status_dot_->SetColor(theme::kTextMuted);
        mini_progress_->SetProgressColor(theme::kAccent);
        mini_progress_->SetProgress(0.0);
        SetTextIfChanged(mini_status_tb_, pinx::i18n::tr("sidebar.dl_idle"));
        SetTextIfChanged(mini_name_tb_, theme::TruncateToWidth(kFontSmall, pinx::i18n::tr("sidebar.no_active"), max_text_w));
        SetTextIfChanged(mini_meta_tb_, theme::TruncateToWidth(kFontSmall, pinx::i18n::tr("sidebar.tap_queue"), max_text_w));
    }
}

void MainLayout::RefreshStrings() {
    for (s32 i = 0; i < kTabCount; ++i) {
        nav_label_[i]->SetText(pinx::i18n::tr(kTabKeys[i]));
    }
    if (details_->IsVisible()) {
        content_title_->SetText(pinx::i18n::tr("tabs.details"));
    } else {
        content_title_->SetText(pinx::i18n::tr(kTabKeys[static_cast<u8>(current_tab_)]));
    }
    UpdateStorageBadge();
    UpdateFooterHints();
    PollLiveStatus();
    browse_->RefreshStrings();
    queue_->RefreshStrings();
    settings_->RefreshStrings();
    details_->RefreshStrings();
}

void MainLayout::OnInput(u64 kd, u64 /*ku*/, u64 /*kh*/, pu::ui::TouchPoint tp) {
    if (kd & HidNpadButton_Plus) {
        app_->GetDownloader()->cancel();
        app_->GetInstaller()->cancel();
        app_->CloseWithFadeOut();
        return;
    }

    // Touch on sidebar navigation or mini-download widget works from anywhere
    if (!tp.IsEmpty()) {
        for (s32 i = 0; i < kTabCount; ++i) {
            if (tp.HitsRegion(kNavX, NavY(i), kNavW, kNavH)) {
                SelectTab(static_cast<Tab>(i));
                return;
            }
        }
        if (tp.HitsRegion(kMiniX, kMiniY, kMiniW, kMiniH)) {
            SelectTab(Tab::Queue);
            return;
        }
    }

    // Details overlay takes priority over tab input
    if (details_->IsVisible()) {
        if (kd & HidNpadButton_B) {
            HideDetails();
        } else if (kd & HidNpadButton_A) {
            QueueFromDetails();
        } else if (!tp.IsEmpty()) {
            if (details_->HitsAction(tp)) {
                QueueFromDetails();
            } else if (tp.HitsRegion(theme::kContentX, 0, theme::kContentW, theme::kTopBarH)) {
                HideDetails();
            }
        }
    } else {
        // Quick tab switching with ZL / ZR
        if (kd & HidNpadButton_ZL) {
            const s32 prev = (static_cast<s32>(current_tab_) + kTabCount - 1) % kTabCount;
            SelectTab(static_cast<Tab>(prev));
            return;
        }
        if (kd & HidNpadButton_ZR) {
            const s32 next = (static_cast<s32>(current_tab_) + 1) % kTabCount;
            SelectTab(static_cast<Tab>(next));
            return;
        }

        if (current_tab_ == Tab::Browse) {
            if (!browse_->HandleInput(kd)) {
                // B at root of Library does nothing (already on main library screen)
            }
            if (!tp.IsEmpty()) {
                browse_->HandleTouch(tp);
            }
        } else if (current_tab_ == Tab::Queue) {
            if (kd & HidNpadButton_B) {
                SelectTab(Tab::Browse);
                return;
            }
            if ((kd & HidNpadButton_X) && queue_->IsActive()) {
                queue_->CancelCurrent();
            }
            if (!tp.IsEmpty()) {
                queue_->HandleTouch(tp);
            }
        } else if (current_tab_ == Tab::Settings) {
            if (kd & HidNpadButton_B) {
                SelectTab(Tab::Browse);
                return;
            }
            settings_->HandleInput(kd);
            if (!tp.IsEmpty()) {
                settings_->HandleTouch(tp);
            }
        }
    }

    browse_->Poll();
    queue_->Poll();
    settings_->Poll();

    if (++status_poll_frame_ >= 10) {
        status_poll_frame_ = 0;
        PollLiveStatus();
        if (current_tab_ == Tab::Queue) {
            UpdateFooterHints();
        }
    }
}

} // namespace pinx::ui
