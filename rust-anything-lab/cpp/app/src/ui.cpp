// gscpp app — screen composition over the Night Stadium theme.
#include "ui.h"
#include "prediction.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline int64_t maxi64(int64_t a, int64_t b) { return a > b ? a : b; }
} // namespace

#define ImClamp2(v, lo, hi) clampf((float)(v), lo, hi)
#define ImMin2(a, b) minf(a, b)
#define ImMax2(a, b) maxf(a, b)


namespace gscpp {

// ---------------------------------------------------------------------------
// Wicket type table (order matches the Rust UI)
// ---------------------------------------------------------------------------

static const WicketType WICKET_TYPES[] = {
    WicketType::Bowled,     WicketType::Caught,   WicketType::CaughtBehind,
    WicketType::CaughtBowled, WicketType::Lbw,    WicketType::RunOut,
    WicketType::Stumped,   WicketType::HitWicket, WicketType::HitBallTwice,
    WicketType::ObstructingField, WicketType::HandledBall, WicketType::TimedOut,
    WicketType::RetiredOut, WicketType::RetiredHurt,
};
static const char *WICKET_NAMES[] = {
    "BOWLED", "CAUGHT", "CT BEHIND", "C & B", "LBW", "RUN OUT",
    "STUMPED", "HIT WICKET", "HIT TWICE", "OBSTRUCT", "HANDLED",
    "TIMED OUT", "RETIRED OUT", "RETIRED HURT",
};
constexpr int N_WICKET_TYPES = 14;

static const char *extra_wire_name(ExtraType e) {
    switch (e) {
    case ExtraType::None: return "none";
    case ExtraType::Wide: return "wide";
    case ExtraType::NoBall: return "no_ball";
    case ExtraType::Bye: return "bye";
    case ExtraType::LegBye: return "leg_bye";
    case ExtraType::Penalty: return "penalty";
    }
    return "none";
}
static const char *ball_type_wire(BallType b) {
    switch (b) {
    case BallType::Tennis: return "tennis";
    case BallType::Box: return "box";
    case BallType::Leather: return "leather";
    }
    return "tennis";
}

// Text helpers ---------------------------------------------------------------

static void text(const char *s, ImU32 color, ImFont *f) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddText(f, f->FontSize, ImGui::GetCursorScreenPos(), color, s);
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, -1.0f, -1.0f, s);
    ImGui::Dummy(ImVec2(ts.x, ts.y));
}
static void text_unscaled(const char *s, ImU32 color, float size) {
    ImFont *f = font_display();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddText(f, size, ImGui::GetCursorScreenPos(), color, s);
    ImVec2 ts = f->CalcTextSizeA(size, -1.0f, -1.0f, s);
    ImGui::Dummy(ImVec2(ts.x, ts.y));
}

// Right-aligned column inside the current row.
#define RIGHT_ALIGN(expr)                                            \
    do {                                                              \
        float w_ = ImGui::GetContentRegionAvail().x;                  \
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + w_ -            \
                             ImGui::CalcTextSize("").x /*unused*/ -   \
                             0.0f + 0.0f);                            \
        (void)w_;                                                    \
        expr;                                                         \
    } while (0)

// lay out a right-aligned item: measure, position, draw
static void right_float(void (*fn)(void *), void *arg, float item_w) {
    float avail = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - item_w);
    fn(arg);
}

// ---------------------------------------------------------------------------
// Setup screen
// ---------------------------------------------------------------------------

static void team_card(TeamSetup &team, const char *tag, ImU32 accent) {
    ImDrawList *dl = ImGui::GetWindowDrawList();

    // team name input
    ImGui::PushID(tag);
    ImVec2 row0 = ImGui::GetCursorScreenPos();
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", team.name.c_str());
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 120.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(12, 17, 29, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(26, 34, 55, 255));
    ImGui::InputText("##name", buf, sizeof(buf));
    team.name = buf;
    ImGui::PopStyleColor(2);
    // accent dot
    ImVec2 dot(row0.x + 2, row0.y + 12);
    dl->AddCircleFilled(dot, 5.0f, accent);
    // tag chip right-aligned on the same row
    ImGui::SameLine();
    chip(tag, accent, mute(accent, 0.82f), accent);

    ImGui::Dummy(ImVec2(0, 6));
    char lbl[64];
    snprintf(lbl, sizeof(lbl), "PLAYERS · %zu", team.players.size());
    section_label(lbl, accent);
    ImGui::Dummy(ImVec2(0, 4));

    for (size_t i = 0; i < team.players.size(); i++) {
        char id[32];
        snprintf(id, sizeof(id), "pl%zu", i);
        char pbuf[64];
        snprintf(pbuf, sizeof(pbuf), "%s", team.players[i].c_str());
        // index label
        char idx[8];
        snprintf(idx, sizeof(idx), "#%zu", i + 1);
        text(idx, FAINT, font_mono());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(12, 17, 29, 255));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(26, 34, 55, 255));
        ImGui::InputText(id, pbuf, sizeof(pbuf));
        team.players[i] = pbuf;
        ImGui::PopStyleColor(2);
    }

    ImGui::Dummy(ImVec2(0, 6));
    if (ghost_button("add", "+ ADD PLAYER", accent) && team.players.size() < 15)
        team.players.push_back("Player " + std::to_string(team.players.size() + 1));
    ImGui::SameLine();
    if (ghost_button("del", "- REMOVE", RED) && team.players.size() > 2)
        team.players.pop_back();
    ImGui::PopID();
}

