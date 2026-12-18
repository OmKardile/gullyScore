// gscpp app state machine — port of rust/app/src/state.rs.
// Built directly on the proved C++ engine; event-sourced undo; the state is
// a pure function of the event log plus the setup.
#pragma once
#include "scoring.h"
#include "stats.h"

#include <optional>
#include <string>
#include <vector>

namespace gscpp {

// stats.h provides calculate_player_detailed_stats + Match types.
// prediction.h provides the prediction functions.

constexpr size_t kDefaultPlayers = 8;

struct TeamSetup {
    std::string name;
    std::vector<std::string> players;
    static TeamSetup make(const std::string &name) {
        TeamSetup t;
        t.name = name;
        for (size_t i = 0; i < kDefaultPlayers; i++)
            t.players.push_back("Player " + std::to_string(i + 1));
        return t;
    }
};

struct SetupState {
    TeamSetup team_a = TeamSetup::make("Team A");
    TeamSetup team_b = TeamSetup::make("Team B");
    int64_t overs = 8;
    int64_t players_per_side = 8;
    BallType ball_type = BallType::Tennis;
    int64_t wide_run_value = 1;
    int64_t no_ball_run_value = 1;
    bool free_hit_on_no_ball = true;
    bool last_man_batting = false;
    int64_t max_overs_per_bowler = 2;
    bool no_consecutive_overs = true;

    MatchRules rules() const {
        MatchRules r;
        r.overs = overs;
        r.players_per_side = players_per_side;
        r.ball_type = ball_type;
        r.wide_run_value = wide_run_value;
        r.no_ball_run_value = no_ball_run_value;
        r.free_hit_on_no_ball = free_hit_on_no_ball;
        r.last_man_batting = last_man_batting;
        r.max_overs_per_bowler = max_overs_per_bowler;
        r.no_consecutive_overs = no_consecutive_overs;
        r.super_over_on_tie = false;
        r.track_shot_direction = false;
        return r;
    }

    std::optional<std::string> validate() const {
        auto trim = [](const std::string &s) {
            size_t a = s.find_first_not_of(" \t");
            size_t b = s.find_last_not_of(" \t");
            return a == std::string::npos ? "" : s.substr(a, b - a + 1);
        };
        if (trim(team_a.name).empty() || trim(team_b.name).empty())
            return std::optional<std::string>("Both teams need a name");
        if (team_a.players.size() < 2 || team_b.players.size() < 2)
            return std::optional<std::string>("Each team needs at least 2 players");
        if (overs < 1 || overs > 40)
            return std::optional<std::string>("Overs must be between 1 and 40");
        if (players_per_side < 2)
            return std::optional<std::string>("At least 2 players per side");
        return std::nullopt;
    }
};

// A wicket being recorded from the UI.
struct WicketInput {
    WicketType wicket_type = WicketType::Bowled;
    bool dismissed_striker = true; // which batter is out
    std::vector<size_t> fielder_numbers;
    int64_t runs_completed = 0;
};

struct LiveInnings {
    size_t batting_team{};
    std::vector<BallEvent> ball_events;
    // authoritative crease state AFTER the last event
    std::string striker, non_striker, bowler;
    size_t next_batter_idx{}; // next squad index that has not batted yet
    int64_t legal_balls_this_over{};
    bool awaiting_bowler{};
    bool free_hit{};    // free hit is live for the next ball (display rule only)
    bool is_super_over{};
    std::optional<int64_t> target_runs;

    static LiveInnings make(size_t batting_team, const std::vector<std::string> &squad,
                            std::optional<std::string> bowler,
                            std::optional<int64_t> target) {
        LiveInnings inn;
        inn.batting_team = batting_team;
        inn.striker = squad.size() > 0 ? squad[0] : "";
        inn.non_striker = squad.size() > 1 ? squad[1] : "";
        inn.bowler = bowler.value_or("");
        inn.awaiting_bowler = !bowler.has_value();
        inn.next_batter_idx = std::min<size_t>(2, squad.size());
        inn.target_runs = target;
        return inn;
    }
};

struct LiveMatch {
    SetupState setup;
    std::vector<std::string> player_ids[2]; // stable ids: A0.. / B0..
    std::vector<std::string> player_names[2];
    std::vector<LiveInnings> innings;
    std::optional<size_t> winner;
    std::string result_text;

