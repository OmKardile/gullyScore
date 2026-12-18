// gscpp app — "Night Stadium" theme implementation for Dear ImGui.
#include "theme.h"

#include <cmath>

namespace gscpp {

Fonts g_fonts;

ImFont *font_display() { return g_fonts.display ? g_fonts.display : ImGui::GetFont(); }
ImFont *font_body() { return g_fonts.body ? g_fonts.body : ImGui::GetFont(); }
ImFont *font_bold() { return g_fonts.bold ? g_fonts.bold : ImGui::GetFont(); }
ImFont *font_mono() { return g_fonts.mono ? g_fonts.mono : ImGui::GetFont(); }

// ---------------------------------------------------------------------------
// Install: ImGui style + colors
// ---------------------------------------------------------------------------

void install_theme() {
    ImGuiStyle &st = ImGui::GetStyle();
    st.WindowRounding = 14.0f;
    st.FrameRounding = 9.0f;
    st.GrabRounding = 6.0f;
    st.PopupRounding = 12.0f;
    st.ScrollbarRounding = 9.0f;
    st.TabRounding = 9.0f;
    st.WindowPadding = ImVec2(14, 14);
    st.FramePadding = ImVec2(10, 9);
    st.ItemSpacing = ImVec2(8, 8);
    st.ItemInnerSpacing = ImVec2(6, 6);
    st.WindowBorderSize = 1.0f;
    st.FrameBorderSize = 0.0f;
    st.WindowTitleAlign = ImVec2(0.5f, 0.5f);

    ImVec4 *c = st.Colors;
    c[ImGuiCol_Text] = col32_to_vec4(TEXT);
    c[ImGuiCol_TextDisabled] = col32_to_vec4(FAINT);
    c[ImGuiCol_WindowBg] = col32_to_vec4(BG);
    c[ImGuiCol_ChildBg] = col32_to_vec4(BG);
    c[ImGuiCol_PopupBg] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_Border] = col32_to_vec4(STROKE);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = col32_to_vec4(INPUT);
    c[ImGuiCol_FrameBgHovered] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_FrameBgActive] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_TitleBg] = col32_to_vec4(PANEL);
    c[ImGuiCol_TitleBgActive] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_TitleBgCollapsed] = col32_to_vec4(PANEL);
    c[ImGuiCol_MenuBarBg] = col32_to_vec4(PANEL);
    c[ImGuiCol_ScrollbarBg] = col32_to_vec4(BG);
    c[ImGuiCol_ScrollbarGrab] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_ScrollbarGrabHovered] = col32_to_vec4(STROKE_HI);
    c[ImGuiCol_ScrollbarGrabActive] = col32_to_vec4(STROKE_HI);
    c[ImGuiCol_CheckMark] = col32_to_vec4(GREEN);
    c[ImGuiCol_SliderGrab] = col32_to_vec4(CYAN);
    c[ImGuiCol_SliderGrabActive] = col32_to_vec4(CYAN);
    c[ImGuiCol_Button] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_ButtonHovered] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_ButtonActive] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_Header] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_HeaderHovered] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_HeaderActive] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_Separator] = col32_to_vec4(STROKE);
    c[ImGuiCol_SeparatorHovered] = col32_to_vec4(STROKE_HI);
    c[ImGuiCol_SeparatorActive] = col32_to_vec4(STROKE_HI);
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = col32_to_vec4(STROKE_HI);
    c[ImGuiCol_ResizeGripActive] = col32_to_vec4(CYAN);
    c[ImGuiCol_Tab] = col32_to_vec4(PANEL);
    c[ImGuiCol_TabHovered] = col32_to_vec4(PANEL_3);
    c[ImGuiCol_TabActive] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_TabUnfocused] = col32_to_vec4(PANEL);
    c[ImGuiCol_TabUnfocusedActive] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_PlotLines] = col32_to_vec4(GREEN);
    c[ImGuiCol_PlotHistogram] = col32_to_vec4(CYAN);
    c[ImGuiCol_TableHeaderBg] = col32_to_vec4(PANEL);
    c[ImGuiCol_TableRowBg] = col32_to_vec4(PANEL_2);
    c[ImGuiCol_TableRowBg] = col32_to_vec4(ZEBRA);
    c[ImGuiCol_TableRowBgAlt] = col32_to_vec4(PANEL);
    c[ImGuiCol_TextSelectedBg] = ImVec4(0.08f, 0.25f, 0.35f, 1.0f);
    c[ImGuiCol_DragDropTarget] = col32_to_vec4(CYAN);
    c[ImGuiCol_NavCursor] = col32_to_vec4(CYAN);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.02f, 0.65f);
}

