#include <ui/BrowseTab.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sys/stat.h>

#include <app/Format.hpp>
#include <app/I18n.hpp>
#include <catalog/IndexParser.hpp>
#include <catalog/TinfoilDecryptor.hpp>
#include <net/HttpClient.hpp>

namespace pinx::ui {
namespace {

const std::string kFontSmall  = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Small);
const std::string kFontMedium = pu::ui::GetDefaultFont(pu::ui::DefaultFontSize::Medium);

constexpr const char *kIconCacheDir = "sdmc:/switch/PortNX/icons";

std::unordered_map<std::string, std::vector<uint8_t>> s_icon_cache;

std::uint64_t fnv1a64(const std::string &s) {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

std::string iconCachePath(const std::string &url) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s/%016llx.jpg", kIconCacheDir,
                  static_cast<unsigned long long>(fnv1a64(url)));
    return buf;
}

std::vector<uint8_t> loadIconFromDisk(const std::string &url) {
    FILE *f = fopen(iconCachePath(url).c_str(), "rb");
    if (!f) return {};
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return {}; }
    std::vector<uint8_t> buf(static_cast<std::size_t>(sz));
    fread(buf.data(), 1, buf.size(), f);
    fclose(f);
    return buf;
}

void saveIconToDisk(const std::string &url, const std::vector<uint8_t> &data) {
    mkdir(kIconCacheDir, 0777);
    FILE *f = fopen(iconCachePath(url).c_str(), "wb");
    if (!f) return;
    fwrite(data.data(), 1, data.size(), f);
    fclose(f);
}