    LiveMatch() = default;
    explicit LiveMatch(const SetupState &setup_in) { init(setup_in); }

    void init(const SetupState &setup_in) {
        setup = setup_in;
        for (size_t i = 0; i < setup.team_a.players.size(); i++)
            player_ids[0].push_back("A" + std::to_string(i));
        for (size_t i = 0; i < setup.team_b.players.size(); i++)
            player_ids[1].push_back("B" + std::to_string(i));
        player_names[0] = setup.team_a.players;
        player_names[1] = setup.team_b.players;
        winner = std::nullopt;
        result_text.clear();
        // innings 1: team A bats, team B's first bowler opens
        std::optional<std::string> bowler =
            player_ids[1].empty() ? std::nullopt : std::optional<std::string>(player_ids[1][0]);
        innings.push_back(LiveInnings::make(0, player_ids[0], bowler, std::nullopt));
    }

    LiveInnings &current() { return innings.back(); }
    const LiveInnings &current() const { return innings.back(); }
    const std::vector<std::string> &batting_squad() const {
        return player_ids[current().batting_team];
    }
    const std::vector<std::string> &bowling_squad() const {
        return player_ids[1 - current().batting_team];
    }

    std::string player_name(const std::string &id) const {
        if (id.size() >= 1 && (id[0] == 'A' || id[0] == 'B')) {
            size_t team = id[0] == 'A' ? 0 : 1;
            try {
                size_t i = (size_t)std::stoull(id.substr(1));
                if (i < player_names[team].size()) return player_names[team][i];
            } catch (...) {}
        }
        return id;
    }

    // Bowlers the scorer may pick for the next over.
    std::vector<std::pair<std::string, std::string>> eligible_bowlers() const {
        const SetupState &rules = setup;
        const auto &events = current().ball_events;
        OrderedMap<std::string, int64_t> overs_bowled;
        std::optional<std::string> last_over_bowler;
        int64_t count = 0;
        std::string prev_bowler;
        for (const auto &b : events) {
            if (b.bowler_id != prev_bowler) {
                if (count > 0) {
                    overs_bowled.ensure(prev_bowler) += 1;
                    last_over_bowler = prev_bowler;
                }
                count = 0;
                prev_bowler = b.bowler_id;
            }
            if (b.is_legal) {
                count++;
                if (count == 6) {
                    overs_bowled.ensure(prev_bowler) += 1;
                    last_over_bowler = prev_bowler;
                    count = 0;
                }
            }
        }
        std::vector<std::pair<std::string, std::string>> out;
        for (const auto &id : bowling_squad()) {
            if (rules.no_consecutive_overs && last_over_bowler.has_value() &&
                *last_over_bowler == id)
                continue;
            const int64_t *n = overs_bowled.get(id);
            if (n && *n >= rules.max_overs_per_bowler) continue;
            out.push_back({id, player_name(id)});
        }
        return out;
    }

    void set_bowler(const std::string &bowler_id) {
        current().bowler = bowler_id;
        current().awaiting_bowler = false;
    }