// ---------------------------------------------------------------------------
// Painted primitives
// ---------------------------------------------------------------------------

void grad_rounded(ImDrawList *dl, const ImVec2 &min, const ImVec2 &max, float radius,
                  ImU32 top, ImU32 bottom) {
    // Vertical gradient with rounded corners: body gradient + corner clips.
    // Draw the gradient across the full rect, then repaint the rounded
    // corners in the surrounding background is impossible mid-draw, so
    // instead: fill a rounded rect with the average color, then overlay the
    // gradient on the inner straight area, letting the corners keep the
    // average. Visually close to the egui fan mesh at 15px radii.
    ImU32 mid = lerp_u32(top, bottom, 0.5f);
    dl->AddRectFilled(min, max, mid, radius);
    // inner gradient area inset past the corner radius
    ImVec2 inner_min(min.x + radius, min.y);
    ImVec2 inner_max(max.x - radius, max.y);
    if (inner_max.x > inner_min.x)
        dl->AddRectFilledMultiColor(inner_min, inner_max, top, top, bottom, bottom);
    // top and bottom edge fills to carry the ramp to the rounded edges
    dl->AddRectFilled(ImVec2(min.x, min.y), ImVec2(max.x, min.y + radius), top, radius);
    dl->AddRectFilled(ImVec2(min.x, max.y - radius), ImVec2(max.x, max.y), bottom, radius);
    dl->AddRectFilledMultiColor(min, ImVec2(max.x, min.y + radius), top, top, top, top);
    dl->AddRectFilledMultiColor(ImVec2(min.x, max.y - radius), max, bottom, bottom, bottom,
                                bottom);
}

// Simpler, robust gradient: vertical multi-color fill across the rect with
// small corner rounding sacrificed where the gradient runs (the tiles are big;
// 15px corners vs 78px height is a small visual compromise the original made
// too via its fan mesh — here we emulate with a rounded outline + gradient
// body).


void chip(const char *label, ImU32 fg, ImU32 bg, ImU32 ring) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = font_display();
    float pad = 9.0f;
    ImVec2 text = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, label);
    ImVec2 size(text.x + pad * 2.0f, 19.0f);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    dl->AddRectFilled(p0, p1, bg, size.y * 0.5f);
    dl->AddRect(p0, p1, ring, size.y * 0.5f);
    dl->AddText(f, f->FontSize, ImVec2(p0.x + pad, p0.y + (size.y - text.y) * 0.5f), fg, label);
    ImGui::Dummy(size);
}

bool chip_toggle(const char *id, const char *label, bool active, ImU32 accent) {
    ImGui::PushID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = font_display();
    float pad = 11.0f;
    ImVec2 text = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, label);
    ImVec2 size(text.x + pad * 2.0f, 30.0f);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    ImGui::InvisibleButton(label, size);
    bool hovered = ImGui::IsItemHovered();
    bool clicked = ImGui::IsItemClicked();

    float h = ImGui::GetIO().DeltaTime * 10.0f;
    static std::string hover_state; // not used; simple immediate colors
    (void)hover_state;
    if (active) {
        grad_rounded(dl, p0, p1, size.y * 0.5f, lerp_u32(accent, TEXT, 0.10f),
                     mute(accent, 0.25f));
        dl->AddRect(p0, p1, accent, size.y * 0.5f);
        dl->AddText(f, f->FontSize, ImVec2(p0.x + pad, p0.y + (size.y - text.y) * 0.5f),
                    ON_ACCENT, label);
    } else {
        ImU32 fill = hovered ? PANEL_3 : PANEL_2;
        dl->AddRectFilled(p0, p1, fill, size.y * 0.5f);
        dl->AddRect(p0, p1, hovered ? STROKE_HI : STROKE, size.y * 0.5f);
        dl->AddText(f, f->FontSize, ImVec2(p0.x + pad, p0.y + (size.y - text.y) * 0.5f),
                    hovered ? TEXT : DIM, label);
    }
    (void)h;
    ImGui::PopID();
    return clicked;
}

