#include <ui/QueueTab.hpp>
#include <app/Format.hpp>
#include <app/I18n.hpp>

#include <cstdio>

namespace pinx::ui {
namespace {

using DState = pinx::download::DownloadManager::State;
using IState = pinx::install::InstallManager::State;

const std::string kFontLarge  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Large);
const std::string kFontMedium = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Medium);
const std::string kFontSmall  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Small);

using pinx::app::HumanSize;

} // namespace

QueueTab::QueueTab(pinx::download::DownloadManager *dl,
                   pinx::install::InstallManager   *inst)
    : downloader_(dl), installer_(inst) {}

void QueueTab::AddElementsTo(pu::ui::Layout *layout) {
    // Active Download Hero Card
    hero_bg_ = pu::ui::elm::Rectangle::New(kHeroX, kHeroY, kHeroW, kHeroH, theme::kSurface, 18);
    layout->Add(hero_bg_);

    hero_accent_ = pu::ui::elm::Rectangle::New(kHeroX, kHeroY + 20, 6, kHeroH - 40, theme::kTextMuted, 3);
    layout->Add(hero_accent_);

    phase_pill_bg_ = pu::ui::elm::Rectangle::New(kHeroX + 36, kHeroY + 32, 160, 38, theme::kSurfaceDeep, 10);
    layout->Add(phase_pill_bg_);

    phase_pill_tb_ = pu::ui::elm::TextBlock::New(kHeroX + 52, kHeroY + 40, "");
    phase_pill_tb_->SetColor(theme::kTextSecondary);
    phase_pill_tb_->SetFont(kFontSmall);
    layout->Add(phase_pill_tb_);

    cancel_btn_bg_ = pu::ui::elm::Rectangle::New(kCancelX, kCancelY, kCancelW, kCancelH, theme::kDangerBg, 12);
    layout->Add(cancel_btn_bg_);

    cancel_btn_tb_ = pu::ui::elm::TextBlock::New(kCancelX + 24, kCancelY + 12, "");
    cancel_btn_tb_->SetColor(theme::kDanger);
    cancel_btn_tb_->SetFont(kFontSmall);
    layout->Add(cancel_btn_tb_);

    display_name_text_ = pu::ui::elm::TextBlock::New(kHeroX + 36, kHeroY + 96, "");
    display_name_text_->SetColor(theme::kWhite);
    display_name_text_->SetFont(kFontLarge);
    layout->Add(display_name_text_);

    progress_bar_ = pu::ui::elm::ProgressBar::New(kHeroX + 36, kHeroY + 186, kHeroW - 72, 30, 1.0);
    progress_bar_->SetProgressColor(theme::kAccent);
    layout->Add(progress_bar_);

    status_text_elm_ = pu::ui::elm::TextBlock::New(kHeroX + 36, kHeroY + 240,
                                                   pinx::i18n::tr("queue.idle"));
    status_text_elm_->SetColor(theme::kTextSecondary);
    status_text_elm_->SetFont(kFontMedium);
    layout->Add(status_text_elm_);

    // Left Card: Up Next (Pending Queue)
    pending_card_bg_ = pu::ui::elm::Rectangle::New(kHeroX, kColY, kColW, kColH, theme::kSurface, 18);
    layout->Add(pending_card_bg_);

    pending_hdr_tb_ = pu::ui::elm::TextBlock::New(kHeroX + 32, kColY + 26, "");
    pending_hdr_tb_->SetColor(theme::kWhite);
    pending_hdr_tb_->SetFont(kFontMedium);
    layout->Add(pending_hdr_tb_);

    pending_divider_ = pu::ui::elm::Rectangle::New(kHeroX + 32, kColY + 80, kColW - 64, 2, theme::kDivider);
    layout->Add(pending_divider_);

    pending_list_tb_ = pu::ui::elm::TextBlock::New(kHeroX + 32, kColY + 104, "");
    pending_list_tb_->SetColor(theme::kTextSecondary);
    pending_list_tb_->SetFont(kFontSmall);
    layout->Add(pending_list_tb_);

    // Right Card: Completed Installs
    const s32 right_x = kHeroX + kColW + kColGap;
    done_card_bg_ = pu::ui::elm::Rectangle::New(right_x, kColY, kColW, kColH, theme::kSurface, 18);
    layout->Add(done_card_bg_);

    done_hdr_tb_ = pu::ui::elm::TextBlock::New(right_x + 32, kColY + 26, "");
    done_hdr_tb_->SetColor(theme::kWhite);
    done_hdr_tb_->SetFont(kFontMedium);
    layout->Add(done_hdr_tb_);

    done_divider_ = pu::ui::elm::Rectangle::New(right_x + 32, kColY + 80, kColW - 64, 2, theme::kDivider);
    layout->Add(done_divider_);

    done_list_tb_ = pu::ui::elm::TextBlock::New(right_x + 32, kColY + 104, "");
    done_list_tb_->SetColor(theme::kSuccess);
    done_list_tb_->SetFont(kFontSmall);
    layout->Add(done_list_tb_);

    Hide();
}