static void rules_card(SetupState &setup) {
    // numeric rows with DragValue, right-aligned
    struct Row {
        const char *label;
        int64_t *v;
        int lo, hi;
    };
    Row rows[] = {
        {"Overs", &setup.overs, 1, 40},
        {"Players per side", &setup.players_per_side, 2, 15},
        {"Wide runs", &setup.wide_run_value, 0, 2},
        {"No-ball runs", &setup.no_ball_run_value, 1, 2},
        {"Max overs per bowler", &setup.max_overs_per_bowler, 1, 10},
    };
    for (auto &r : rows) {
        text(r.label, DIM, font_body());
        ImGui::SameLine();
        float item_w = 90.0f;
        float avail = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - item_w);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(12, 17, 29, 255));
        ImGui::SetNextItemWidth(item_w);
        int v = (int)*r.v;
        ImGui::DragInt("##v", &v, 0.25f, r.lo, r.hi);
        *r.v = v;
        ImGui::PopStyleColor(1);
    }

    // ball type chips
    text("Ball type", DIM, font_body());
    ImGui::SameLine();
    {
        float avail = ImGui::GetContentRegionAvail().x;
        float used = 0.0f;
        for (const char *n : {"TENNIS", "BOX", "LEATHER"}) used += 90.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - used - 20.0f);
        struct BT { BallType t; const char *n; };
        for (auto &b : std::vector<BT>{{BallType::Tennis, "TENNIS"},
                                        {BallType::Box, "BOX"},
                                        {BallType::Leather, "LEATHER"}}) {
            ImGui::SameLine();
            if (chip_toggle(b.n, b.n, setup.ball_type == b.t, CYAN)) setup.ball_type = b.t;
        }
    }

    ImGui::Dummy(ImVec2(0, 4));
    ImGui::PushStyleColor(ImGuiCol_Text, col32_to_vec4(DIM));
    ImGui::Checkbox("Free hit on no-ball", &setup.free_hit_on_no_ball);
    ImGui::Checkbox("Last man batting", &setup.last_man_batting);
    ImGui::Checkbox("No consecutive overs", &setup.no_consecutive_overs);
    ImGui::PopStyleColor(1);
}

static void draw_setup(GullyApp &app) {
    // hero band
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = 118.0f;
    grad_rounded(dl, p0, ImVec2(p0.x + w, p0.y + h), 16.0f, PANEL_2, BG);
    dl->AddText(font_display(), 34.0f, ImVec2(p0.x + 18, p0.y + 24), TEXT, "GULLYSCORE");
    dl->AddText(font_body(), 14.0f, ImVec2(p0.x + 19, p0.y + 60), DIM,
                "night edition · scoring console");
    dl->AddRectFilled(ImVec2(p0.x + 19, p0.y + 83), ImVec2(p0.x + 19 + 64, p0.y + 86), LIME, 1.5f);
    // proof chips right-aligned
    {
        ImFont *f = font_display();
        const char *c1 = "PURE C++";
        const char *c2 = "ENGINE PROVED 1124/1124";
        float w1 = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, c1).x + 20.0f;
        float w2 = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, c2).x + 20.0f;
        ImVec2 r1(p0.x + w - w1 - 14, p0.y + 22);
        dl->AddRectFilled(r1, ImVec2(r1.x + w1, r1.y + 22), GREEN_D, 11.0f);
        dl->AddText(f, f->FontSize * 0.5f, ImVec2(r1.x + 10, r1.y + 6), LIME, c1);
        ImVec2 r2(p0.x + w - w2 - 14, p0.y + 52);
        dl->AddRectFilled(r2, ImVec2(r2.x + w2, r2.y + 22), CYAN_D, 11.0f);
        dl->AddText(f, f->FontSize * 0.5f, ImVec2(r2.x + 10, r2.y + 6), CYAN, c2);
    }
    ImGui::Dummy(ImVec2(w, h));

    ImGui::Dummy(ImVec2(0, 10));
    team_card(app.setup.team_a, "BATTING FIRST", GREEN);
    ImGui::Dummy(ImVec2(0, 8));
    team_card(app.setup.team_b, "BOWLING FIRST", CYAN);

    ImGui::Dummy(ImVec2(0, 10));
    rules_card(app.setup);

    ImGui::Dummy(ImVec2(0, 14));
    float bw = ImGui::GetContentRegionAvail().x;
    if (tile("start", ImVec2(bw, 54.0f), "START MATCH", "", GREEN, GREEN_D, GREEN,
             ON_ACCENT)) {
        auto err = app.start_match();
        app.setup_error_hint = err;
    }
    if (app.setup_error_hint.has_value()) {
        ImGui::Dummy(ImVec2(0, 8));
        text(app.setup_error_hint->c_str(), RED, font_body());
    }
    ImGui::Dummy(ImVec2(0, 12));
}

// ---------------------------------------------------------------------------
// Live screen
// ---------------------------------------------------------------------------