bool tile(const char *id, ImVec2 size, const char *main, const char *sub, ImU32 top, ImU32 bottom,
          ImU32 ring, ImU32 main_color) {
    ImGui::PushID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    ImGui::InvisibleButton("tile", size);
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    bool clicked = ImGui::IsItemActivated();

    ImU32 t = held ? lerp_u32(top, BG, 0.25f) : lerp_u32(top, TEXT, 0.06f * (hovered ? 1 : 0));
    ImU32 b = bottom;
    // rounded gradient: fill body gradient, then ring, then top highlight
    grad_rounded(dl, p0, p1, 10.0f, t, b);
    dl->AddRect(p0, p1, lerp_u32(ring, TEXT, 0.35f * (hovered ? 1 : 0)), 10.0f);
    // top highlight hairline
    dl->AddLine(ImVec2(p0.x + 10, p0.y + 2.0f), ImVec2(p1.x - 10, p0.y + 2.0f),
                IM_COL32(255, 255, 255, (int)(46 + 60 * (hovered ? 1 : 0))), 1.5f);

    ImFont *f = font_display();
    float main_size = (size.y * 0.42f < 20.0f ? 20.0f : (size.y * 0.42f > 40.0f ? 40.0f : size.y * 0.42f));
    // scale the display font via ImGuiSetWindowFontScale-free path: use
    // PushFont only if we have sized variants; draw with scaled size param.
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, main);
    ImVec2 center(p0.x + size.x * 0.5f, sub[0] ? p0.y + size.y * 0.44f : p0.y + size.y * 0.5f);
    // Manual centering with the font's size (texture is fixed at base size;
    // for big numerals the display font IS big (28), use as-is)
    dl->AddText(f, f->FontSize, ImVec2(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f), main_color,
                main);
    if (sub[0]) {
        ImVec2 ss = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, sub);
        dl->AddText(f, f->FontSize * 0.5f, ImVec2(p1.x - size.x * 0.5f - ss.x * 0.25f,
                                                  p1.y - size.y * 0.155f - ss.y * 0.25f),
                    lerp_u32(main_color, TEXT, 0.35f), sub);
    }
    ImGui::PopID();
    return clicked;
}

bool ghost_button(const char *id, const char *label, ImU32 accent) {
    ImGui::PushID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = font_display();
    ImVec2 text = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, label);
    ImVec2 size(text.x + 26.0f, 30.0f);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    ImGui::InvisibleButton(label, size);
    bool hovered = ImGui::IsItemHovered();
    bool clicked = ImGui::IsItemClicked();
    dl->AddRectFilled(p0, p1, lerp_u32(BG, PANEL_3, 0.6f * (hovered ? 1 : 0)), 8.0f);
    dl->AddRect(p0, p1, lerp_u32(STROKE, accent, hovered ? 1 : 0), 8.0f);
    dl->AddText(f, f->FontSize, ImVec2(p0.x + 13.0f, p0.y + (size.y - text.y) * 0.5f),
                hovered ? TEXT : DIM, label);
    ImGui::PopID();
    return clicked;
}

