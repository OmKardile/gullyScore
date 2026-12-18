// gscpp app — screen composition over the Night Stadium theme.
// A thin layer over the pure state machine in state.h: every mutation goes
// through GullyApp methods; this file only lays out widgets and reads derived
// views from the engine.
#pragma once
#include "state.h"
#include "theme.h"

namespace gscpp {

// Transient UI state (dialog selections, tab focus, flash timing) — never
// domain data.
struct UiState {
    int wicket_type_idx = 0;          // index into the wicket type table
    bool dismissed_striker = true;
    std::vector<bool> fielders;
    int64_t runs_completed = 0;
    int64_t extra_runs = 0;
    int tab = 0; // 0 = ball, 1 = scorecard
    int scorecard_innings = 0;
    double flash_until = 0.0; // wall-time until the score-pop flash ends
    int64_t last_seen_runs = -1;
};

void draw_app(GullyApp &app, UiState &ui);

} // namespace gscpp