static void scoreboard(const LiveMatch &live, UiState &ui) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    auto sc = live.current_scorecard();

    const LiveInnings &inn = live.current();
    const std::string &batting_name =
        inn.batting_team == 0 ? live.setup.team_a.name : live.setup.team_b.name;

    // win probability
    int win_a = 50, win_b = 50;
    if (!inn.ball_events.empty()) {
        auto m = live.engine_match_view();
        std::optional<int64_t> first_total;
        if (live.innings.size() == 2) {
            int64_t sum = 0;
            for (const auto &b : live.innings[0].ball_events) sum += b.runs_bat;
            first_total = sum;
        }
        auto p = calculate_live_win_probability(m, sc, first_total, 0.5);
        win_a = (int)p.team_a_win_prob;
        win_b = (int)p.team_b_win_prob;
    }

    // flash animation
    double now = ImGui::GetTime();
    if (ui.last_seen_runs != sc.total_runs) {
        ui.last_seen_runs = sc.total_runs;
        if (ui.flash_until <= now) ui.flash_until = now + 0.5;
    }
    float flash = clampf((float)((ui.flash_until - now) / 0.5), 0.0f, 1.0f);

    // row 1: team + chips
    std::string team_upper = batting_name;
    std::transform(team_upper.begin(), team_upper.end(), team_upper.begin(), ::toupper);
    text(team_upper.c_str(), LIME, font_display());
    ImGui::SameLine();
    if (inn.free_hit) {
        ImGui::SameLine();
        text("FREE HIT", lerp_u32(AMBER, TEXT, 0.5f), font_display());
    }
    // right chips
    {
        float avail = ImGui::GetContentRegionAvail().x;
        char inn_lbl[32];
        snprintf(inn_lbl, sizeof(inn_lbl), "INNINGS %zu", live.innings.size());
        ImFont *f = font_display();
        float cw = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, inn_lbl).x + 26.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - cw);
        chip(inn_lbl, DIM, PANEL_2, STROKE_HI);
        if (live.innings.size() == 2) {
            ImGui::SameLine();
            char t[64];
            int64_t need = (*inn.target_runs - sc.total_runs);
            snprintf(t, sizeof(t), "TARGET %ld · NEED %ld", (long)*inn.target_runs,
                     (long)(need > 0 ? need : 0));
            chip(t, AMBER, mute(AMBER_D, 0.15f), AMBER);
        }
    }

    // row 2: big score
    {
        float avail = ImGui::GetContentRegionAvail().x;
        char runs[16];
        snprintf(runs, sizeof(runs), "%ld", (long)sc.total_runs);
        ImFont *f = font_display();
        float score_w = f->CalcTextSizeA(f->FontSize, -1, -1, runs).x * (1.0f + 0.06f * flash);
        char wk[8];
        snprintf(wk, sizeof(wk), "/%ld", (long)sc.total_wickets);
        float wk_w = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, wk).x;
        dl->AddText(f, f->FontSize * (1.0f + 0.06f * flash), ImGui::GetCursorScreenPos(),
                    lerp_u32(TEXT, GREEN, flash * 0.8f), runs);
        // overs block right
        char overs[16];
        snprintf(overs, sizeof(overs), "%s", sc.overs_formatted.c_str());
        float ov_w = f->CalcTextSizeA(f->FontSize, -1, -1, overs).x;
        char crr[24];
        snprintf(crr, sizeof(crr), "CRR %.1f", sc.run_rate);
        float crr_w = f->CalcTextSizeA(f->FontSize * 0.4f, -1, -1, crr).x;
        float ovlbl_w = 44.0f;
        float right_block = ov_w + 8 + crr_w + 8 + ovlbl_w;
        ImVec2 base = ImGui::GetCursorScreenPos();
        dl->AddText(f, f->FontSize, ImVec2(base.x + score_w + 6, base.y + 8), DIM, wk);
        float x1 = base.x + avail - ovlbl_w;
        dl->AddText(f, f->FontSize, ImVec2(x1, base.y), TEXT, overs);
        dl->AddText(f, f->FontSize * 0.45f, ImVec2(x1 + ov_w - crr_w, base.y + 4), FAINT, crr);
        dl->AddText(f, f->FontSize * 0.45f,
                    ImVec2(x1 + ov_w - crr_w - 46, base.y + 4), FAINT, "OV LIMIT 8");
        ImGui::Dummy(ImVec2(avail, f->FontSize * 1.3f));
    }

    // row 3: win prob split bar + labels
    split_bar("winprob", ImVec2(ImGui::GetContentRegionAvail().x, 9.0f),
              (float)win_a / 100.0f, GREEN, CYAN);
    ImGui::Dummy(ImVec2(0, 4));
    {
        char la[64], lb[64];
        snprintf(la, sizeof(la), "%s %d", live.setup.team_a.name.c_str(), win_a);
        snprintf(lb, sizeof(lb), "%d %s", win_b, live.setup.team_b.name.c_str());
        text(la, mute(GREEN, 0.25f), font_display());
        ImGui::SameLine();
        float avail = ImGui::GetContentRegionAvail().x;
        ImFont *f = font_display();
        float lb_w = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, lb).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - lb_w);
        text(lb, mute(CYAN, 0.25f), font_display());
    }
}

static void ball_chip_event(const BallEvent &b) {
    char label[8];
    ImU32 fg, bg, ring;
    if (b.wicket.has_value()) {
        snprintf(label, sizeof(label), "W");
        fg = ON_ACCENT; bg = RED; ring = RED;
    } else {
        switch (b.extra_type) {
        case ExtraType::Wide:
            snprintf(label, sizeof(label), "wd");
            fg = AMBER; bg = BG; ring = AMBER; break;
        case ExtraType::NoBall:
            snprintf(label, sizeof(label), "nb");
            fg = AMBER; bg = BG; ring = AMBER; break;
        case ExtraType::Bye:
            snprintf(label, sizeof(label), "b");
            fg = CYAN; bg = BG; ring = CYAN; break;
        case ExtraType::LegBye:
            snprintf(label, sizeof(label), "lb");
            fg = CYAN; bg = BG; ring = CYAN; break;
        case ExtraType::Penalty:
            snprintf(label, sizeof(label), "p");
            fg = AMBER; bg = BG; ring = AMBER; break;
        default:
            snprintf(label, sizeof(label), "%ld", (long)b.runs_bat);
            switch (b.runs_bat) {
            case 0: fg = FAINT; bg = PANEL; ring = STROKE; break;
            case 4: fg = ON_ACCENT; bg = GREEN; ring = GREEN; break;
            case 6: fg = ON_ACCENT; bg = AMBER; ring = AMBER; break;
            default: fg = TEXT; bg = PANEL_2; ring = STROKE_HI; break;
            }
        }
    }
    ball_chip(label, fg, bg, ring);
}

