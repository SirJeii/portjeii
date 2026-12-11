#pragma once

#include <cstddef>
#include <string>

#include <pu/Plutonium>

namespace pinx::ui::theme {

// Screen and shell geometry (1920x1080)
inline constexpr s32 kScreenW   = 1920;
inline constexpr s32 kScreenH   = 1080;
inline constexpr s32 kSidebarW  = 300;
inline constexpr s32 kContentX  = kSidebarW + 2;
inline constexpr s32 kContentW  = kScreenW - kContentX;
inline constexpr s32 kTopBarH   = 88;
inline constexpr s32 kFooterH   = 64;
inline constexpr s32 kFooterY   = kScreenH - kFooterH;
inline constexpr s32 kPadX      = 40;
inline constexpr s32 kInnerX    = kContentX + kPadX;
inline constexpr s32 kInnerW    = kContentW - 2 * kPadX;

// Modern dark slate game-library palette
inline constexpr pu::ui::Color kBgCanvas      = {  11,  15,  23, 255 };
inline constexpr pu::ui::Color kSidebarBg     = {  15,  20,  30, 255 };
inline constexpr pu::ui::Color kTopBarBg      = {  13,  18,  27, 255 };
inline constexpr pu::ui::Color kFooterBg      = {  13,  18,  27, 255 };
inline constexpr pu::ui::Color kSurface       = {  22,  29,  42, 255 };
inline constexpr pu::ui::Color kSurfaceFocus  = {  30,  41,  59, 255 };
inline constexpr pu::ui::Color kSurfaceDeep   = {  14,  19,  29, 255 };
inline constexpr pu::ui::Color kDivider       = {  38,  49,  68, 255 };

inline constexpr pu::ui::Color kAccent        = {  56, 189, 248, 255 };
inline constexpr pu::ui::Color kAccentBtn     = {  37,  99, 235, 255 };
inline constexpr pu::ui::Color kAccentSoft    = {  23,  42,  69, 255 };

inline constexpr pu::ui::Color kSuccess       = {  34, 197,  94, 255 };
inline constexpr pu::ui::Color kSuccessBg     = {  18,  58,  36, 255 };
inline constexpr pu::ui::Color kQueued        = { 245, 158,  11, 255 };
inline constexpr pu::ui::Color kQueuedBg      = {  66,  46,  14, 255 };
inline constexpr pu::ui::Color kDanger        = { 239,  68,  68, 255 };
inline constexpr pu::ui::Color kDangerBg      = {  69,  22,  26, 255 };
inline constexpr pu::ui::Color kFolder        = {  96, 165, 250, 255 };
inline constexpr pu::ui::Color kFolderBg      = {  26,  45,  74, 255 };

inline constexpr pu::ui::Color kTextPrimary   = { 241, 245, 249, 255 };
inline constexpr pu::ui::Color kTextSecondary = { 148, 163, 184, 255 };
inline constexpr pu::ui::Color kTextMuted     = { 100, 116, 139, 255 };
inline constexpr pu::ui::Color kWhite         = { 255, 255, 255, 255 };

inline std::string TruncateToWidth(const std::string &font, const std::string &text, s32 max_w) {
    if (text.empty() || pu::ui::render::GetTextWidth(font, text) <= max_w) {
        return text;
    }
    const std::string ellipsis = "...";
    std::size_t best = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t next = i + 1;
        while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) {
            ++next;
        }
        if (pu::ui::render::GetTextWidth(font, text.substr(0, next) + ellipsis) <= max_w) {
            best = next;
            i = next;
        } else {
            break;
        }
    }
    return text.substr(0, best) + ellipsis;
}

} // namespace pinx::ui::theme
