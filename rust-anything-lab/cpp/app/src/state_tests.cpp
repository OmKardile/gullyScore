// gscpp app state tests — port of the Rust state.rs tests (the app state is
// pure and fully headless-testable).
#include "state.h"
#include "prediction.h"
#include <cstdio>

using namespace gscpp;

static int failures = 0;
#define CHECK(cond, msg)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            fprintf(stderr, "FAIL: %s\n", msg);           \
            failures++;                                   \
        }                                                 \
    } while (0)

static LiveMatch match_with(int64_t overs, bool last_man) {
    SetupState s;
    s.overs = overs;
    s.last_man_batting = last_man;
    s.no_consecutive_overs = false;
    s.max_overs_per_bowler = 99;
    return LiveMatch(s);
}

static void dot(LiveMatch &m) { m.record_ball(0, ExtraType::None, 0, std::nullopt); }

static void test_odd_runs_rotate_strike() {
    LiveMatch m = match_with(4, false);
    std::string s0 = m.current().striker, ns0 = m.current().non_striker;
    m.record_ball(1, ExtraType::None, 0, std::nullopt);
    CHECK(m.current().striker == ns0 && m.current().non_striker == s0, "odd runs rotate");
    std::string s1 = m.current().striker, ns1 = m.current().non_striker;
    m.record_ball(2, ExtraType::None, 0, std::nullopt);
    CHECK(m.current().striker == s1 && m.current().non_striker == ns1,
          "even runs do not rotate");
}

static void test_over_completes() {
    LiveMatch m = match_with(4, false);
    for (int i = 0; i < 6; i++) dot(m);
    CHECK(m.current().awaiting_bowler, "awaiting bowler after over");
    CHECK(m.current().legal_balls_this_over == 0, "over counter reset");
    CHECK(m.current().striker == "A1", "ends swapped striker");
    CHECK(m.current().non_striker == "A0", "ends swapped non-striker");
}

static void test_wicket_bring_next_batter() {
    LiveMatch m = match_with(4, false);
    WicketInput w;
    w.wicket_type = WicketType::Bowled;
    w.dismissed_striker = true;
    w.runs_completed = 0;
    m.record_ball(0, ExtraType::None, 0, w);
    CHECK(m.current().striker == "A2", "next batter at striker end");
    CHECK(m.current().non_striker == "A1", "non-striker stays");
    auto sc = m.current_scorecard();
    CHECK(sc.total_wickets == 1, "one wicket");
    bool a0_out = false;
    for (auto &b : sc.batters)
        if (b.player_id == "A0" && b.is_out) a0_out = true;
    CHECK(a0_out, "A0 recorded out");
}

static void test_retired_hurt() {
    LiveMatch m = match_with(4, false);
    WicketInput w;
    w.wicket_type = WicketType::RetiredHurt;
    w.dismissed_striker = true;
    w.runs_completed = 0;
    m.record_ball(0, ExtraType::None, 0, w);
    auto sc = m.current_scorecard();
    CHECK(sc.total_wickets == 0, "retired hurt is not a wicket");
    CHECK(m.current().striker == "A2", "replacement comes in");
}

static void test_undo_restores_state() {
    LiveMatch m = match_with(4, false);
    for (int i = 0; i < 14; i++) m.record_ball(i % 4, ExtraType::None, 0, std::nullopt);
    LiveInnings before = m.current();
    m.record_ball(1, ExtraType::Wide, 1, std::nullopt);
    m.undo();
    CHECK(m.current().striker == before.striker && m.current().non_striker == before.non_striker &&
            m.current().bowler == before.bowler && m.current().ball_events.size() == before.ball_events.size(),
        "undo restores state");
}

static void test_innings_advances() {
    LiveMatch m = match_with(1, false); // 1-over innings
    for (int i = 0; i < 6; i++) m.record_ball(i % 2, ExtraType::None, 0, std::nullopt); // 3 runs
    CHECK(m.innings.size() == 2, "innings break");
    CHECK(m.current().target_runs.has_value() && *m.current().target_runs == 4, "target set");
    CHECK(m.current().batting_team == 1, "team B bats");
    CHECK(m.current().awaiting_bowler, "scorer picks new bowler");
    m.set_bowler("A0");
    m.record_ball(4, ExtraType::None, 0, std::nullopt);
    CHECK(m.winner.has_value() && *m.winner == 1, "team B wins");
    CHECK(m.result_text == "Team B won by 7 wickets", m.result_text.c_str());
}

static void test_defended_total() {
    LiveMatch m = match_with(1, false);
    for (int i = 0; i < 6; i++) m.record_ball(2, ExtraType::None, 0, std::nullopt); // 12
    CHECK(m.innings.size() == 2, "two innings");
    m.set_bowler("A0");
    for (int i = 0; i < 6; i++) m.record_ball(0, ExtraType::None, 0, std::nullopt);
    CHECK(m.result_text.find("Team A won by 12 runs") != std::string::npos,
          m.result_text.c_str());
}

// The app's transition logic must agree with the engine's fallback
// derivation of the crease (deriveLiveCrease) on striker/non-striker.
static void test_transition_agrees_with_engine() {
    uint64_t rng = 0x12345678;
    auto next = [&]() {
        rng ^= rng << 13;
        rng ^= rng >> 7;
        rng ^= rng << 17;
        return rng;
    };
    for (uint32_t c = 0; c < 60; c++) {
        LiveMatch m = match_with(6, false);
        int64_t n = (int64_t)(next() % 18);
        for (int64_t i = 0; i < n; i++) {
            int64_t runs = (int64_t)(next() % 5);
            ExtraType extra;
            switch (next() % 6) {
            case 0: extra = ExtraType::Wide; break;
            case 1: extra = ExtraType::NoBall; break;
            case 2: extra = ExtraType::Bye; break;
            case 3: extra = ExtraType::LegBye; break;
            default: extra = ExtraType::None; break;
            }
            int64_t extra_runs = (int64_t)(next() % 3);
            std::optional<WicketInput> wicket;
            if (next() % 8 == 0) {
                WicketInput w;
                w.wicket_type = (next() % 5 == 0) ? WicketType::RetiredHurt
                                                  : WicketType::Bowled;
                w.dismissed_striker = next() % 2 == 0;
                w.runs_completed = (int64_t)(next() % 3);
                wicket = w;
            }
            m.record_ball(runs, extra, extra_runs, wicket);
            if (m.current().awaiting_bowler && !m.winner.has_value()) {
                auto el = m.eligible_bowlers();
                if (!el.empty()) m.set_bowler(el[0].first);
            }
            if (m.winner.has_value()) break;
        }
        auto events = m.current().ball_events;
        if (events.empty()) continue;
        auto derived = derive_live_crease(events, m.setup.rules(), m.batting_squad(),
                                          m.bowling_squad());
        if (!derived.has_value()) continue;
        const auto &inn = m.current();
        // Skip pendingBatter logs (replacement incoming) and retirement logs.
        bool last_is_replacement = inn.ball_events.back().wicket.has_value();
        if (!derived->pending_batter && !last_is_replacement) {
            CHECK(inn.striker == derived->striker_id && inn.non_striker == derived->non_striker_id,
                  "case crease agreement");
        }
    }
}

int main() {
    test_odd_runs_rotate_strike();
    test_over_completes();
    test_wicket_bring_next_batter();
    test_retired_hurt();
    test_undo_restores_state();
    test_innings_advances();
    test_defended_total();
    test_transition_agrees_with_engine();
    if (failures == 0) {
        printf("app state tests: all pass\n");
        return 0;
    }
    printf("app state tests: %d FAILURES\n", failures);
    return 1;
}
