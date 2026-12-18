// gscpp app — platform bootstrap implementation.
#include "platform.h"

#include <fstream>
#include <sstream>
#include <vector>

// Embedded font data (generated from the shipped font files)
#include "font_data.h"

namespace gscpp {

static std::vector<char> read_file_or_fallback(const char *path, const unsigned char *fallback,
                                               size_t fallback_len) {
    std::ifstream f(path, std::ios::binary);
    if (f) {
        std::stringstream ss;
        ss << f.rdbuf();
        std::string s = ss.str();
        return std::vector<char>(s.begin(), s.end());
    }
    return std::vector<char>((const char *)fallback, (const char *)fallback + fallback_len);
}

bool load_fonts(ImGuiIO &io) {
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.FontDataOwnedByAtlas = false; // buffers owned by g_font_buffers

    // FontData must stay alive for the atlas lifetime; AddFontFromMemoryTTF
    // with default flags REUSES the caller's buffer (and frees it later),
    // so the buffers live in a program-lifetime store.
    static std::vector<std::vector<char>> buffers;
    buffers.reserve(4);

    auto load = [&](const char *file, const unsigned char *embedded, size_t len,
                    float size) -> ImFont * {
        auto data = read_file_or_fallback(file, embedded, len);
        if (data.empty()) return nullptr;
        buffers.push_back(std::move(data));
        return io.Fonts->AddFontFromMemoryTTF(buffers.back().data(),
                                              (int)buffers.back().size(), size, &cfg);
    };

    g_fonts.display = load("fonts/display-bold.ttf", font_display_bold, font_display_bold_len,
                           28.0f);
    g_fonts.body = load("fonts/body-regular.ttf", font_body_regular, font_body_regular_len,
                        16.0f);
    g_fonts.bold = load("fonts/body-bold.ttf", font_body_bold, font_body_bold_len, 16.0f);
    g_fonts.mono = load("fonts/mono-regular.ttf", font_mono_regular, font_mono_regular_len,
                        14.0f);
    return g_fonts.display && g_fonts.body && g_fonts.bold && g_fonts.mono;
}

void app_frame(GullyApp &app, UiState &ui) { draw_app(app, ui); }

} // namespace gscpp