void QueueTab::Show() {
    visible_ = true;
    hero_bg_->SetVisible(true);
    hero_accent_->SetVisible(true);
    phase_pill_bg_->SetVisible(true);
    phase_pill_tb_->SetVisible(true);
    display_name_text_->SetVisible(true);
    progress_bar_->SetVisible(true);
    status_text_elm_->SetVisible(true);
    pending_card_bg_->SetVisible(true);
    pending_hdr_tb_->SetVisible(true);
    pending_divider_->SetVisible(true);
    pending_list_tb_->SetVisible(true);
    done_card_bg_->SetVisible(true);
    done_hdr_tb_->SetVisible(true);
    done_divider_->SetVisible(true);
    done_list_tb_->SetVisible(true);
    UpdateElements();
}

void QueueTab::Hide() {
    visible_ = false;
    for (auto &el : std::initializer_list<pu::ui::elm::Element::Ref>{
            hero_bg_, hero_accent_, phase_pill_bg_, phase_pill_tb_,
            cancel_btn_bg_, cancel_btn_tb_, display_name_text_, progress_bar_,
            status_text_elm_, pending_card_bg_, pending_hdr_tb_, pending_divider_,
            pending_list_tb_, done_card_bg_, done_hdr_tb_, done_divider_, done_list_tb_}) {
        if (el) el->SetVisible(false);
    }
}

bool QueueTab::IsActive() const {
    return phase_ == Phase::Downloading || phase_ == Phase::Installing;
}

void QueueTab::CancelCurrent() {
    downloader_->cancel();
    installer_->cancel();
}

void QueueTab::HandleTouch(const pu::ui::TouchPoint &tp) {
    if (!visible_ || !IsActive()) return;
    if (tp.HitsRegion(kCancelX, kCancelY, kCancelW, kCancelH)) {
        CancelCurrent();
    }
}