static void player_card(const char *tag, const std::string &name, const std::string &stats,
                        const std::string &extra, ImU32 accent, bool striker) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = 86.0f;

    if (tag[0]) {
        dl->AddText(font_display(), font_display()->FontSize * 0.45f, ImVec2(p0.x + 10, p0.y + 6),
                    mute(accent, 0.15f), tag);
    }
    std::string n = (striker ? name + " *" : name);
    dl->AddText(font_bold(), font_bold()->FontSize, ImVec2(p0.x + 10, p0.y + 22),
                striker ? TEXT : DIM, n.c_str());
    dl->AddText(font_mono(), font_mono()->FontSize, ImVec2(p0.x + 10, p0.y + 44), TEXT,
                stats.c_str());
    if (!extra.empty())
        dl->AddText(font_mono(), font_mono()->FontSize * 0.8f, ImVec2(p0.x + 10, p0.y + 62), FAINT,
                    extra.c_str());
    // card frame + accent bar
    dl->AddRectFilled(ImVec2(p0.x, p0.y + 3), ImVec2(p0.x + w, p0.y + h + 3),
                     IM_COL32(0, 0, 0, 110), 14.0f);
    dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + h), PANEL, 14.0f);
    dl->AddRect(p0, ImVec2(p0.x + w, p0.y + h), STROKE, 14.0f);
    dl->AddRectFilled(ImVec2(p0.x + 1, p0.y + 14), ImVec2(p0.x + 4, p0.y + h - 14),
                      striker ? accent : STROKE, 1.5f);
    ImGui::Dummy(ImVec2(w, h));
}

