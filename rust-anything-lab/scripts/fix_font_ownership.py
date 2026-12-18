#!/usr/bin/env python3
"""Fix the font buffer ownership bug in platform.cpp: AddFontFromMemoryTTF
with default flags REUSES the caller's buffer (frees it at atlas destroy),
so the vector<char> holding the font died with the lambda → garbage FontData
at atlas Build time. Keep buffers in a program-lifetime store instead."""
import re

p = '/home/z/my-project/rust-anything-lab/cpp/app/src/platform.cpp'
s = open(p).read()

old_load = '''bool load_fonts(ImGuiIO &io) {
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;

    auto load = [&](const char *file, const unsigned char *embedded, size_t len,
                    float size) -> ImFont * {
        auto data = read_file_or_fallback(file, embedded, len);
        if (data.empty()) return nullptr;
        return io.Fonts->AddFontFromMemoryTTF(data.data(), (int)data.size(), size, &cfg);
    };'''
new_load = '''bool load_fonts(ImGuiIO &io) {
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
    };'''
assert old_load in s, 'load block not found'
s = s.replace(old_load, new_load)

# strip the debug prints if present
s = re.sub(r'    fprintf\(stderr, "DBG:[^\n]*\n(\n)?', '', s)
s = re.sub(r'    if \(g_fonts\.display\) \{\n        const ImFontConfig \*pc[^\n]*\n(        [^\n]*\n)*    \}\n', '', s)
open(p, 'w').write(s)
print('OWNERSHIP BUG FIXED')