bool accent_button(const char *id, const char *label, ImU32 accent, ImU32 dark) {
    ImGui::PushID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = font_display();
    ImVec2 text = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, label);
    ImVec2 size(text.x + 34.0f, 42.0f);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    ImGui::InvisibleButton(label, size);
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    bool clicked = ImGui::IsItemClicked();
    ImU32 top = lerp_u32(accent, TEXT, 0.08f * (hovered ? 1 : 0) + (held ? -0.15f : 0.0f));
    grad_rounded(dl, p0, p1, 11.0f, top, dark);
    dl->AddRect(p0, p1, lerp_u32(accent, TEXT, 0.3f), 11.0f);
    dl->AddText(f, f->FontSize, ImVec2(p0.x + 17.0f, p0.y + (size.y - text.y) * 0.5f),
                ON_ACCENT, label);
    ImGui::PopID();
    return clicked;
}

void ball_chip(const char *label, ImU32 fg, ImU32 bg, ImU32 ring) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = font_display();
    ImVec2 c = ImGui::GetCursorScreenPos();
    c.x += 13.5f;
    c.y += 13.5f;
    dl->AddCircleFilled(c, 13.5f, bg);
    dl->AddCircle(c, 13.5f, ring, 0, 1.4f);
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, label);
    dl->AddText(f, f->FontSize, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), fg, label);
    ImGui::Dummy(ImVec2(27.0f, 27.0f));
}

void split_bar(const char *id, ImVec2 size, float frac, ImU32 left, ImU32 right) {
    ImGui::PushID(id);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    frac = (frac < 0.0f ? 0.0f : (frac > 1.0f ? 1.0f : frac));
    dl->AddRectFilled(p0, p1, INPUT, 6.0f);
    float lw = (size.x * frac < 4.0f ? 4.0f : (size.x * frac > size.x - 4.0f ? size.x - 4.0f : size.x * frac));
    dl->AddRectFilled(p0, ImVec2(p0.x + lw, p1.y), left, 6.0f);
    dl->AddRectFilled(ImVec2(p0.x + lw, p0.y), p1, mute(right, 0.45f), 6.0f);
    // divider tick
    dl->AddRectFilled(ImVec2(p0.x + lw - 1.25f, p0.y - 1.0f), ImVec2(p0.x + lw + 1.25f, p1.y + 1.0f),
                      TEXT, 1.0f);
    ImGui::Dummy(size);
    ImGui::PopID();
}

void meter(ImVec2 size, float frac, ImU32 accent, ImU32 dark) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size.x, p0.y + size.y);
    dl->AddRectFilled(p0, p1, INPUT, 3.0f);
    float fc = (frac < 0.0f ? 0.0f : (frac > 1.0f ? 1.0f : frac));
    float w = (size.x * fc < 3.0f ? 3.0f : size.x * fc);
    dl->AddRectFilledMultiColor(p0, ImVec2(p0.x + w, p1.y), accent, accent, dark, dark);
    ImGui::Dummy(size);
}

void section_label(const char *text, ImU32 accent) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(p, ImVec2(p.x + 3.0f, p.y + 12.0f), accent, 1.5f);
    ImFont *f = font_display();
    float fs = f->FontSize * 0.45f;
    dl->AddText(f, fs, ImVec2(p.x + 10.0f, p.y - 1.0f), DIM, text);
    ImGui::Dummy(ImVec2(10.0f + f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, text).x * (fs / f->FontSize) + 6.0f, 14.0f));
}

// Card frame painted around a laid-out content rect.
void card_around(ImVec2 p0, ImVec2 p1, float pad) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 min(p0.x - pad, p0.y - pad * 0.5f);
    ImVec2 max(p1.x + pad, p1.y + pad);
    // soft shadow (a single translucent offset rect; ImGui has no blur)
    dl->AddRectFilled(ImVec2(min.x, min.y + 3.0f), ImVec2(max.x, max.y + 4.0f),
                      IM_COL32(0, 0, 0, 110), 14.0f);
    dl->AddRectFilled(min, max, PANEL, 14.0f);
    dl->AddRect(min, max, STROKE, 14.0f);
}

} // namespace gscpp