static void draw_ball_tab(GullyApp &app, UiState &ui) {
    const LiveMatch &live = *app.live;
    auto sc = live.current_scorecard();
    const LiveInnings &inn = live.current();

    auto name_of = [&](const std::string &id) { return live.player_name(id); };
    auto bat = [&](const std::string &id) -> std::pair<std::string, std::string> {
        for (const auto &b : sc.batters)
            if (b.player_id == id)
                return {std::to_string(b.runs) + " (" + std::to_string(b.balls_faced) + ")",
                        "SR " + std::to_string((int)b.strike_rate)};
        return {"0 (0)", "SR 0"};
    };
    auto bowl = [&](const std::string &id) -> std::pair<std::string, std::string> {
        for (const auto &b : sc.bowlers)
            if (b.player_id == id)
                return {std::to_string(b.wickets) + "/" + std::to_string(b.runs_conceded) + " · " +
                            std::to_string((int)b.overs) + " OV",
                        "ECON " + std::to_string(b.economy).substr(0, 4)};
        return {"0/0 · 0 OV", "ECON 0"};
    };

    // this over + projection
    if (!sc.over_summaries.empty()) {
        const auto &ov = sc.over_summaries.back();
        text(("THIS OVER · #" + std::to_string(ov.over_number)).c_str(), DIM, font_display());
        ImGui::SameLine();
        for (const auto &b : ov.balls) {
            ImGui::SameLine();
            ball_chip_event(b);
        }
        ImGui::SameLine();
        float avail = ImGui::GetContentRegionAvail().x;
        char rr[32];
        snprintf(rr, sizeof(rr), "%ld RUNS", (long)ov.runs);
        ImFont *f = font_display();
        float rw = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, rr).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - rw);
        text(rr, AMBER, font_display());
    } else {
        text("THIS OVER · #1", DIM, font_display());
    }
    if (!inn.ball_events.empty()) {
        ImGui::Dummy(ImVec2(0, 4));
        int64_t ceiling = LiveMatch::max_wickets_for(live.setup.rules(), live.batting_squad().size());
        auto p = calculate_projected_score(sc.total_runs, sc.legal_balls_count,
                                           live.setup.overs, sc.total_wickets, ceiling,
                                           ball_type_wire(live.setup.ball_type));
        char proj[48], par[32];
        snprintf(proj, sizeof(proj), "PROJ %ld - %ld", (long)p.projected_min,
                 (long)p.projected_max);
        snprintf(par, sizeof(par), "PAR %ld", (long)p.par_score);
        chip(proj, CYAN, mute(CYAN_D, 0.35f), mute(CYAN, 0.6f));
        ImGui::SameLine();
        chip(par, LIME, mute(GREEN_D, 0.35f), mute(GREEN, 0.6f));
    }

    ImGui::Dummy(ImVec2(0, 8));

    // crease: three columns
    float third = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
    auto sr = bat(inn.striker);
    auto ns = bat(inn.non_striker);
    auto bw = bowl(inn.bowler);
    player_card("BATTING", name_of(inn.striker), sr.first, sr.second, LIME, true);
    ImGui::SameLine();
    player_card("", name_of(inn.non_striker), ns.first, ns.second, STROKE, false);
    ImGui::SameLine();
    player_card("BOWLING", name_of(inn.bowler), bw.first, bw.second, CYAN, false);

    ImGui::Dummy(ImVec2(0, 8));

    // last ball commentary
    if (!inn.ball_events.empty()) {
        const BallEvent &last = inn.ball_events.back();
        CommentaryBall cb;
        cb.runs_bat = last.runs_bat;
        cb.extra_type = extra_wire_name(last.extra_type);
        cb.extra_runs = last.extra_runs;
        cb.is_legal = last.is_legal;
        cb.wicket = last.wicket;
        auto c = generate_ball_commentary(cb, name_of(last.striker_id), name_of(last.bowler_id));
        text("LAST BALL", FAINT, font_display());
        ImGui::SameLine();
        text(c.c_str(), TEXT, font_body());
    }

    ImGui::Dummy(ImVec2(0, 10));

    // run pad
    section_label("THIS BALL", LIME);
    ImGui::Dummy(ImVec2(0, 4));
    float w = (ImGui::GetContentRegionAvail().x - 24.0f) / 4.0f;
    float h = ImMin2(w * 1.15f, 78.0f);
    char lbl[4];
    for (int r = 0; r <= 3; r++) {
        snprintf(lbl, sizeof(lbl), "%d", r);
        ImGui::SameLine();
        if (tile(("run" + std::to_string(r)).c_str(), ImVec2(w, h), lbl, "", PANEL_3, PANEL,
                 STROKE_HI, TEXT)) {
            app.record(r, ExtraType::None, 0, std::nullopt);
        }
    }
    ImGui::Dummy(ImVec2(0, 8));
    for (auto &spec : std::vector<std::tuple<const char *, const char *, ImU32, ImU32>>{
             {"4", "FOUR", GREEN, GREEN_D},
             {"6", "SIX", AMBER, AMBER_D},
             {"5", "", PANEL_3, PANEL},
             {"W", "WICKET", RED, RED_D}}) {
        ImGui::SameLine();
        const char *main = std::get<0>(spec);
        const char *sub = std::get<1>(spec);
        ImU32 top = std::get<2>(spec);
        ImU32 bottom = std::get<3>(spec);
        if (main[0] == 'W') {
            if (tile("wkt", ImVec2(w, h), main, sub, RED, RED_D, RED, ON_ACCENT)) {
                ui.wicket_type_idx = 0;
                ui.dismissed_striker = true;
                ui.runs_completed = 0;
                app.overlay = Overlay::Wicket;
            }
        } else if (main[0] == '5') {
            if (tile("five", ImVec2(w, h), "5", "", PANEL_3, PANEL, STROKE_HI, TEXT))
                app.record(5, ExtraType::None, 0, std::nullopt);
        } else if (main[0] == '4') {
            if (tile("four", ImVec2(w, h), main, sub, GREEN, GREEN_D, GREEN, ON_ACCENT))
                app.record(4, ExtraType::None, 0, std::nullopt);
        } else {
            if (tile("six", ImVec2(w, h), main, sub, AMBER, AMBER_D, AMBER, ON_ACCENT))
                app.record(6, ExtraType::None, 0, std::nullopt);
        }
    }

    ImGui::Dummy(ImVec2(0, 10));

    // extras
    section_label("EXTRAS", AMBER);
    ImGui::Dummy(ImVec2(0, 4));
    float ew = 62.0f;
    struct Extra { const char *lbl; ExtraType t; ImU32 accent; };
    for (auto &e : std::vector<Extra>{{"WD", ExtraType::Wide, AMBER},
                                      {"NB", ExtraType::NoBall, AMBER},
                                      {"B", ExtraType::Bye, CYAN},
                                      {"LB", ExtraType::LegBye, CYAN}}) {
        ImGui::SameLine();
        bool wide_nb = (e.t == ExtraType::Wide || e.t == ExtraType::NoBall);
        const char *sub = wide_nb ? "RULE" : "RUNS";
        if (tile(("extra" + std::string(e.lbl)).c_str(), ImVec2(ew, 44.0f), e.lbl, sub, PANEL_3,
                 PANEL, e.accent, e.accent)) {
            int64_t runs = wide_nb ? 0 : ui.extra_runs;
            app.record(0, e.t, runs, std::nullopt);
        }
    }
    ImGui::SameLine();
    // extra runs stepper
    {
        float avail = ImGui::GetContentRegionAvail().x;
        float stepper = 110.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - stepper);
        if (ghost_button("ex+", "+", CYAN)) ui.extra_runs = ImMin2(ui.extra_runs + 1, 5);
        ImGui::SameLine();
        if (ghost_button("ex-", "-", CYAN)) ui.extra_runs = ImMax2(ui.extra_runs - 1, 0);
        ImGui::SameLine();
        char v[8];
        snprintf(v, sizeof(v), "%ld", (long)ui.extra_runs);
        text("EXTRA RUNS", FAINT, font_display());
        ImGui::SameLine();
        text(v, TEXT, font_mono());
    }
}

// ---------------------------------------------------------------------------
// Scorecard tab
// ---------------------------------------------------------------------------

static void table_header(const char *const *cols, int n) {
    for (int i = 0; i < n; i++) {
        if (i > 0) {
            // right-align numeric columns
            ImFont *f = font_display();
            float cw = f->CalcTextSizeA(f->FontSize * 0.5f, -1, -1, cols[i]).x;
            float avail = ImGui::GetContentRegionAvail().x;
            ImGui::SameLine();
        }
        text(cols[i], FAINT, font_display());
        if (i < n - 1) ImGui::SameLine();
    }
}

