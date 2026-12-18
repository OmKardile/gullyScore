// gscpp app — "Night Stadium" theme for Dear ImGui.
//
// A dark broadcast-console look: deep navy surfaces, neon accents, condensed
// scoreboard numerals (Nimbus Sans Narrow Bold), humanist body text (Carlito)
// and tabular mono (Liberation Mono). Direct port of the egui theme design
// to ImGui's styling + drawing.
#pragma once
#include "imgui.h"

#include <string>

namespace gscpp {

// ---------------------------------------------------------------------------
// Palette
// ---------------------------------------------------------------------------

constexpr ImU32 BG = IM_COL32(10, 14, 24, 255);
constexpr ImU32 PANEL = IM_COL32(19, 25, 40, 255);
constexpr ImU32 PANEL_2 = IM_COL32(26, 34, 55, 255);
constexpr ImU32 PANEL_3 = IM_COL32(34, 44, 70, 255);
constexpr ImU32 INPUT = IM_COL32(12, 17, 29, 255);
constexpr ImU32 ZEBRA = IM_COL32(15, 21, 34, 255);
constexpr ImU32 STROKE = IM_COL32(40, 51, 76, 255);
constexpr ImU32 STROKE_HI = IM_COL32(66, 84, 124, 255);
constexpr ImU32 TEXT = IM_COL32(234, 240, 250, 255);
constexpr ImU32 DIM = IM_COL32(140, 152, 175, 255);
constexpr ImU32 FAINT = IM_COL32(90, 100, 124, 255);
constexpr ImU32 GREEN = IM_COL32(47, 209, 135, 255);
constexpr ImU32 GREEN_D = IM_COL32(14, 106, 74, 255);
constexpr ImU32 LIME = IM_COL32(186, 232, 42, 255);
constexpr ImU32 CYAN = IM_COL32(58, 191, 240, 255);
constexpr ImU32 CYAN_D = IM_COL32(17, 91, 142, 255);
constexpr ImU32 AMBER = IM_COL32(255, 177, 41, 255);
constexpr ImU32 AMBER_D = IM_COL32(156, 96, 8, 255);
constexpr ImU32 RED = IM_COL32(255, 92, 92, 255);
constexpr ImU32 RED_D = IM_COL32(150, 32, 32, 255);
constexpr ImU32 ON_ACCENT = IM_COL32(7, 12, 20, 255);

inline ImVec4 col32_to_vec4(ImU32 c) {
    // ImColor(ImU32) has an implicit conversion to ImVec4
    return ImColor(c).Value;
}
inline ImU32 lerp_u32(ImU32 a, ImU32 b, float t) {
    t = (t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t));
    const ImVec4 &va = ImColor(a).Value, &vb = ImColor(b).Value;
    return ImColor(va.x + (vb.x - va.x) * t, va.y + (vb.y - va.y) * t,
                   va.z + (vb.z - va.z) * t, 1.0f);
}
inline ImU32 mute(ImU32 c, float t) { return lerp_u32(c, PANEL, t); }

// ---------------------------------------------------------------------------
// Fonts (loaded by the platform bootstrap: gully-display / gully-body /
// gully-bold / gully-mono at a base size; sizes scale via SetWindowFontScale
// or FontSize queries)
// ---------------------------------------------------------------------------

struct Fonts {
    ImFont *display = nullptr; // condensed scoreboard numerals
    ImFont *body = nullptr;
    ImFont *bold = nullptr;
    ImFont *mono = nullptr;
    float display_base = 28.0f;
    float body_base = 16.0f;
    float bold_base = 16.0f;
    float mono_base = 14.0f;
};
extern Fonts g_fonts;

// Font lookup helpers with fallback to the default font.
ImFont *font_display();
ImFont *font_body();
ImFont *font_bold();
ImFont *font_mono();

// ---------------------------------------------------------------------------
// Install
// ---------------------------------------------------------------------------

void install_theme();

// ---------------------------------------------------------------------------
// Painted components (match the egui theme components)
// ---------------------------------------------------------------------------

// Smooth vertical gradient inside a rounded rect (top→bottom).
void grad_rounded(ImDrawList *dl, const ImVec2 &min, const ImVec2 &max, float radius, ImU32 top,
                  ImU32 bottom);

// Card: panel fill, hairline stroke, soft shadow. Returns the content rect.
ImVec2 card(ImVec2 size_min); // begin-style helper: returns padding offsets
void begin_card(const char *id, float pad = 14.0f);
void end_card();

// Section label: small-caps display text with a colored leading tick.
void section_label(const char *text, ImU32 accent);

// Small static pill (label chip).
void chip(const char *label, ImU32 fg, ImU32 bg, ImU32 ring);

// Clickable pill with an active state (segmented controls, toggle chips).
bool chip_toggle(const char *id, const char *label, bool active, ImU32 accent);

// Big touch tile with a vertical gradient fill — the run-pad workhorse.
bool tile(const char *id, ImVec2 size, const char *main, const char *sub, ImU32 top,
          ImU32 bottom, ImU32 ring, ImU32 main_color);

// Ghost (outline-only) button — undo, cancel, secondary actions.
bool ghost_button(const char *id, const char *label, ImU32 accent);

// Solid accent button — primary action (Record, New match).
bool accent_button(const char *id, const char *label, ImU32 accent, ImU32 dark);

// Ball-outcome chip for the "this over" strip.
void ball_chip(const char *label, ImU32 fg, ImU32 bg, ImU32 ring);

// Animated win-probability split bar.
void split_bar(const char *id, ImVec2 size, float frac, ImU32 left, ImU32 right);

// Thin horizontal progress meter.
void meter(ImVec2 size, float frac, ImU32 accent, ImU32 dark);

} // namespace gscpp