    // Record a ball. Mirrors the RN recording rules.
    void record_ball(int64_t runs_bat, ExtraType extra, int64_t extra_runs,
                      std::optional<WicketInput> wicket) {
        // snapshot the pre-ball crease
        std::string striker = current().striker, non_striker = current().non_striker,
                    bowler = current().bowler;
        bool is_legal = !(extra == ExtraType::Wide || extra == ExtraType::NoBall);

        std::optional<DismissalInfo> wicket_info;
        if (wicket.has_value()) {
            DismissalInfo d;
            d.wicket_type = wicket->wicket_type;
            d.dismissed_player_id =
                wicket->dismissed_striker ? striker : non_striker;
            d.dismissed_end =
                wicket->dismissed_striker ? DismissedEnd::Striker : DismissedEnd::NonStriker;
            for (size_t n : wicket->fielder_numbers) {
                d.fielder_ids.push_back(n < bowling_squad().size()
                                            ? bowling_squad()[n]
                                            : "F" + std::to_string(n));
            }
            d.runs_completed = wicket->runs_completed;
            wicket_info = d;
        }

        BallEvent ev;
        ev.striker_id = striker;
        ev.non_striker_id = non_striker;
        ev.bowler_id = bowler;
        ev.runs_bat = runs_bat;
        ev.extra_type = extra;
        ev.extra_runs = extra_runs;
        ev.is_legal = is_legal;
        ev.wicket = wicket_info;
        current().ball_events.push_back(ev);
        transition();
        check_completion();
    }

    // Apply the after-ball transition for the LAST recorded event.
    void transition() {
        size_t batting_team = innings.back().batting_team;
        std::vector<std::string> squad = player_ids[batting_team];
        bool free_hit_rule = setup.free_hit_on_no_ball;
        bool last_man = setup.last_man_batting;
        BallEvent ev = innings.back().ball_events.back();

        LiveInnings &inn = innings.back();
        // the event IS the pre-ball truth
        inn.striker = ev.striker_id;
        inn.non_striker = ev.non_striker_id;
        inn.bowler = ev.bowler_id;
        inn.awaiting_bowler = false;

        // runs completed (wicket balls carry them on the wicket info);
        // bye/leg-bye extras count toward the parity swap
        int64_t runs_completed =
            ev.wicket.has_value() ? ev.wicket->runs_completed : ev.runs_bat;
        int64_t total_ran = runs_completed;
        if (ev.extra_type == ExtraType::Bye || ev.extra_type == ExtraType::LegBye)
            total_ran += ev.extra_runs;
        bool odd = total_ran % 2 != 0;
        bool over_completed = ev.is_legal && inn.legal_balls_this_over + 1 == 6;
        if (ev.is_legal) inn.legal_balls_this_over++;
        if (odd) std::swap(inn.striker, inn.non_striker);

        if (ev.wicket.has_value()) {
            const auto &w = *ev.wicket;
            // dismissal or retirement: replace the dismissed PLAYER wherever
            // they sit after the crossing (odd runs moved them)
            std::string dismissed = (w.dismissed_end == DismissedEnd::Striker)
                                        ? ev.striker_id
                                        : ev.non_striker_id;
            if (inn.next_batter_idx < squad.size()) {
                std::string next = squad[inn.next_batter_idx];
                if (inn.striker == dismissed) inn.striker = next;
                else inn.non_striker = next;
            }
            size_t used = inn.next_batter_idx;
            for (const auto &id : {inn.striker, inn.non_striker}) {
                for (size_t pos = 0; pos < squad.size(); pos++) {
                    if (squad[pos] == id) used = std::max(used, pos + 1);
                }
            }
            inn.next_batter_idx = used;
        }

        if (over_completed) {
            inn.legal_balls_this_over = 0;
            if (!last_man) std::swap(inn.striker, inn.non_striker);
            inn.awaiting_bowler = true;
        }
        inn.free_hit = free_hit_rule && ev.extra_type == ExtraType::NoBall;
    }