void QueueTab::Poll() {
    const auto dl   = downloader_->snapshot();
    const auto inst = installer_->snapshot();

    completed_names_ = inst.completed_names;

    Phase new_phase = Phase::Idle;
    if (dl.state == DState::Running || dl.state == DState::Verifying)
        new_phase = Phase::Downloading;
    else if (inst.state == IState::Running)
        new_phase = Phase::Installing;
    else if (inst.state == IState::Done || dl.state == DState::Done)
        new_phase = Phase::Done;
    else if (inst.state == IState::Failed ||
             dl.state   == DState::Failed ||
             dl.state   == DState::Canceled)
        new_phase = Phase::Failed;

    phase_       = new_phase;
    queue_names_ = inst.queue_names;
    has_warning_ = !inst.warning.empty();

    switch (phase_) {
        case Phase::Idle:
            display_name_ = pinx::i18n::tr("sidebar.no_active");
            progress_     = 0.0f;
            status_text_  = completed_names_.empty()
                ? pinx::i18n::tr("queue.idle")
                : pinx::i18n::tr("queue.all_done");
            break;

        case Phase::Downloading:
            display_name_ = dl.name.empty() ? pinx::i18n::tr("queue.downloading") : dl.name;
            if (dl.total > 0) {
                progress_ = static_cast<float>(dl.done) / static_cast<float>(dl.total);
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%d%%   ·   %s / %s",
                              static_cast<int>(progress_ * 100.f),
                              HumanSize(dl.done).c_str(), HumanSize(dl.total).c_str());
                status_text_ = buf;
            } else {
                progress_    = 0.0f;
                status_text_ = HumanSize(dl.done);
            }
            break;

        case Phase::Installing:
            display_name_ = inst.display_name.empty() ? pinx::i18n::tr("queue.installing") : inst.display_name;
            if (inst.bytes_total > 0) {
                progress_ = static_cast<float>(inst.bytes_done) /
                            static_cast<float>(inst.bytes_total);
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%d%%   ·   %s / %s",
                              static_cast<int>(progress_ * 100.f),
                              HumanSize(inst.bytes_done).c_str(), HumanSize(inst.bytes_total).c_str());
                status_text_ = buf;
            } else {
                progress_    = 0.0f;
                status_text_ = HumanSize(inst.bytes_done);
            }
            break;

        case Phase::Done:
            progress_ = 1.0f;
            if (dl.state == DState::Done && inst.state != IState::Done) {
                display_name_ = dl.name.empty() ? pinx::i18n::tr("queue.all_done") : dl.name;
                status_text_  = pinx::i18n::tr("queue.dl_done");
            } else {
                status_text_ = inst.warning.empty()
                    ? pinx::i18n::tr("queue.inst_done")
                    : pinx::i18n::tr("queue.inst_done_warn") + inst.warning;
                display_name_ = !inst.display_name.empty() ? inst.display_name : pinx::i18n::tr("queue.all_done");
            }
            break;

        case Phase::Failed:
            progress_     = 0.0f;
            display_name_ = !inst.display_name.empty() ? inst.display_name
                          : (!dl.name.empty() ? dl.name : pinx::i18n::tr("sidebar.dl_failed"));
            status_text_  = pinx::i18n::tr("queue.failed") + (inst.error.empty() ? dl.error : inst.error);
            break;
    }

    if (visible_) UpdateElements();
}