static void draw_scorecard_tab(GullyApp &app, UiState &ui) {
    const LiveMatch &live = *app.live;
    size_t count = std::min<size_t>(2, live.innings.size());
    if (ui.scorecard_innings >= (int)count) ui.scorecard_innings = (int)count - 1;
    if (count > 1) {
        for (size_t i = 0; i < count; i++) {
            char lbl[24];
            snprintf(lbl, sizeof(lbl), "INNINGS %zu", i + 1);
            ImGui::SameLine();
            if (chip_toggle(("inn" + std::to_string(i)).c_str(), lbl,
                            ui.scorecard_innings == (int)i, CYAN))
                ui.scorecard_innings = (int)i;
        }
        ImGui::Dummy(ImVec2(0, 8));
    }
    // fresh full-width row (SameLine chips leave the cursor mid-row)
    ImGui::NewLine();
    auto sc = live.innings_scorecard((size_t)ui.scorecard_innings);

    // batting table (proper ImGui table)
    if (ImGui::BeginTable("batting", 6, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("BATTER", ImGuiTableColumnFlags_WidthStretch);
        for (const char *c : {"R", "B", "4S", "6S", "SR"})
            ImGui::TableSetupColumn(c, ImGuiTableColumnFlags_WidthFixed, 42.0f);
        ImGui::TableHeadersRow();
        ImFont *mono = font_mono();
        for (const auto &b : sc.batters) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            std::string nm = (b.is_out ? live.player_name(b.player_id)
                                       : live.player_name(b.player_id) + " *");
            text(nm.c_str(), TEXT, font_body());
            char cells[5][16];
            snprintf(cells[0], sizeof(cells[0]), "%ld", (long)b.runs);
            snprintf(cells[1], sizeof(cells[1]), "%ld", (long)b.balls_faced);
            snprintf(cells[2], sizeof(cells[2]), "%ld", (long)b.fours);
            snprintf(cells[3], sizeof(cells[3]), "%ld", (long)b.sixes);
            snprintf(cells[4], sizeof(cells[4]), "%.1f", b.strike_rate);
            const ImU32 colors[] = {TEXT, DIM, mute(GREEN, 0.2f), mute(AMBER, 0.2f), DIM};
            for (int c = 0; c < 5; c++) {
                ImGui::TableNextColumn();
                text(cells[c], colors[c], mono);
            }
            if (b.dismissal_text.has_value()) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                text(b.dismissal_text->c_str(), FAINT, font_body());
            }
        }
        ImGui::EndTable();
    }
    if (!sc.did_not_bat_player_ids.empty()) {
        std::string dnb = "DID NOT BAT · ";
        for (size_t i = 0; i < sc.did_not_bat_player_ids.size(); i++) {
            if (i) dnb += ", ";
            dnb += live.player_name(sc.did_not_bat_player_ids[i]);
        }
        text(dnb.c_str(), FAINT, font_body());
    }

    ImGui::Dummy(ImVec2(0, 10));
    section_label("BOWLING", CYAN);
    ImGui::Dummy(ImVec2(0, 4));
    if (ImGui::BeginTable("bowling", 6, ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("BOWLER", ImGuiTableColumnFlags_WidthStretch);
        for (const char *c : {"O", "M", "R", "W", "ECON"})
            ImGui::TableSetupColumn(c, ImGuiTableColumnFlags_WidthFixed, 42.0f);
        ImGui::TableHeadersRow();
        for (const auto &b : sc.bowlers) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            text(live.player_name(b.player_id).c_str(), TEXT, font_body());
            char cells[5][16];
            snprintf(cells[0], sizeof(cells[0]), "%d", (int)b.overs);
            snprintf(cells[1], sizeof(cells[1]), "%ld", (long)b.maidens);
            snprintf(cells[2], sizeof(cells[2]), "%ld", (long)b.runs_conceded);
            snprintf(cells[3], sizeof(cells[3]), "%ld", (long)b.wickets);
            snprintf(cells[4], sizeof(cells[4]), "%.2f", b.economy);
            const ImU32 colors[] = {DIM, DIM, DIM, mute(CYAN, 0.15f), DIM};
            for (int c = 0; c < 5; c++) {
                ImGui::TableNextColumn();
                text(cells[c], colors[c], font_mono());
            }
        }
        ImGui::EndTable();
    }

    ImGui::Dummy(ImVec2(0, 10));
    section_label("EXTRAS & FOW", AMBER);
    ImGui::Dummy(ImVec2(0, 4));
    char ex[96];
    snprintf(ex, sizeof(ex), "EXTRAS %ld  (WD %ld · NB %ld · B %ld · LB %ld · PEN %ld)",
             (long)sc.extras.total, (long)sc.extras.wides, (long)sc.extras.no_balls,
             (long)sc.extras.byes, (long)sc.extras.leg_byes, (long)sc.extras.penalties);
    text(ex, DIM, font_mono());
    ImGui::Dummy(ImVec2(0, 4));
    for (const auto &f : sc.fall_of_wickets) {
        char c[48];
        snprintf(c, sizeof(c), "%ld-%ld · %s OV", (long)f.score, (long)f.wicket_number,
                 f.overs.c_str());
        chip(c, DIM, PANEL_2, STROKE_HI);
        ImGui::SameLine();
    }
}

// ---------------------------------------------------------------------------
// Overlays
// ---------------------------------------------------------------------------