    // Undo: drop the last recorded ball and replay the remaining transitions.
    void undo() {
        // if the current innings has no balls yet, we are right after an
        // innings break — go back to the previous innings' last ball
        if (innings.size() > 1 && current().ball_events.empty()) innings.pop_back();
        if (current().ball_events.empty()) return;
        current().ball_events.pop_back();

        size_t batting_team = current().batting_team;
        auto target = current().target_runs;
        bool is_super = current().is_super_over;
        std::vector<BallEvent> events = current().ball_events;
        std::vector<std::string> squad = player_ids[batting_team];
        std::optional<std::string> opener = player_ids[1 - batting_team].empty()
                                                ? std::nullopt
                                                : std::optional<std::string>(
                                                      player_ids[1 - batting_team][0]);
        LiveInnings fresh = LiveInnings::make(batting_team, squad, opener, target);
        fresh.is_super_over = is_super;
        innings.back() = fresh;
        for (const auto &ev : events) {
            innings.back().ball_events.push_back(ev);
            transition();
        }
        winner = std::nullopt;
        result_text.clear();
    }

    // ---- views ------------------------------------------------------------

    OrderedMap<std::string, Player> players_map() const {
        OrderedMap<std::string, Player> map;
        for (size_t team = 0; team < 2; team++) {
            for (size_t i = 0; i < player_ids[team].size(); i++) {
                const std::string &id = player_ids[team][i];
                Player p;
                p.id = id;
                p.name = i < player_names[team].size() ? player_names[team][i] : id;
                p.role = PlayerRole::AllRounder;
                p.batting_hand = BattingHand::Right;
                p.bowling_style = BowlingStyle::Rm;
                p.is_archived = false;
                p.created_at = 0;
                map.ensure(id) = p;
            }
        }
        return map;
    }

    // The current innings' scorecard (replayed through the proved engine).
    InningsScorecard current_scorecard() const {
        const auto &inn = current();
        return replay_innings(inn.ball_events, setup.rules(), batting_squad(),
                              bowling_squad(), players_map(), inn.target_runs,
                              inn.is_super_over);
    }

    // Public scorecard view of a completed/current innings (0-indexed).
    InningsScorecard innings_scorecard(size_t idx) const {
        size_t clamped = std::min(idx, innings.size() > 0 ? innings.size() - 1 : 0);
        return scorecard_for(clamped);
    }

    InningsScorecard scorecard_for(size_t idx) const {
        const auto &inn = innings[idx];
        std::optional<int64_t> target;
        if (idx > 0) {
            int64_t sum = 0;
            for (const auto &b : innings[0].ball_events) sum += b.runs_bat;
            target = sum + 1;
        }
        std::optional<int64_t> t = inn.target_runs.has_value() ? inn.target_runs : target;
        return replay_innings(inn.ball_events, setup.rules(), player_ids[inn.batting_team],
                              player_ids[1 - inn.batting_team], players_map(), t,
                              inn.is_super_over);
    }

    // Call after every recorded ball: advances innings / ends the match.
    void check_completion() {
        size_t idx = innings.size() - 1;
        InningsScorecard sc = scorecard_for(idx);
        if (!sc.is_completed) return;
        if (innings.size() == 1) {
            // innings break: set the chase target; the scorer picks the new
            // bowler (awaiting_bowler starts true)
            int64_t target = sc.total_runs + 1;
            innings.push_back(LiveInnings::make(1, player_ids[1], std::nullopt, target));
        } else {
            finish_match();
        }
    }

    void finish_match() {
        InningsScorecard sc1 = scorecard_for(0);
        InningsScorecard sc2 = scorecard_for(1);
        const std::string &name0 = setup.team_a.name;
        const std::string &name1 = setup.team_b.name;
        auto name_of = [&](size_t t) -> const std::string & { return t == 0 ? name0 : name1; };
        if (sc2.total_runs > sc1.total_runs) {
            int64_t ceiling = max_wickets_for(setup.rules(), player_ids[1].size());
            int64_t wickets_left = std::max<int64_t>(0, ceiling - sc2.total_wickets);
            winner = 1;
            result_text = name_of(1) + " won by " + std::to_string(wickets_left) +
                          (wickets_left == 1 ? " wicket" : " wickets");
        } else if (sc1.total_runs > sc2.total_runs) {
            int64_t margin = sc1.total_runs - sc2.total_runs;
            winner = 0;
            result_text = name_of(0) + " won by " + std::to_string(margin) +
                          (margin == 1 ? " run" : " runs");
        } else {
            result_text = "Match tied";
        }
    }

