/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * ui_theme.h -- the editor's look: Zero's palette, Inter, a few drawn widgets.
 * Only Dear ImGui is needed; no platform code. Every shape is drawn with
 * ImDrawList: the program carries no art from the game.
 */
#pragma once

#include "imgui.h"

namespace dod3ui {
namespace theme {

/* the palette */
constexpr ImU32 kBg = IM_COL32(14, 14, 18, 255);          /* #0E0E12 obsidian */
constexpr ImU32 kBgDeep = IM_COL32(9, 9, 12, 255);
constexpr ImU32 kCard = IM_COL32(23, 22, 28, 255);
constexpr ImU32 kCardHi = IM_COL32(30, 28, 36, 255);
constexpr ImU32 kLine = IM_COL32(255, 255, 255, 18);
/* The accent: crimson by default (#B82538 / #D63447), or derived from the
 * system or a user-picked colour by set_accent(). Only coloured elements use
 * it; the background, text and gold stay as they are. */
constexpr ImU32 kDefaultAccent = IM_COL32(184, 37, 56, 255);   /* #B82538 */
extern ImU32 kCrimson;     /* the accent */
extern ImU32 kCrimsonHi;   /* lighter: hover, highlights */
extern ImU32 kCrimsonLo;   /* darker: pressed, gradients */
constexpr ImU32 kText = IM_COL32(234, 230, 225, 255);     /* #EAE6E1 ivory */
constexpr ImU32 kDim = IM_COL32(168, 162, 160, 255);
constexpr ImU32 kFaint = IM_COL32(112, 108, 112, 255);
constexpr ImU32 kGold = IM_COL32(201, 164, 92, 255);      /* #C9A45C */
constexpr ImU32 kOk = IM_COL32(110, 190, 130, 255);
constexpr ImU32 kErr = IM_COL32(232, 92, 96, 255);

struct Fonts {
    ImFont* regular = nullptr;
    ImFont* semibold = nullptr;
    ImFont* display = nullptr;   /* Inter Display Bold, for titles */
};
extern Fonts fonts;

/* Base sizes (before DPI scaling) */
constexpr float kFontSize = 16.0f;

/* Loads the three embedded Inter faces (Latin + full Cyrillic). Call once. */
void load_fonts();

/* (Re)builds the style for a DPI scale (1.0 = 96 dpi). Safe to call again
 * when the window moves to another monitor. */
void apply_style(float dpi_scale);
float dpi();   /* the scale last applied */

/* Sets the accent from any colour. Saturation and lightness are clamped so
 * it stays readable on the dark background; the ImGui style follows. */
void set_accent(ImU32 colour);
ImU32 accent_source();                 /* the colour last passed to set_accent */
ImU32 readable_accent(ImU32 colour);   /* the clamped version set_accent would use */

ImU32 hsl_colour(float hue01, float sat, float light);
float hue_of(ImU32 colour);   /* 0..1 */

/* Small vector icons, centred on c with radius r */
void icon_github(ImDrawList* dl, ImVec2 c, float r, ImU32 colour);   /* a cat-in-a-circle mark, drawn by us */
void icon_globe(ImDrawList* dl, ImVec2 c, float r, ImU32 colour);

ImU32 alpha(ImU32 c, float a);
ImU32 mix(ImU32 a, ImU32 b, float t);

/* Zero's flower: a geometric six-petal bloom, drawn, not an image. */
void draw_zero_flower(ImDrawList* dl, ImVec2 centre, float radius, ImU32 petal, ImU32 core, float rotation = 0.0f,
                      float thickness = 1.5f);

/* A dashed rounded rectangle: the dashes walk the whole perimeter, corner arcs
 * included, evenly spaced by arc length. phase (pixels) shifts them along the
 * path, for a "marching" border. */
void dashed_round_rect(ImDrawList* dl, ImVec2 min, ImVec2 max, float rounding, ImU32 colour, float thickness, float dash,
                       float gap, float phase = 0.0f);

/* A faint field of flower outlines behind the window's content. */
void draw_backdrop(ImDrawList* dl, ImVec2 min, ImVec2 max);

/* Card: a rounded panel with a title. end_card() after the content. */
void begin_card(const char* id, const char* title, const char* subtitle = nullptr, float width = 0.0f);
void end_card();

enum class ButtonKind { Primary, Secondary, Ghost, Danger };
bool button(const char* label, ButtonKind kind = ButtonKind::Secondary, ImVec2 size = ImVec2(0, 0), bool enabled = true);

/* A small rounded tag ("experimental", "read-only"). */
void tag(const char* text, ImU32 colour);

/* A thin progress bar with a value label on the right. */
void progress(float fraction, const char* overlay, float width = -1.0f);

/* A label in the dim colour, aligned to the frame height of the next widget. */
void field_label(const char* text, float width);

}   // namespace theme
}   // namespace dod3ui