void QueueTab::UpdateElements() {
    // Phase badge & accent colors
    std::string phase_label;
    pu::ui::Color accent_clr = theme::kTextMuted;
    pu::ui::Color pill_bg    = theme::kSurfaceDeep;
    pu::ui::Color pill_fg    = theme::kTextSecondary;
    pu::ui::Color status_clr = theme::kTextSecondary;

    switch (phase_) {
        case Phase::Idle:
            phase_label = pinx::i18n::tr("sidebar.dl_idle");
            break;
        case Phase::Downloading:
            phase_label = pinx::i18n::tr("sidebar.dl_active");
            accent_clr  = theme::kAccent;
            pill_bg     = theme::kAccentSoft;
            pill_fg     = theme::kAccent;
            status_clr  = theme::kTextPrimary;
            break;
        case Phase::Installing:
            phase_label = pinx::i18n::tr("sidebar.dl_installing");
            accent_clr  = theme::kAccent;
            pill_bg     = theme::kAccentSoft;
            pill_fg     = theme::kAccent;
            status_clr  = theme::kTextPrimary;
            break;
        case Phase::Done:
            phase_label = pinx::i18n::tr("sidebar.dl_done");
            accent_clr  = has_warning_ ? theme::kQueued : theme::kSuccess;
            pill_bg     = has_warning_ ? theme::kQueuedBg : theme::kSuccessBg;
            pill_fg     = has_warning_ ? theme::kQueued : theme::kSuccess;
            status_clr  = pill_fg;
            break;
        case Phase::Failed:
            phase_label = pinx::i18n::tr("sidebar.dl_failed");
            accent_clr  = theme::kDanger;
            pill_bg     = theme::kDangerBg;
            pill_fg     = theme::kDanger;
            status_clr  = theme::kDanger;
            break;
    }

    hero_accent_->SetColor(accent_clr);
    phase_pill_bg_->SetColor(pill_bg);
    phase_pill_tb_->SetColor(pill_fg);
    SetText(phase_pill_tb_, phase_label);
    const s32 pw = phase_pill_tb_->GetWidth() + 32;
    phase_pill_bg_->SetWidth(pw);
    phase_pill_tb_->SetX(kHeroX + 36 + 16);
    phase_pill_tb_->SetY(kHeroY + 32 + (38 - phase_pill_tb_->GetHeight()) / 2);

    // Cancel button (visible only when active)
    const bool active = IsActive();
    cancel_btn_bg_->SetVisible(visible_ && active);
    cancel_btn_tb_->SetVisible(visible_ && active);
    if (active) {
        SetText(cancel_btn_tb_, std::string("\xEE\x82\xA2 ") + pinx::i18n::tr("queue.cancel"));
        cancel_btn_tb_->SetX(kCancelX + (kCancelW - cancel_btn_tb_->GetWidth()) / 2);
        cancel_btn_tb_->SetY(kCancelY + (kCancelH - cancel_btn_tb_->GetHeight()) / 2);
    }

    // Active game name, progress bar, and status line
    SetText(display_name_text_, theme::TruncateToWidth(kFontLarge, display_name_, kHeroW - 72));
    progress_bar_->SetProgressColor(accent_clr);
    progress_bar_->SetProgress(static_cast<double>(progress_));

    const auto cur = status_text_elm_->GetColor();
    if (cur.r != status_clr.r || cur.g != status_clr.g || cur.b != status_clr.b || cur.a != status_clr.a) {
        status_text_elm_->SetColor(status_clr);
    }
    SetText(status_text_elm_, theme::TruncateToWidth(kFontMedium, status_text_, kHeroW - 72));

    // Pending queue list (left card)
    {
        const std::size_t n = queue_names_.size();
        SetText(pending_hdr_tb_, pinx::i18n::trf("queue.pending_hdr", {std::to_string(n)}));
        std::string body;
        if (n == 0) {
            body = pinx::i18n::tr("queue.empty_pending");
            pending_list_tb_->SetColor(theme::kTextMuted);
        } else {
            pending_list_tb_->SetColor(theme::kTextPrimary);
            const std::size_t show = n > 8 ? 8 : n;
            for (std::size_t i = 0; i < show; ++i) {
                if (i > 0) body += "\n\n";
                body += std::to_string(i + 1) + ".  " +
                        theme::TruncateToWidth(kFontSmall, queue_names_[i], kColW - 110);
            }
            if (n > show) {
                body += "\n\n+ " + std::to_string(n - show) + " more...";
            }
        }
        SetText(pending_list_tb_, body);
    }

    // Completed installs list (right card)
    {
        const std::size_t n = completed_names_.size();
        SetText(done_hdr_tb_, pinx::i18n::trf("queue.installed_hdr", {std::to_string(n)}));
        std::string body;
        if (n == 0) {
            body = pinx::i18n::tr("queue.empty_done");
            done_list_tb_->SetColor(theme::kTextMuted);
        } else {
            done_list_tb_->SetColor(theme::kSuccess);
            const std::size_t from = n > 8 ? n - 8 : 0;
            for (std::size_t i = from; i < n; ++i) {
                if (i > from) body += "\n\n";
                body += "\xE2\x9C\x93  " +
                        theme::TruncateToWidth(kFontSmall, completed_names_[i], kColW - 110);
            }
        }
        SetText(done_list_tb_, body);
    }
}

void QueueTab::RefreshStrings() {
    if (visible_) UpdateElements();
}

void QueueTab::SetText(pu::ui::elm::TextBlock::Ref &tb, const std::string &text) {
    if (tb && tb->GetText() != text) tb->SetText(text);
}

} // namespace pinx::ui