static void draw_overlays(GullyApp &app, UiState &ui) {
    if (app.overlay == Overlay::Bowler) {
        ImGui::OpenPopup("next-bowler");
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, col32_to_vec4(PANEL_2));
        if (ImGui::BeginPopupModal("next-bowler", nullptr,
                                   ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove)) {
            text("NEXT OVER", CYAN, font_display());
            text("Pick the bowler", DIM, font_body());
            ImGui::Dummy(ImVec2(0, 8));
            auto eligible = app.live->eligible_bowlers();
            for (auto &[id, name] : eligible) {
                ImGui::PushID(id.c_str());
                if (ghost_button(id.c_str(), name.c_str(), CYAN)) {
                    app.live->set_bowler(id);
                    app.overlay = Overlay::None;
                }
                ImGui::PopID();
            }
            if (eligible.empty()) {
                text("No eligible bowler — check rules", AMBER, font_body());
                if (accent_button("any", "ALLOW ANYONE", AMBER, AMBER_D)) {
                    auto squad = app.live->bowling_squad();
                    if (!squad.empty()) app.live->set_bowler(squad[0]);
                    app.overlay = Overlay::None;
                }
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();
    } else if (app.overlay == Overlay::Wicket) {
        ImGui::OpenPopup("wicket");
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, col32_to_vec4(PANEL_2));
        if (ImGui::BeginPopupModal("wicket", nullptr,
                                   ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove)) {
            text_unscaled("WICKET!", RED, 22.0f);
            text("HOW OUT", DIM, font_display());
            ImGui::Dummy(ImVec2(0, 6));

            for (int i = 0; i < N_WICKET_TYPES; i++) {
                ImGui::SameLine();
                if (chip_toggle(WICKET_NAMES[i], WICKET_NAMES[i], ui.wicket_type_idx == i, RED))
                    ui.wicket_type_idx = i;
                if ((i + 1) % 4 == 0) ImGui::Dummy(ImVec2(0, 2));
            }
            ImGui::Dummy(ImVec2(0, 8));

            section_label("WHO'S OUT", LIME);
            const std::string striker_name = app.live->player_name(app.live->current().striker);
            const std::string non_striker_name =
                app.live->player_name(app.live->current().non_striker);
            if (chip_toggle("who1", (striker_name + " *").c_str(), ui.dismissed_striker, LIME))
                ui.dismissed_striker = true;
            ImGui::SameLine();
            if (chip_toggle("who2", non_striker_name.c_str(), !ui.dismissed_striker, LIME))
                ui.dismissed_striker = false;

            ImGui::Dummy(ImVec2(0, 8));
            text("RUNS COMPLETED", DIM, font_display());
            ImGui::SameLine();
            {
                float avail = ImGui::GetContentRegionAvail().x;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - 70.0f);
                if (ghost_button("rc+", "+", CYAN)) ui.runs_completed = ImMin2(ui.runs_completed + 1, 4);
                ImGui::SameLine();
                if (ghost_button("rc-", "-", CYAN)) ui.runs_completed = ImMax2(ui.runs_completed - 1, 0);
                ImGui::SameLine();
                char v[8];
                snprintf(v, sizeof(v), "%ld", (long)ui.runs_completed);
                text(v, TEXT, font_mono());
            }

            // fielders for the relevant dismissal types
            WicketType wt = WICKET_TYPES[ui.wicket_type_idx];
            bool needs_fielder = wt == WicketType::Caught || wt == WicketType::CaughtBehind ||
                                 wt == WicketType::CaughtBowled || wt == WicketType::RunOut ||
                                 wt == WicketType::Stumped;
            if (needs_fielder) {
                ImGui::Dummy(ImVec2(0, 6));
                section_label("FIELDERS", CYAN);
                auto squad = app.live->bowling_squad();
                if (ui.fielders.size() != squad.size()) ui.fielders.assign(squad.size(), false);
                for (size_t i = 0; i < squad.size(); i++) {
                    ImGui::SameLine();
                    if (chip_toggle(("fld" + std::to_string(i)).c_str(),
                                    app.live->player_name(squad[i]).c_str(), ui.fielders[i], CYAN))
                        ui.fielders[i] = !ui.fielders[i];
                    if ((i + 1) % 3 == 0) ImGui::Dummy(ImVec2(0, 2));
                }
            }

            ImGui::Dummy(ImVec2(0, 12));
            if (accent_button("rec", "RECORD WICKET", RED, RED_D)) {
                WicketInput w;
                w.wicket_type = WICKET_TYPES[ui.wicket_type_idx];
                w.dismissed_striker = ui.dismissed_striker;
                for (size_t i = 0; i < ui.fielders.size(); i++)
                    if (ui.fielders[i]) w.fielder_numbers.push_back(i);
                w.runs_completed = ui.runs_completed;
                app.record(0, ExtraType::None, 0, w);
                app.overlay = Overlay::None;
                ui.fielders.clear();
            }
            ImGui::SameLine();
            if (ghost_button("cancel", "CANCEL", DIM)) app.overlay = Overlay::None;
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();
    }
}

// ---------------------------------------------------------------------------
// Result screen
// ---------------------------------------------------------------------------