std::string Upper(std::string s) {
    for (char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

using pinx::app::HumanSize;

struct IconThreadArgs {
    std::shared_ptr<BrowseTab::IconState> state;
    std::uint32_t                         gen;
    std::vector<std::string>              urls;
    pinx::net::HttpOptions                opts;
};

void iconThreadFunc(void *arg) {
    auto *a = static_cast<IconThreadArgs *>(arg);
    for (const auto &iurl : a->urls) {
        if (a->state->gen.load() != a->gen) break;

        pinx::net::HttpOptions icon_opts = a->opts;
        icon_opts.timeout_ms = 5000;
        icon_opts.extra_headers.clear();

        const pinx::net::HttpResponse res = pinx::net::Get(iurl, icon_opts);
        if (res.success && !res.body.empty()) {
            BrowseTab::IconResult r;
            r.gen = a->gen;
            r.url = iurl;
            r.bytes.assign(res.body.begin(), res.body.end());
            saveIconToDisk(iurl, r.bytes);
            std::lock_guard<std::mutex> lk(a->state->mtx);
            a->state->results.push_back(std::move(r));
        }
    }
    delete a;
}

struct FetchThreadArgs {
    std::shared_ptr<BrowseTab::CatalogFetch> fetch;
};

void fetchThreadFunc(void *arg) {
    auto *a = static_cast<FetchThreadArgs *>(arg);
    auto &f = *a->fetch;

    const pinx::net::HttpResponse res = pinx::net::Get(f.url, f.opts);
    if (!res.success) {
        f.error = res.error;
        f.ready.store(true);
        delete a;
        return;
    }

    std::string body = res.body;
    if (body.size() >= 7 && body.compare(0, 7, "TINFOIL") == 0) {
        const std::optional<std::string> decrypted = pinx::catalog::TryTinfoilDecrypt(body);
        if (!decrypted) {
            f.error = "Decryption failed (missing or wrong key?).";
            f.ready.store(true);
            delete a;
            return;
        }
        body = *decrypted;
    }

    f.body    = std::move(body);
    f.success = true;
    f.ready.store(true);
    delete a;
}

} // namespace

BrowseTab::BrowseTab(pinx::app::Config *cfg,
                     pinx::download::DownloadManager *dl,
                     pinx::install::InstallManager *inst)
    : config(cfg), downloader(dl), installer(inst),
      icon_state_(std::make_shared<IconState>()) {
    pending_initial_load_ = true;
}

BrowseTab::~BrowseTab() {
    ++icon_state_->gen;
    if (icon_thread_running_) {
        threadWaitForExit(&icon_thread_);
        threadClose(&icon_thread_);
    }
    if (fetch_thread_running_) {
        threadWaitForExit(&fetch_thread_);
        threadClose(&fetch_thread_);
    }
}

void BrowseTab::AddElementsTo(pu::ui::Layout *layout) {
    // Sub-toolbar
    count_tb_ = pu::ui::elm::TextBlock::New(kGridX, kToolbarY + 10, "");
    count_tb_->SetColor(theme::kTextSecondary);
    count_tb_->SetFont(kFontSmall);
    layout->Add(count_tb_);

    view_pill_bg_ = pu::ui::elm::Rectangle::New(theme::kInnerX + theme::kInnerW - 380, kToolbarY, 160, kToolbarH, theme::kSurface, 12);
    layout->Add(view_pill_bg_);

    view_pill_tb_ = pu::ui::elm::TextBlock::New(theme::kInnerX + theme::kInnerW - 360, kToolbarY + 10, "");
    view_pill_tb_->SetColor(theme::kTextPrimary);
    view_pill_tb_->SetFont(kFontSmall);
    layout->Add(view_pill_tb_);

    page_pill_bg_ = pu::ui::elm::Rectangle::New(theme::kInnerX + theme::kInnerW - 200, kToolbarY, 200, kToolbarH, theme::kSurface, 12);
    layout->Add(page_pill_bg_);

    page_tb_ = pu::ui::elm::TextBlock::New(theme::kInnerX + theme::kInnerW - 180, kToolbarY + 10, "");
    page_tb_->SetColor(theme::kTextSecondary);
    page_tb_->SetFont(kFontSmall);
    layout->Add(page_tb_);

    // Empty / loading state message
    status_tb_ = pu::ui::elm::TextBlock::New(kGridX + 40, kGridY + 260,
                                              pinx::i18n::tr("browse.loading"));
    status_tb_->SetColor(theme::kTextSecondary);
    status_tb_->SetFont(kFontMedium);
    layout->Add(status_tb_);

    // Game cards / list rows
    for (s32 i = 0; i < kMaxCells; ++i) {
        const s32 col = i % kGridCols;
        const s32 row = i / kGridCols;
        const s32 cx  = kGridX + col * (kCellW + kColGap);
        const s32 cy  = kGridY + row * (kCellH + kRowGap);

        cell_focus_[i] = pu::ui::elm::Rectangle::New(cx - 4, cy - 4, kCellW + 8, kCellH + 8, theme::kAccent, 18);
        cell_focus_[i]->SetVisible(false);
        layout->Add(cell_focus_[i]);

        cell_bg_[i] = pu::ui::elm::Rectangle::New(cx, cy, kCellW, kCellH, theme::kSurface, 16);
        layout->Add(cell_bg_[i]);

        cell_cover_bg_[i] = pu::ui::elm::Rectangle::New(cx + (kCellW - kIconSz) / 2, cy + 18, kIconSz, kIconSz, theme::kSurfaceDeep, 12);
        layout->Add(cell_cover_bg_[i]);

        pu::sdl2::TextureHandle::Ref empty_th = nullptr;
        cell_img_[i] = pu::ui::elm::Image::New(cx + (kCellW - kIconSz) / 2, cy + 18, empty_th);
        cell_img_[i]->SetWidth(kIconSz);
        cell_img_[i]->SetHeight(kIconSz);
        cell_img_[i]->SetVisible(false);
        layout->Add(cell_img_[i]);

        cell_fallback_[i] = pu::ui::elm::TextBlock::New(cx, cy, "");
        cell_fallback_[i]->SetColor(theme::kTextMuted);
        cell_fallback_[i]->SetFont(kFontMedium);
        layout->Add(cell_fallback_[i]);

        cell_badge_bg_[i] = pu::ui::elm::Rectangle::New(cx, cy, 100, 30, theme::kQueuedBg, 10);
        cell_badge_bg_[i]->SetVisible(false);
        layout->Add(cell_badge_bg_[i]);

        cell_badge_tb_[i] = pu::ui::elm::TextBlock::New(cx, cy, "");
        cell_badge_tb_[i]->SetColor(theme::kQueued);
        cell_badge_tb_[i]->SetFont(kFontSmall);
        cell_badge_tb_[i]->SetVisible(false);
        layout->Add(cell_badge_tb_[i]);

        cell_lbl_[i] = pu::ui::elm::TextBlock::New(cx + 18, cy + 272, "");
        cell_lbl_[i]->SetColor(theme::kTextPrimary);
        cell_lbl_[i]->SetFont(kFontSmall);
        layout->Add(cell_lbl_[i]);

        cell_meta_[i] = pu::ui::elm::TextBlock::New(cx + 18, cy + 318, "");
        cell_meta_[i]->SetColor(theme::kTextSecondary);
        cell_meta_[i]->SetFont(kFontSmall);
        layout->Add(cell_meta_[i]);
    }

    // Floating toast notification
    toast_bg_ = pu::ui::elm::Rectangle::New(theme::kScreenW - 640, 102, 600, 56, theme::kSuccessBg, 14);
    toast_bg_->SetVisible(false);
    layout->Add(toast_bg_);

    toast_tb_ = pu::ui::elm::TextBlock::New(theme::kScreenW - 616, 116, "");
    toast_tb_->SetColor(theme::kSuccess);
    toast_tb_->SetFont(kFontSmall);
    toast_tb_->SetVisible(false);
    layout->Add(toast_tb_);

    Hide();
}

void BrowseTab::RefreshStrings() {
    UpdateGridCells();
}

void BrowseTab::Show() {
    visible_ = true;
    UpdateGridCells();
}

void BrowseTab::Hide() {
    visible_ = false;
    if (status_tb_)    status_tb_->SetVisible(false);
    if (count_tb_)     count_tb_->SetVisible(false);
    if (view_pill_bg_) view_pill_bg_->SetVisible(false);
    if (view_pill_tb_) view_pill_tb_->SetVisible(false);
    if (page_pill_bg_) page_pill_bg_->SetVisible(false);
    if (page_tb_)      page_tb_->SetVisible(false);

    for (s32 i = 0; i < kMaxCells; ++i) {
        if (cell_focus_[i])    cell_focus_[i]->SetVisible(false);
        if (cell_bg_[i])       cell_bg_[i]->SetVisible(false);
        if (cell_cover_bg_[i]) cell_cover_bg_[i]->SetVisible(false);
        if (cell_img_[i])      cell_img_[i]->SetVisible(false);
        if (cell_fallback_[i]) cell_fallback_[i]->SetVisible(false);
        if (cell_badge_bg_[i]) cell_badge_bg_[i]->SetVisible(false);
        if (cell_badge_tb_[i]) cell_badge_tb_[i]->SetVisible(false);
        if (cell_lbl_[i])      cell_lbl_[i]->SetVisible(false);
        if (cell_meta_[i])     cell_meta_[i]->SetVisible(false);
    }
}

void BrowseTab::Poll() {
    if (toast_countdown_ > 0) {
        --toast_countdown_;
        if (toast_countdown_ == 0) {
            toast_bg_->SetVisible(false);
            toast_tb_->SetVisible(false);
        }
    }

    if (!visible_) return;

    if (pending_initial_load_) {
        pending_initial_load_ = false;
        showMessage(pinx::i18n::tr("browse.loading"));
        reload();
    }

    tickFetch();

    if (++sync_frame_ >= 30) {
        sync_frame_ = 0;
        SyncQueuedUrls();
    }

    if (icon_pending_schedule_) {
        icon_pending_schedule_ = false;
        scheduleIcons();
    }

    tickIcons();
}

void BrowseTab::reload() {
    queued_urls_.clear();
    entries_.clear();
    nav_stack.clear();
    grid_page_ = 0;
    grid_sel_  = 0;
    is_loading_ = true;
    if (status_tb_) status_tb_->SetText(pinx::i18n::tr("browse.loading"));
    UpdateGridCells();

    const std::string index_url = config->EffectiveServerUrl();
    if (index_url.empty()) {
        is_loading_ = false;
        if (status_tb_) status_tb_->SetText(pinx::i18n::tr("browse.no_server"));
        UpdateGridCells();
        return;
    }
    startFetch(index_url, true);
}

void BrowseTab::startFetch(const std::string &url, bool push) {
    if (fetch_thread_running_) {
        threadWaitForExit(&fetch_thread_);
        threadClose(&fetch_thread_);
        fetch_thread_running_ = false;
    }
    pending_fetch_.reset();

    icon_items_.clear();
    icon_pending_schedule_ = false;
    ++icon_state_->gen;

    if (push) nav_stack.push_back(url);

    entries_.clear();
    grid_page_ = 0;
    grid_sel_  = 0;
    is_loading_ = true;
    showMessage(pinx::i18n::tr("browse.loading"));

    pinx::net::HttpOptions opts;
    opts.verify_tls         = false;
    opts.timeout_ms         = 20000;
    opts.connect_timeout_ms = 8000;
    opts.extra_headers.push_back("Accept: application/json");

    auto fetch   = std::make_shared<CatalogFetch>();
    fetch->url   = url;
    fetch->push  = push;
    fetch->opts  = opts;
    pending_fetch_ = fetch;

    auto *args = new FetchThreadArgs{fetch};
    const Result rc = threadCreate(&fetch_thread_, fetchThreadFunc, args,
                                   fetch_stack_, kFetchStackSize, 0x2C, -2);
    if (R_SUCCEEDED(rc)) {
        threadStart(&fetch_thread_);
        fetch_thread_running_ = true;
    } else {
        delete args;
        is_loading_ = false;
        showMessage(pinx::i18n::tr("browse.thread_error"));
    }
}

void BrowseTab::tickFetch() {
    if (!pending_fetch_ || !pending_fetch_->ready.load()) return;

    auto fetch = std::move(pending_fetch_);
    if (fetch_thread_running_) {
        threadWaitForExit(&fetch_thread_);
        threadClose(&fetch_thread_);
        fetch_thread_running_ = false;
    }

    if (!fetch->success) {
        is_loading_ = false;
        showMessage(pinx::i18n::tr("browse.fetch_failed") + fetch->error);
        return;
    }

    const pinx::catalog::ParseResult parsed =
        pinx::catalog::ParseIndex(fetch->body, fetch->url);
    if (!parsed.ok) {
        is_loading_ = false;
        showMessage(pinx::i18n::tr("browse.invalid_index") + parsed.error);
        return;
    }

    entries_.clear();
    grid_page_ = 0;
    grid_sel_  = 0;

    if (nav_stack.size() > 1) {
        GridEntry back;
        back.name      = pinx::i18n::tr("browse.back_name");
        back.meta_line = pinx::i18n::tr("browse.back_meta");
        back.is_back   = true;
        entries_.push_back(back);
    }

    if (parsed.items.empty()) {
        const std::string msg = parsed.message.empty() ? pinx::i18n::tr("browse.no_items") : parsed.message;
        is_loading_ = false;
        showMessage(msg);
        UpdateGridCells();
        return;
    }

    for (const auto &item : parsed.items) {
        GridEntry e;
        e.name      = item.name;
        e.url       = item.url;
        e.icon_url  = item.icon_url;
        e.filename  = item.filename.empty() ? item.name : item.filename;
        e.format    = item.format;
        e.version   = item.version;
        e.sha256    = item.sha256;
        e.size      = item.size;
        e.title_id  = item.title_id;
        e.size_authoritative = item.size_authoritative;
        e.is_directory = (item.kind == pinx::catalog::EntryKind::Directory);
        e.description  = item.description;
        e.notes        = item.notes;
        e.publisher    = item.publisher;
        e.region       = item.region;
        e.genre        = item.genre;
        e.ported_from  = item.ported_from;
        e.release_date = item.release_date;

        if (!e.is_directory) {
            std::string lower = e.filename;
            std::transform(lower.begin(), lower.end(), lower.begin(),
                [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
            e.is_installable = lower.size() >= 4 && (
                lower.substr(lower.size() - 4) == ".nsp" ||
                lower.substr(lower.size() - 4) == ".nsz" ||
                lower.substr(lower.size() - 4) == ".xci" ||
                lower.substr(lower.size() - 4) == ".xcz");
        }

        if (e.is_directory) {
            e.meta_line = pinx::i18n::tr("browse.folder");
        } else {
            if (e.size > 0) e.meta_line = HumanSize(e.size);
            if (!e.format.empty()) {
                e.meta_line += (e.meta_line.empty() ? "" : "  ·  ") + Upper(e.format);
            }
            if (!e.version.empty()) {
                e.meta_line += (e.meta_line.empty() ? "" : "  ·  v") + e.version;
            }
        }

        if (!e.icon_url.empty()) {
            icon_items_[e.icon_url] = entries_.size();
        }

        entries_.push_back(std::move(e));
    }

    is_loading_ = false;
    SyncQueuedUrls();
    UpdateGridCells();

    if (!icon_items_.empty()) {
        icon_pending_opts_     = fetch->opts;
        icon_pending_schedule_ = true;
    }
}

void BrowseTab::showMessage(const std::string &msg) {
    if (status_tb_) status_tb_->SetText(msg);
    UpdateGridCells();
}

void BrowseTab::UpdateGridCells() {
    if (!status_tb_) return;

    const s32 page_sz = PageSize();
    const s32 n       = static_cast<s32>(entries_.size());
    const s32 base    = grid_page_ * page_sz;

    // Sub-toolbar pills
    const bool show_toolbar = visible_ && !is_loading_ && n > 0;
    count_tb_->SetVisible(show_toolbar);
    view_pill_bg_->SetVisible(show_toolbar);
    view_pill_tb_->SetVisible(show_toolbar);
    page_pill_bg_->SetVisible(show_toolbar);
    page_tb_->SetVisible(show_toolbar);

    if (show_toolbar) {
        const s32 total_pages = (n + page_sz - 1) / page_sz;
        const std::string count_str = pinx::i18n::trf("browse.count_fmt", {std::to_string(n)});
        if (count_tb_->GetText() != count_str) count_tb_->SetText(count_str);

        const std::string page_str = pinx::i18n::trf("browse.page_fmt", {
            std::to_string(grid_page_ + 1),
            std::to_string(total_pages)
        });
        if (page_tb_->GetText() != page_str) page_tb_->SetText(page_str);
        const s32 pw = page_tb_->GetWidth() + 36;
        const s32 px = theme::kInnerX + theme::kInnerW - pw;
        page_pill_bg_->SetX(px);
        page_pill_bg_->SetWidth(pw);
        page_tb_->SetX(px + 18);
        page_tb_->SetY(kToolbarY + (kToolbarH - page_tb_->GetHeight()) / 2);

        const std::string view_str = std::string("\xEE\x82\xA3 ") +
            (view_mode_ == ViewMode::Grid ? pinx::i18n::tr("browse.view_grid")
                                          : pinx::i18n::tr("browse.view_list"));
        if (view_pill_tb_->GetText() != view_str) view_pill_tb_->SetText(view_str);
        const s32 vw = view_pill_tb_->GetWidth() + 36;
        const s32 vx = px - vw - 14;
        view_pill_x_ = vx;
        view_pill_w_ = vw;
        view_pill_bg_->SetX(vx);
        view_pill_bg_->SetWidth(vw);
        view_pill_tb_->SetX(vx + 18);
        view_pill_tb_->SetY(kToolbarY + (kToolbarH - view_pill_tb_->GetHeight()) / 2);
    }

    for (s32 i = 0; i < kMaxCells; ++i) {
        if (!cell_bg_[i]) continue;

        const s32 abs = base + i;
        const bool has = !is_loading_ && i < page_sz && abs < n;
        const bool sel = (i == grid_sel_);

        if (!visible_ || !has) {
            cell_focus_[i]->SetVisible(false);
            cell_bg_[i]->SetVisible(false);
            cell_cover_bg_[i]->SetVisible(false);
            cell_img_[i]->SetVisible(false);
            cell_fallback_[i]->SetVisible(false);
            cell_badge_bg_[i]->SetVisible(false);
            cell_badge_tb_[i]->SetVisible(false);
            cell_lbl_[i]->SetVisible(false);
            cell_meta_[i]->SetVisible(false);
            continue;
        }

        const auto &e = entries_[abs];

        s32 bg_x, bg_y, bg_w, bg_h;
        s32 cov_x, cov_y, cov_sz;
        s32 lbl_x, lbl_y, text_max_w;
        s32 meta_x, meta_y;

        if (view_mode_ == ViewMode::Grid) {
            const s32 col = i % kGridCols;
            const s32 row = i / kGridCols;
            bg_x       = kGridX + col * (kCellW + kColGap);
            bg_y       = kGridY + row * (kCellH + kRowGap);
            bg_w       = kCellW;
            bg_h       = kCellH;
            cov_sz     = kIconSz;
            cov_x      = bg_x + (bg_w - cov_sz) / 2;
            cov_y      = bg_y + 18;
            lbl_x      = bg_x + 18;
            lbl_y      = cov_y + cov_sz + 18;
            meta_x     = bg_x + 18;
            meta_y     = lbl_y + 40;
            text_max_w = bg_w - 36;

            cell_focus_[i]->SetX(bg_x - 4);
            cell_focus_[i]->SetY(bg_y - 4);
            cell_focus_[i]->SetWidth(bg_w + 8);
            cell_focus_[i]->SetHeight(bg_h + 8);
            cell_focus_[i]->SetVisible(sel);
        } else {
            bg_x       = kListX;
            bg_y       = kListY + i * (kListRowH + kListGap);
            bg_w       = kListW;
            bg_h       = kListRowH;
            cov_sz     = kListIconSz;
            cov_x      = bg_x + 20;
            cov_y      = bg_y + (bg_h - cov_sz) / 2;
            lbl_x      = cov_x + cov_sz + 22;
            lbl_y      = bg_y + 16;
            meta_x     = lbl_x;
            meta_y     = bg_y + 54;
            text_max_w = bg_w - (lbl_x - bg_x) - 220;

            cell_focus_[i]->SetX(bg_x);
            cell_focus_[i]->SetY(bg_y + 12);
            cell_focus_[i]->SetWidth(6);
            cell_focus_[i]->SetHeight(bg_h - 24);
            cell_focus_[i]->SetVisible(sel);
        }

        cell_bg_[i]->SetX(bg_x);
        cell_bg_[i]->SetY(bg_y);
        cell_bg_[i]->SetWidth(bg_w);
        cell_bg_[i]->SetHeight(bg_h);
        cell_bg_[i]->SetColor(sel ? theme::kSurfaceFocus : theme::kSurface);
        cell_bg_[i]->SetVisible(true);

        cell_cover_bg_[i]->SetX(cov_x);
        cell_cover_bg_[i]->SetY(cov_y);
        cell_cover_bg_[i]->SetWidth(cov_sz);
        cell_cover_bg_[i]->SetHeight(cov_sz);
        cell_cover_bg_[i]->SetVisible(true);

        if (e.icon_tex) {
            cell_img_[i]->SetX(cov_x);
            cell_img_[i]->SetY(cov_y);
            cell_img_[i]->SetImage(e.icon_tex);
            cell_img_[i]->SetWidth(cov_sz);
            cell_img_[i]->SetHeight(cov_sz);
            cell_img_[i]->SetVisible(true);
            cell_fallback_[i]->SetVisible(false);
        } else {
            cell_img_[i]->SetVisible(false);
            std::string fb = e.is_back ? "<-"
                           : e.is_directory ? "DIR"
                           : (!e.format.empty() ? Upper(e.format) : "PORT");
            cell_fallback_[i]->SetFont(view_mode_ == ViewMode::Grid ? kFontMedium : kFontSmall);
            if (cell_fallback_[i]->GetText() != fb) cell_fallback_[i]->SetText(fb);
            cell_fallback_[i]->SetX(cov_x + (cov_sz - cell_fallback_[i]->GetWidth()) / 2);
            cell_fallback_[i]->SetY(cov_y + (cov_sz - cell_fallback_[i]->GetHeight()) / 2);
            cell_fallback_[i]->SetVisible(true);
        }

        // Status badge pill (Installed / Queued / Folder)
        std::string badge_text;
        pu::ui::Color badge_bg = theme::kQueuedBg;
        pu::ui::Color badge_fg = theme::kQueued;
        if (!e.is_back && !e.is_directory) {
            if (IsInstalled(e.url)) {
                badge_text = pinx::i18n::tr("browse.installed");
                badge_bg   = theme::kSuccessBg;
                badge_fg   = theme::kSuccess;
            } else if (IsQueued(e.url)) {
                badge_text = pinx::i18n::tr("browse.queued_badge");
                badge_bg   = theme::kQueuedBg;
                badge_fg   = theme::kQueued;
            }
        } else if (e.is_directory) {
            badge_text = pinx::i18n::tr("browse.folder");
            badge_bg   = theme::kFolderBg;
            badge_fg   = theme::kFolder;
        }

        if (!badge_text.empty()) {
            if (cell_badge_tb_[i]->GetText() != badge_text) cell_badge_tb_[i]->SetText(badge_text);
            cell_badge_tb_[i]->SetColor(badge_fg);
            cell_badge_bg_[i]->SetColor(badge_bg);
            const s32 bw = cell_badge_tb_[i]->GetWidth() + 22;
            const s32 bh = 32;
            s32 bx, by;
            if (view_mode_ == ViewMode::Grid) {
                bx = bg_x + bg_w - bw - 14;
                by = bg_y + 14;
            } else {
                bx = bg_x + bg_w - bw - 24;
                by = bg_y + (bg_h - bh) / 2;
            }
            cell_badge_bg_[i]->SetX(bx);
            cell_badge_bg_[i]->SetY(by);
            cell_badge_bg_[i]->SetWidth(bw);
            cell_badge_bg_[i]->SetHeight(bh);
            cell_badge_tb_[i]->SetX(bx + 11);
            cell_badge_tb_[i]->SetY(by + (bh - cell_badge_tb_[i]->GetHeight()) / 2);
            cell_badge_bg_[i]->SetVisible(true);
            cell_badge_tb_[i]->SetVisible(true);
        } else {
            cell_badge_bg_[i]->SetVisible(false);
            cell_badge_tb_[i]->SetVisible(false);
        }

        // Title & metadata
        const std::string lbl = theme::TruncateToWidth(kFontSmall, e.name, text_max_w);
        cell_lbl_[i]->SetX(lbl_x);
        cell_lbl_[i]->SetY(lbl_y);
        cell_lbl_[i]->SetColor(sel ? theme::kWhite : theme::kTextPrimary);
        if (cell_lbl_[i]->GetText() != lbl) cell_lbl_[i]->SetText(lbl);
        cell_lbl_[i]->SetVisible(true);

        const std::string meta = theme::TruncateToWidth(kFontSmall, e.meta_line, text_max_w);
        cell_meta_[i]->SetX(meta_x);
        cell_meta_[i]->SetY(meta_y);
        if (cell_meta_[i]->GetText() != meta) cell_meta_[i]->SetText(meta);
        cell_meta_[i]->SetVisible(true);
    }

    status_tb_->SetVisible(visible_ && (is_loading_ || (n == 0 && !is_loading_)));
}

bool BrowseTab::HandleInput(u64 kd) {
    if (!visible_) return false;

    const s32 n    = static_cast<s32>(entries_.size());
    const s32 base = grid_page_ * PageSize();

    if (kd & HidNpadButton_B) {
        if (nav_stack.size() > 1) {
            nav_stack.pop_back();
            const std::string parent = nav_stack.back();
            nav_stack.pop_back();
            startFetch(parent, true);
            return true;
        }
        return false;
    }

    if (kd & HidNpadButton_A) {
        ActivateSelected();
        return true;
    }

    if (kd & HidNpadButton_X) {
        QuickQueueSelected();
        return true;
    }

    if (kd & HidNpadButton_Y) {
        view_mode_ = (view_mode_ == ViewMode::Grid) ? ViewMode::List : ViewMode::Grid;
        grid_page_ = 0;
        grid_sel_  = 0;
        UpdateGridCells();
        return true;
    }

    const s32 page_sz = PageSize();
    bool any = false;

    if (view_mode_ == ViewMode::List) {
        if ((kd & HidNpadButton_Up) || (kd & HidNpadButton_StickLUp) || (kd & HidNpadButton_StickRUp)) {
            if (grid_sel_ > 0) { --grid_sel_; any = true; }
            else if (grid_page_ > 0) { --grid_page_; grid_sel_ = page_sz - 1; any = true; }
        }
        if ((kd & HidNpadButton_Down) || (kd & HidNpadButton_StickLDown) || (kd & HidNpadButton_StickRDown)) {
            if (grid_sel_ + 1 < page_sz && base + grid_sel_ + 1 < n) { ++grid_sel_; any = true; }
            else if (base + page_sz < n) { ++grid_page_; grid_sel_ = 0; any = true; }
        }
        if ((kd & HidNpadButton_Left) || (kd & HidNpadButton_StickLLeft) || (kd & HidNpadButton_StickRLeft)) {
            if (grid_page_ > 0) { --grid_page_; grid_sel_ = 0; any = true; }
        }
        if ((kd & HidNpadButton_Right) || (kd & HidNpadButton_StickLRight) || (kd & HidNpadButton_StickRRight)) {
            if (base + page_sz < n) { ++grid_page_; grid_sel_ = 0; any = true; }
        }
    } else {
        if ((kd & HidNpadButton_Left) || (kd & HidNpadButton_StickLLeft) || (kd & HidNpadButton_StickRLeft)) {
            if (grid_sel_ % kGridCols > 0) { --grid_sel_; any = true; }
            else if (grid_page_ > 0)       { --grid_page_; grid_sel_ = kGridPage - 1; any = true; }
        }
        if ((kd & HidNpadButton_Right) || (kd & HidNpadButton_StickLRight) || (kd & HidNpadButton_StickRRight)) {
            if (grid_sel_ % kGridCols < kGridCols - 1 && base + grid_sel_ + 1 < n)
                { ++grid_sel_; any = true; }
            else if (base + kGridPage < n)
                { ++grid_page_; grid_sel_ = 0; any = true; }
        }
        if ((kd & HidNpadButton_Up) || (kd & HidNpadButton_StickLUp) || (kd & HidNpadButton_StickRUp)) {
            if (grid_sel_ >= kGridCols) { grid_sel_ -= kGridCols; any = true; }
        }
        if ((kd & HidNpadButton_Down) || (kd & HidNpadButton_StickLDown) || (kd & HidNpadButton_StickRDown)) {
            if (grid_sel_ + kGridCols < kGridPage && base + grid_sel_ + kGridCols < n)
                { grid_sel_ += kGridCols; any = true; }
        }
    }

    bool lr = false;
    if (kd & HidNpadButton_L) {
        lr = true;
        if (grid_page_ > 0) { --grid_page_; grid_sel_ = 0; any = true; }
    }
    if (kd & HidNpadButton_R) {
        lr = true;
        if (base + page_sz < n) { ++grid_page_; grid_sel_ = 0; any = true; }
    }

    if (any) UpdateGridCells();
    return any || lr;
}

void BrowseTab::SyncQueuedUrls() {
    const auto inst = installer->snapshot();
    const auto dl   = downloader->snapshot();

    std::unordered_set<std::string> active;
    if (!inst.active_url.empty()) active.insert(inst.active_url);
    for (const auto &u : inst.queue_urls) active.insert(u);

    std::unordered_set<std::string> new_installed;
    for (const auto &u : inst.installed_urls) {
        active.insert(u);
        new_installed.insert(u);
    }

    const bool dl_active = dl.state == pinx::download::DownloadManager::State::Running ||
                           dl.state == pinx::download::DownloadManager::State::Verifying;
    if (dl_active && !dl.active_url.empty()) active.insert(dl.active_url);

    bool changed = (new_installed != installed_urls_);
    installed_urls_ = std::move(new_installed);

    for (auto it = queued_urls_.begin(); it != queued_urls_.end(); ) {
        if (active.count(*it)) {
            ++it;
        } else {
            it = queued_urls_.erase(it);
            changed = true;
        }
    }

    if (changed && visible_) {
        UpdateGridCells();
    }
}

void BrowseTab::HandleTouch(const pu::ui::TouchPoint &tp) {
    // Allow tapping the Grid/List view toggle pill in the sub-toolbar
    if (!is_loading_ && !entries_.empty() && view_pill_w_ > 0 &&
        tp.HitsRegion(view_pill_x_, kToolbarY, view_pill_w_, kToolbarH)) {
        view_mode_ = (view_mode_ == ViewMode::Grid) ? ViewMode::List : ViewMode::Grid;
        grid_page_ = 0;
        grid_sel_  = 0;
        UpdateGridCells();
        return;
    }

    if (view_mode_ == ViewMode::Grid) {
        for (s32 ci = 0; ci < kGridPage; ++ci) {
            const s32 col = ci % kGridCols;
            const s32 row = ci / kGridCols;
            const s32 x   = kGridX + col * (kCellW + kColGap);
            const s32 y   = kGridY + row * (kCellH + kRowGap);
            if (tp.HitsRegion(x, y, kCellW, kCellH)) {
                TouchCell(ci);
                return;
            }
        }
    } else {
        for (s32 ci = 0; ci < kListRows; ++ci) {
            const s32 y = kListY + ci * (kListRowH + kListGap);
            if (tp.HitsRegion(kListX, y, kListW, kListRowH)) {
                TouchCell(ci);
                return;
            }
        }
    }
}

void BrowseTab::TouchCell(s32 slot) {
    const s32 base = grid_page_ * PageSize();
    if (base + slot >= static_cast<s32>(entries_.size())) return;
    if (grid_sel_ == slot) {
        ActivateSelected();
    } else {
        grid_sel_ = slot;
        UpdateGridCells();
    }
}

void BrowseTab::ActivateSelected() {
    const s32 abs = grid_page_ * PageSize() + grid_sel_;
    if (abs < 0 || abs >= static_cast<s32>(entries_.size())) return;
    const auto &e = entries_[abs];

    if (e.is_back) {
        if (nav_stack.size() > 1) {
            nav_stack.pop_back();
            const std::string parent = nav_stack.back();
            nav_stack.pop_back();
            startFetch(parent, true);
        }
        return;
    }
    if (e.is_directory) {
        startFetch(e.url, true);
        return;
    }
    if (on_show_details_) {
        on_show_details_(e);
        return;
    }
    Enqueue(e);
}

void BrowseTab::QuickQueueSelected() {
    const s32 abs = grid_page_ * PageSize() + grid_sel_;
    if (abs < 0 || abs >= static_cast<s32>(entries_.size())) return;
    const auto &e = entries_[abs];
    if (e.is_back || e.is_directory) return;
    Enqueue(e);
}

void BrowseTab::Enqueue(const GridEntry &e) {
    if (queued_urls_.count(e.url) || installed_urls_.count(e.url)) return;

    if (e.is_installable) {
        pinx::install::InstallManager::StreamRequest req;
        req.url                            = e.url;
        req.display_name                   = e.name;
        req.http_opts.verify_tls           = false;
        req.http_opts.connect_timeout_ms   = 8000;
        req.install_config.dest_storage_id = config->install_to_nand
            ? NcmStorageId_BuiltInUser : NcmStorageId_SdCard;
        req.install_config.ignore_req_fw   = true;
        req.install_config.reinstall_ncas  = false;
        installer->enqueueStream(req);
    } else {
        mkdir("sdmc:/switch/PortNX/downloads", 0777);
        pinx::download::DownloadManager::Request req;
        req.url           = e.url;
        req.name          = e.name;
        req.dest_path     = "sdmc:/switch/PortNX/downloads/" + e.filename;
        req.expected_size = e.size_authoritative ? e.size : 0;
        req.expected_sha256 = e.sha256;
        req.verify_tls    = false;
        downloader->start(req);
    }
    queued_urls_.insert(e.url);
    ShowToast(e.name);
    if (visible_) UpdateGridCells();
}

void BrowseTab::ShowToast(const std::string &name) {
    const std::string full = pinx::i18n::tr("browse.toast_queued") + name;
    const std::string trimmed = theme::TruncateToWidth(kFontSmall, full, 550);
    toast_tb_->SetText(trimmed);
    const s32 tw = toast_tb_->GetWidth();
    const s32 bw = tw + 48;
    const s32 bx = theme::kScreenW - theme::kPadX - bw;
    toast_bg_->SetX(bx);
    toast_bg_->SetWidth(bw);
    toast_tb_->SetX(bx + 24);
    toast_tb_->SetY(102 + (56 - toast_tb_->GetHeight()) / 2);
    toast_bg_->SetVisible(true);
    toast_tb_->SetVisible(true);
    toast_countdown_ = 180;
}

void BrowseTab::scheduleIcons() {
    if (icon_thread_running_) {
        threadWaitForExit(&icon_thread_);
        threadClose(&icon_thread_);
        icon_thread_running_ = false;
    }

    for (auto it = icon_items_.begin(); it != icon_items_.end(); ) {
        auto mem_it = s_icon_cache.find(it->first);
        if (mem_it == s_icon_cache.end()) {
            auto disk_data = loadIconFromDisk(it->first);
            if (!disk_data.empty()) {
                s_icon_cache[it->first] = std::move(disk_data);
                mem_it = s_icon_cache.find(it->first);
            }
        }
        if (mem_it != s_icon_cache.end()) {
            const auto &bytes = mem_it->second;
            if (!bytes.empty()) {
                auto raw = pu::ui::render::LoadImageFromBuffer(bytes.data(), bytes.size());
                if (raw != nullptr) {
                    auto th = pu::sdl2::TextureHandle::New(raw);
                    const std::size_t idx = it->second;
                    if (idx < entries_.size()) {
                        entries_[idx].icon_tex = th;
                    }
                }
            }
            it = icon_items_.erase(it);
        } else {
            ++it;
        }
    }

    if (!icon_items_.empty()) {
        UpdateGridCells();
    }

    if (icon_items_.empty()) return;

    auto *args = new IconThreadArgs();
    args->state = icon_state_;
    args->gen   = icon_state_->gen.load();
    args->opts  = icon_pending_opts_;
    args->urls.reserve(icon_items_.size());
    for (const auto &[iurl, _] : icon_items_) args->urls.push_back(iurl);

    const Result rc = threadCreate(&icon_thread_, iconThreadFunc, args,
                                   icon_stack_, kIconStackSize, 0x2C, -2);
    if (R_SUCCEEDED(rc)) {
        threadStart(&icon_thread_);
        icon_thread_running_ = true;
    } else {
        delete args;
    }
}

void BrowseTab::tickIcons() {
    std::vector<IconResult> done;
    {
        std::lock_guard<std::mutex> lk(icon_state_->mtx);
        if (icon_state_->results.empty()) return;
        done.swap(icon_state_->results);
    }

    const std::uint32_t cur_gen = icon_state_->gen.load();
    bool any = false;
    for (auto &r : done) {
        if (r.gen != cur_gen) continue;
        s_icon_cache[r.url] = r.bytes;
        auto it = icon_items_.find(r.url);
        if (it != icon_items_.end()) {
            const std::size_t idx = it->second;
            icon_items_.erase(it);
            if (idx < entries_.size()) {
                auto raw = pu::ui::render::LoadImageFromBuffer(r.bytes.data(), r.bytes.size());
                if (raw != nullptr) {
                    entries_[idx].icon_tex = pu::sdl2::TextureHandle::New(raw);
                    any = true;
                }
            }
        }
    }

    if (any) UpdateGridCells();
}

} // namespace pinx::ui