    // MVP ranking across both innings (best first): (player id, name, points)
    std::vector<std::tuple<std::string, std::string, int64_t>> mvp_ranking() const {
        std::vector<std::tuple<std::string, std::string, int64_t>> rows;
        if (innings.empty()) return rows;
        std::vector<InningsScorecard> scs;
        for (size_t i = 0; i < std::min<size_t>(2, innings.size()); i++)
            scs.push_back(scorecard_for(i));
        auto mvp = calculate_match_mvp_points(scs);
        auto names = players_map();
        for (size_t i = 0; i < mvp.keys.size(); i++) {
            const std::string &id = mvp.keys[i];
            const Player *pl = names.get(id);
            std::string name = pl ? pl->name : id;
            rows.push_back({id, name, mvp.values[i].total});
        }
        std::sort(rows.begin(), rows.end(),
                  [](const std::tuple<std::string, std::string, int64_t> &a,
                     const std::tuple<std::string, std::string, int64_t> &b) {
                      if (std::get<2>(b) != std::get<2>(a)) return std::get<2>(b) < std::get<2>(a) ? true : false;
                      return std::get<1>(a) < std::get<1>(b);
                  });
        return rows;
    }

    // Build the engine Match view for the prediction engine.
    Match engine_match_view() const {
        Match m;
        m.id = "app";
        m.team_a_id = "A";
        m.team_b_id = "B";
        m.team_a_player_ids = player_ids[0];
        m.team_b_player_ids = player_ids[1];
        m.rules = setup.rules();
        m.status = MatchStatus::Live;
        m.current_innings_index = (int64_t)(innings.size() - 1);
        for (const auto &inn : innings) {
            MatchInnings mi;
            mi.batting_team_id = inn.batting_team == 0 ? "A" : "B";
            mi.bowling_team_id = inn.batting_team == 0 ? "B" : "A";
            mi.target_runs = inn.target_runs;
            mi.is_super_over = inn.is_super_over;
            mi.ball_events = inn.ball_events;
            m.innings.push_back(mi);
        }
        if (winner.has_value()) m.winner_team_id = *winner == 0 ? "A" : "B";
        m.updated_at = 0;
        return m;
    }

    static int64_t max_wickets_for(const MatchRules &rules, size_t squad_len) {
        int64_t rules_max =
            rules.last_man_batting ? rules.players_per_side : rules.players_per_side - 1;
        return std::max<int64_t>(
            1, std::min<int64_t>(rules_max, (int64_t)squad_len -
                                                (rules.last_man_batting ? 0 : 1)));
    }
};

// ---------------------------------------------------------------------------
// App screen state
// ---------------------------------------------------------------------------

enum class Screen { Setup, Live, Scorecard };
enum class Overlay { None, Wicket, Bowler };

struct GullyApp {
    Screen screen = Screen::Setup;
    SetupState setup;
    std::optional<LiveMatch> live;
    Overlay overlay = Overlay::None;
    std::optional<std::string> setup_error_hint;

    std::optional<std::string> start_match() {
        auto err = setup.validate();
        if (err.has_value()) return err;
        live = LiveMatch(setup);
        screen = Screen::Live;
        overlay = Overlay::None;
        setup_error_hint = std::nullopt;
        return std::nullopt;
    }

    void record(int64_t runs, ExtraType extra, int64_t extra_runs,
                std::optional<WicketInput> wicket) {
        if (live.has_value()) {
            live->record_ball(runs, extra, extra_runs, wicket);
            if (!live->winner.has_value() && live->current().awaiting_bowler)
                overlay = Overlay::Bowler;
        }
    }

    void undo() {
        if (live.has_value()) {
            live->undo();
            overlay = Overlay::None;
        }
    }
};

} // namespace gscpp