static void draw_result(GullyApp &app) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const LiveMatch &live = *app.live;

    // winner banner
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = 132.0f;
    grad_rounded(dl, p0, ImVec2(p0.x + w, p0.y + h), 16.0f, GREEN_D, BG);
    dl->AddRect(p0, ImVec2(p0.x + w, p0.y + h), mute(GREEN, 0.4f), 16.0f);
    ImFont *fd = font_display();
    dl->AddText(fd, fd->FontSize * 0.45f,
                ImVec2(p0.x + w * 0.5f - fd->CalcTextSizeA(fd->FontSize * 0.45f, -1, -1, "RESULT").x * 0.5f,
                       p0.y + 28),
                LIME, "RESULT");
    dl->AddText(fd, fd->FontSize * 0.75f,
                ImVec2(p0.x + w * 0.5f - fd->CalcTextSizeA(fd->FontSize * 0.75f, -1, -1, live.result_text.c_str()).x * 0.5f,
                       p0.y + 60),
                TEXT, live.result_text.c_str());
    // scoreline
    std::string scoreline;
    for (size_t i = 0; i < live.innings.size() && i < 2; i++) {
        auto sc = live.innings_scorecard(i);
        const std::string &bat = live.innings[i].batting_team == 0
                                    ? live.setup.team_a.name
                                    : live.setup.team_b.name;
        if (i) scoreline += "   ·   ";
        char piece[80];
        snprintf(piece, sizeof(piece), "%s %ld/%ld (%s)", bat.c_str(), (long)sc.total_runs,
                 (long)sc.total_wickets, sc.overs_formatted.c_str());
        scoreline += piece;
    }
    dl->AddText(font_mono(), font_mono()->FontSize,
                ImVec2(p0.x + w * 0.5f - font_mono()->CalcTextSizeA(font_mono()->FontSize, -1, -1, scoreline.c_str()).x * 0.5f,
                       p0.y + 104),
                DIM, scoreline.c_str());
    ImGui::Dummy(ImVec2(w, h));

    ImGui::Dummy(ImVec2(0, 14));
    section_label("MVP POINTS", AMBER);
    ImGui::Dummy(ImVec2(0, 6));
    auto mvp = live.mvp_ranking();
    int64_t max_pts = 1;
    for (size_t i = 0; i < mvp.size() && i < 5; i++)
        max_pts = ImMax2(max_pts, std::get<2>(mvp[i]));
    for (size_t i = 0; i < mvp.size() && i < 5; i++) {
        auto &[id, name, pts] = mvp[i];
        ImU32 rank_color = i == 0 ? AMBER : (i <= 2 ? CYAN : STROKE_HI);
        // rank dot
        ImVec2 c = ImGui::GetCursorScreenPos();
        c.x += 11;
        c.y += 11;
        ImGui::GetWindowDrawList()->AddCircleFilled(c, 11.0f, mute(rank_color, 0.55f));
        char rn[4];
        snprintf(rn, sizeof(rn), "%zu", i + 1);
        ImGui::GetWindowDrawList()->AddText(font_display(), font_display()->FontSize * 0.5f,
                                            ImVec2(c.x - 4, c.y - 5), TEXT, rn);
        ImGui::Dummy(ImVec2(22, 22));
        ImGui::SameLine();
        text(name.c_str(), TEXT, font_body());
        ImGui::SameLine();
        // pts + bar right-aligned
        float avail = ImGui::GetContentRegionAvail().x;
        char pts_s[24];
        snprintf(pts_s, sizeof(pts_s), "%ld PTS", (long)pts);
        ImFont *fm = font_mono();
        float pw = fm->CalcTextSizeA(fm->FontSize, -1, -1, pts_s).x + 8.0f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - pw - 80.0f);
        meter(ImVec2(80.0f, 6.0f), (float)pts / (float)max_pts, LIME, GREEN_D);
        ImGui::SameLine();
        text(pts_s, DIM, font_mono());
        ImGui::Dummy(ImVec2(0, 4));
    }

    ImGui::Dummy(ImVec2(0, 14));
    if (accent_button("new", "NEW MATCH", GREEN, GREEN_D)) {
        app.screen = Screen::Setup;
        app.live = std::nullopt;
        app.setup_error_hint = std::nullopt;
    }
}

// ---------------------------------------------------------------------------
// Main draw
// ---------------------------------------------------------------------------

void draw_app(GullyApp &app, UiState &ui) {
    // One full-viewport scrolling window hosts the whole app (the design is
    // a single-column phone layout; content can exceed the viewport).
    ImVec2 vp = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->Pos);
    ImGui::SetNextWindowSize(vp);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));
    ImGui::Begin("##gully", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);

    draw_overlays(app, ui);

    switch (app.screen) {
    case Screen::Setup:
        draw_setup(app);
        break;
    case Screen::Live:
    case Screen::Scorecard: {
        if (!app.live.has_value()) break;
        const LiveMatch &live = *app.live;
        bool match_over = live.winner.has_value();

        if (!match_over) {
            scoreboard(live, ui);
            ImGui::Dummy(ImVec2(0, 8));
        }

        if (match_over) {
            draw_result(app);
            break;
        }

        // tab strip
        if (chip_toggle("tab-ball", "BALL", ui.tab == 0, LIME)) ui.tab = 0;
        ImGui::SameLine();
        if (chip_toggle("tab-sc", "SCORECARD", ui.tab == 1, CYAN)) ui.tab = 1;
        ImGui::SameLine();
        {
            float avail = ImGui::GetContentRegionAvail().x;
            float ub_w = 80.0f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - ub_w);
            if (ghost_button("undo", "UNDO", RED)) app.undo();
        }
        ImGui::Dummy(ImVec2(0, 6));

        if (ui.tab == 0) draw_ball_tab(app, ui);
        else draw_scorecard_tab(app, ui);
        ImGui::Dummy(ImVec2(0, 12));
        break;
    }
    }

    ImGui::End();
}

} // namespace gscpp
