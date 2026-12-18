// gscpp app — platform bootstrap API (definitions in platform.cpp).
#pragma once
#include "ui.h"
#include "theme.h"

#include <imgui.h>

namespace gscpp {

// Load the Night Stadium fonts into the ImGui atlas (files on disk preferred,
// embedded bytes as fallback). Call before the first frame.
bool load_fonts(ImGuiIO &io);

// One app step (draws the current screen).
void app_frame(GullyApp &app, UiState &ui);

} // namespace gscpp
