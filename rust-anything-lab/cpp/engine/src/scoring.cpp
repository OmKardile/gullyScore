// gscpp scoring engine — port of rust/engine/src/scoring.rs (which is itself
// a proved port of scoringEngine.ts). Every function mirrors the Rust one
// one-to-one; cases.jsonl is the behavioral proof.
#include "js_helpers.h"
#include "domain.h"
#include "scoring.h"

#include <algorithm>
#include <unordered_map>

namespace gscpp {

// ---------------------------------------------------------------------------
// Round 1 — the crease unit
// ---------------------------------------------------------------------------

// TS: `${Math.floor(n/6)}.${n%6}` — div_euclid + truncating % reproduce JS.
std::string format_overs(int64_t legal_balls) {
    int64_t overs = std::floor((double)legal_balls / 6.0);
    // div_euclid for non-negative inputs equals floor division; % is
    // truncating in both languages.
    int64_t o2 = legal_balls >= 0 ? legal_balls / 6 : (int64_t)std::floor((double)legal_balls / 6.0);
    int64_t balls = legal_balls - o2 * 6; // truncating remainder
    (void)overs;
    return std::to_string(o2) + "." + std::to_string(balls);
}

double parse_overs_to_decimal(int64_t legal_balls) {
    // Number(`${overs}.${balls}`) — through shortest decimal text.
    return std::stod(format_overs(legal_balls));
}

double balls_to_overs_fraction(int64_t legal_balls) {
    return (double)legal_balls / 6.0;
}

bool is_dismissal_credited_to_bowler(WicketType t) {
    switch (t) {
    case WicketType::Bowled:
    case WicketType::Caught:
    case WicketType::CaughtBowled:
    case WicketType::CaughtBehind:
    case WicketType::Lbw:
    case WicketType::Stumped:
    case WicketType::HitWicket:
        return true;
    default:
        return false;
    }
}

// playersMap lookups with JS `||` fallback (empty name → "Bowler"/"Fielder").
std::string name_of(const OrderedMap<std::string, Player> &m, const std::string &id,
                    const char *fallback) {
    auto *p = m.get(id);
    if (p && !p->name.empty()) return p->name;
    return fallback;
}

// TS: deriveLiveCrease — ballEvents may be null (the TS !ballEvents guard).
std::optional<LiveCreaseState> derive_live_crease(
    const std::optional<std::vector<BallEvent>> &ball_events, const MatchRules &rules,
    const std::vector<std::string> &batting_squad_ids,
    const std::vector<std::string> &bowling_squad_ids) {
    if (!ball_events.has_value()) return std::nullopt;
    const auto &events = *ball_events;
    if (events.empty()) return std::nullopt;

    std::string striker = batting_squad_ids.size() > 0 ? batting_squad_ids[0] : "";
    std::string non_striker = batting_squad_ids.size() > 1 ? batting_squad_ids[1] : "";
    std::string bowler = bowling_squad_ids.size() > 0 ? bowling_squad_ids[0] : "";
    int64_t legal_balls = 0;
    bool pending_batter = false;

    for (const auto &ball : events) {
        if (!ball.striker_id.empty()) striker = ball.striker_id;
        if (!ball.non_striker_id.empty()) non_striker = ball.non_striker_id;
        if (!ball.bowler_id.empty()) bowler = ball.bowler_id;
        pending_batter = false;

        int64_t runs_completed =
            ball.wicket.has_value() ? ball.wicket->runs_completed : ball.runs_bat;
        int64_t total_runs_ran = runs_completed;
        if (ball.extra_type == ExtraType::Bye || ball.extra_type == ExtraType::LegBye)
            total_runs_ran += ball.extra_runs;
        if (total_runs_ran % 2 != 0 && !striker.empty() && !non_striker.empty())
            std::swap(striker, non_striker);

        if (ball.wicket.has_value() && ball.wicket->wicket_type != WicketType::RetiredHurt)
            pending_batter = true;

        if (ball.is_legal) {
            legal_balls++;
            if (legal_balls % 6 == 0 && !rules.last_man_batting && !striker.empty() &&
                !non_striker.empty())
                std::swap(striker, non_striker);
        }
    }

    LiveCreaseState st;
    st.striker_id = striker;
    st.non_striker_id = non_striker;
    st.bowler_id = bowler;
    st.pending_batter = pending_batter;
    return st;
}

// ---------------------------------------------------------------------------
// getDismissalText
// ---------------------------------------------------------------------------

std::string get_dismissal_text(const DismissalInfo &dismissal,
                               const OrderedMap<std::string, Player> &players_map,
                               const std::string &bowler_id) {
    std::string bowler_name = name_of(players_map, bowler_id, "Bowler");
    std::string fielder_names;
    for (size_t i = 0; i < dismissal.fielder_ids.size(); i++) {
        if (i) fielder_names += ", ";
        fielder_names += name_of(players_map, dismissal.fielder_ids[i], "Fielder");
    }

    switch (dismissal.wicket_type) {
    case WicketType::Bowled: return "b " + bowler_name;
    case WicketType::Caught:
        if (!fielder_names.empty()) return "c " + fielder_names + " b " + bowler_name;
        return "c & b " + bowler_name;
    case WicketType::CaughtBowled: return "c & b " + bowler_name;
    case WicketType::CaughtBehind:
        if (!fielder_names.empty()) return "c \xE2\x80\xA0" + fielder_names + " b " + bowler_name;
        return "c & b " + bowler_name;
    case WicketType::Lbw: return "lbw b " + bowler_name;
    case WicketType::RunOut:
        if (!fielder_names.empty()) return "run out (" + fielder_names + ")";
        return "run out";
    case WicketType::Stumped:
        if (!fielder_names.empty()) return "st \xE2\x80\xA0" + fielder_names + " b " + bowler_name;
        return "st b " + bowler_name;
    case WicketType::HitWicket: return "hit wicket b " + bowler_name;
    case WicketType::HitBallTwice: return "hit the ball twice";
    case WicketType::ObstructingField: return "obstructing the field";
    case WicketType::HandledBall: return "handled the ball";
    case WicketType::TimedOut: return "timed out";
    case WicketType::RetiredOut: return "retired out";
    case WicketType::RetiredHurt: return "retired hurt";
    }
    return "";
}

// ---------------------------------------------------------------------------
// replayInnings — the single most important function in the app
// ---------------------------------------------------------------------------

struct BowlerAcc {
    int64_t legal_balls{};
    int64_t runs_conceded{};
    int64_t wickets{};
    int64_t wides{};
    int64_t no_balls{};
    int64_t dots{};
};

InningsScorecard replay_innings(
    const std::vector<BallEvent> &ball_events, const MatchRules &rules,
    const std::vector<std::string> &batting_squad_ids,
    const std::vector<std::string> & /*bowling_squad_ids*/,
    const OrderedMap<std::string, Player> &players_map,
    std::optional<int64_t> target_runs, std::optional<bool> is_super_over) {
    ExtrasBreakdown extras{};

    OrderedMap<std::string, BatterInningsStat> batters;
    OrderedMap<std::string, BowlerAcc> bowlers;
    int64_t batting_order_counter = 0;

    std::vector<FallOfWicket> fall_of_wickets;
    std::vector<Partnership> partnerships;
    std::vector<OverSummary> over_summaries;

    int64_t total_runs = 0, total_wickets = 0, legal_balls_count = 0;

    std::string current_striker_id, current_non_striker_id, current_bowler_id;

    // Active partnership trackers
    int64_t current_part_runs = 0, current_part_balls = 0;
    std::string part_p1_id;
    int64_t part_p1_runs = 0, part_p1_balls = 0;
    std::string part_p2_id;
    int64_t part_p2_runs = 0, part_p2_balls = 0;

    std::vector<BallEvent> current_over_balls;
    int64_t current_over_index = 0;

    auto ensure_batter = [&](const std::string &id) {
        if (!batters.contains(id)) {
            batting_order_counter++;
            BatterInningsStat st;
            st.player_id = id;
            st.batting_order = batting_order_counter;
            batters.ensure(id) = st;
        }
    };

    for (const auto &ball : ball_events) {
        current_striker_id = ball.striker_id;
        current_non_striker_id = ball.non_striker_id;
        current_bowler_id = ball.bowler_id;

        ensure_batter(ball.striker_id);
        if (!ball.non_striker_id.empty()) ensure_batter(ball.non_striker_id);
        // ensureBowler runs unconditionally — an empty bowlerId still creates
        // a "" entry in the original.
        (void)bowlers.ensure(ball.bowler_id);

        // Initialize partnership batters if needed
        if (part_p1_id.empty() || part_p2_id.empty()) {
            part_p1_id = ball.striker_id;
            part_p2_id = ball.non_striker_id;
        }

        int64_t runs_this_ball = ball.runs_bat;
        int64_t bowler_runs_charged = 0;

        switch (ball.extra_type) {
        case ExtraType::Wide: {
            int64_t wide_cost = ball.extra_runs > 0 ? ball.extra_runs : rules.wide_run_value;
            extras.wides += wide_cost;
            extras.total += wide_cost;
            runs_this_ball += wide_cost;
            bowler_runs_charged += wide_cost;
            bowlers.get(ball.bowler_id)->wides++;
            break;
        }
        case ExtraType::NoBall: {
            int64_t nb_cost = ball.extra_runs > 0 ? ball.extra_runs : rules.no_ball_run_value;
            extras.no_balls += nb_cost;
            extras.total += nb_cost;
            runs_this_ball += nb_cost;
            bowler_runs_charged += nb_cost;
            bowlers.get(ball.bowler_id)->no_balls++;
            // Batter faced a ball on no ball
            batters.get(ball.striker_id)->balls_faced++;
            if (ball.striker_id == part_p1_id) part_p1_balls++;
            else part_p2_balls++;
            break;
        }
        case ExtraType::Bye: {
            int64_t bye_runs = ball.extra_runs;
            extras.byes += bye_runs;
            extras.total += bye_runs;
            runs_this_ball += bye_runs;
            batters.get(ball.striker_id)->balls_faced++;
            if (ball.striker_id == part_p1_id) part_p1_balls++;
            else part_p2_balls++;
            break;
        }
        case ExtraType::LegBye: {
            int64_t lb_runs = ball.extra_runs;
            extras.leg_byes += lb_runs;
            extras.total += lb_runs;
            runs_this_ball += lb_runs;
            batters.get(ball.striker_id)->balls_faced++;
            if (ball.striker_id == part_p1_id) part_p1_balls++;
            else part_p2_balls++;
            break;
        }
        case ExtraType::Penalty: {
            extras.penalties += ball.extra_runs;
            extras.total += ball.extra_runs;
            runs_this_ball += ball.extra_runs;
            break;
        }
        case ExtraType::None: {
            // Normal legal delivery
            batters.get(ball.striker_id)->balls_faced++;
            if (ball.striker_id == part_p1_id) part_p1_balls++;
            else part_p2_balls++;
            if (ball.runs_bat == 0) bowlers.get(ball.bowler_id)->dots++;
            break;
        }
        }

        // Batter scoring (byes and leg-byes never credit the batter)
        if (ball.runs_bat > 0 && ball.extra_type != ExtraType::Bye &&
            ball.extra_type != ExtraType::LegBye) {
            auto *striker = batters.get(ball.striker_id);
            striker->runs += ball.runs_bat;
            if (ball.runs_bat == 4) striker->fours++;
            if (ball.runs_bat == 6) striker->sixes++;
            bowler_runs_charged += ball.runs_bat;

            if (ball.striker_id == part_p1_id) part_p1_runs += ball.runs_bat;
            else part_p2_runs += ball.runs_bat;
        }

        bowlers.get(ball.bowler_id)->runs_conceded += bowler_runs_charged;
        total_runs += runs_this_ball;
        current_part_runs += runs_this_ball;
        current_part_balls++;

        if (ball.is_legal) {
            legal_balls_count++;
            bowlers.get(ball.bowler_id)->legal_balls++;
        }

        current_over_balls.push_back(ball);

        // Handle wicket
        if (ball.wicket.has_value() && ball.wicket->wicket_type != WicketType::RetiredHurt) {
            const auto &w = *ball.wicket;
            total_wickets++;

            if (is_dismissal_credited_to_bowler(w.wicket_type))
                bowlers.get(ball.bowler_id)->wickets++;

            ensure_batter(w.dismissed_player_id);
            auto *out_batter = batters.get(w.dismissed_player_id);
            out_batter->is_out = true;
            out_batter->dismissal_text = get_dismissal_text(w, players_map, ball.bowler_id);
            out_batter->dismissed_by_bowler_id = ball.bowler_id;
            out_batter->fielder_ids = w.fielder_ids;
            out_batter->wicket_type = w.wicket_type;

            FallOfWicket fow;
            fow.wicket_number = total_wickets;
            fow.score = total_runs;
            fow.overs = format_overs(legal_balls_count);
            fow.player_id = w.dismissed_player_id;
            fow.partnership_runs = current_part_runs;
            fall_of_wickets.push_back(fow);

            Partnership ps;
            ps.wicket_number = total_wickets;
            ps.player1_id = part_p1_id;
            ps.player1_runs = part_p1_runs;
            ps.player1_balls = part_p1_balls;
            ps.player2_id = part_p2_id;
            ps.player2_runs = part_p2_runs;
            ps.player2_balls = part_p2_balls;
            ps.total_runs = current_part_runs;
            ps.total_balls = current_part_balls;
            partnerships.push_back(ps);

            // Reset partnership for the next pair
            current_part_runs = 0;
            current_part_balls = 0;
            part_p1_id = (w.dismissed_player_id == ball.striker_id) ? ball.non_striker_id
                                                                    : ball.striker_id;
            part_p1_runs = 0;
            part_p1_balls = 0;
            part_p2_id = ""; // assigned by the next batter
            part_p2_runs = 0;
            part_p2_balls = 0;
        }

        // End of over: 6 legal balls in the current over
        size_t legal_in_over = 0;
        for (const auto &b : current_over_balls)
            if (b.is_legal) legal_in_over++;
        if (legal_in_over == 6) {
            current_over_index++;
            int64_t over_runs = 0;
            for (const auto &b : current_over_balls) {
                int64_t r = b.runs_bat;
                if (b.extra_type == ExtraType::Wide || b.extra_type == ExtraType::NoBall) {
                    r += b.extra_runs > 0 ? b.extra_runs
                         : (b.extra_type == ExtraType::Wide ? rules.wide_run_value
                                                             : rules.no_ball_run_value);
                } else if (b.extra_type == ExtraType::Bye || b.extra_type == ExtraType::LegBye ||
                           b.extra_type == ExtraType::Penalty) {
                    r += b.extra_runs;
                }
                over_runs += r;
            }
            int64_t over_wickets = 0;
            for (const auto &b : current_over_balls)
                if (b.wicket.has_value() && b.wicket->wicket_type != WicketType::RetiredHurt)
                    over_wickets++;

            OverSummary os;
            os.over_number = current_over_index;
            os.bowler_id = ball.bowler_id;
            os.runs = over_runs;
            os.wickets = over_wickets;
            os.balls = current_over_balls;
            os.cumulative_score = total_runs;
            os.cumulative_wickets = total_wickets;
            over_summaries.push_back(os);

            current_over_balls.clear();
        }
    }

    // Strike rates
    for (auto &b : batters.values) {
        b.strike_rate = b.balls_faced > 0
                            ? js_to_fixed_num((double)b.runs / (double)b.balls_faced * 100.0, 1)
                            : 0.0;
    }

    // Bowling stats: overs, economy, maidens
    std::vector<BowlerInningsStat> bowling_stats;
    for (size_t i = 0; i < bowlers.keys.size(); i++) {
        const auto &p_id = bowlers.keys[i];
        const auto &b = bowlers.values[i];
        double overs_decimal = parse_overs_to_decimal(b.legal_balls);
        double overs_fraction = balls_to_overs_fraction(b.legal_balls);
        double econ = overs_fraction > 0.0
                          ? js_to_fixed_num((double)b.runs_conceded / overs_fraction, 2)
                          : 0.0;

        // Maidens from this bowler's completed overs
        int64_t maidens = 0;
        for (const auto &os : over_summaries) {
            if (os.bowler_id != p_id) continue;
            int64_t bowler_runs_in_over = 0;
            for (const auto &bl : os.balls) {
                int64_t r = 0;
                if (bl.runs_bat > 0 && bl.extra_type != ExtraType::Bye &&
                    bl.extra_type != ExtraType::LegBye)
                    r += bl.runs_bat;
                if (bl.extra_type == ExtraType::Wide)
                    r += bl.extra_runs > 0 ? bl.extra_runs : rules.wide_run_value;
                if (bl.extra_type == ExtraType::NoBall)
                    r += bl.extra_runs > 0 ? bl.extra_runs : rules.no_ball_run_value;
                bowler_runs_in_over += r;
            }
            if (bowler_runs_in_over == 0) maidens++;
        }

        BowlerInningsStat st;
        st.player_id = p_id;
        st.overs = overs_decimal;
        st.legal_balls = b.legal_balls;
        st.maidens = maidens;
        st.runs_conceded = b.runs_conceded;
        st.wickets = b.wickets;
        st.economy = econ;
        st.wides = b.wides;
        st.no_balls = b.no_balls;
        st.dots = b.dots;
        bowling_stats.push_back(st);
    }

    // Did not bat
    std::vector<std::string> did_not_bat_player_ids;
    for (const auto &id : batting_squad_ids)
        if (!batters.contains(id)) did_not_bat_player_ids.push_back(id);

    // Completion: a side is all out at playersPerSide−1 (playersPerSide with
    // last-man), never later than the SQUAD allows (short gully sides).
    int64_t rules_max_wickets =
        rules.last_man_batting ? rules.players_per_side : rules.players_per_side - 1;
    int64_t max_wickets = std::max<int64_t>(
        1, std::min<int64_t>(rules_max_wickets,
                             (int64_t)batting_squad_ids.size() -
                                 (rules.last_man_batting ? 0 : 1)));
    int64_t max_legal_balls = rules.overs * 6;

    bool is_completed = false;
    std::optional<std::string> completion_reason;

    if (target_runs.has_value() && total_runs >= *target_runs) {
        is_completed = true;
        completion_reason = "target_reached";
    }
    if (!is_completed && total_wickets >= max_wickets && batting_squad_ids.size() > 1) {
        is_completed = true;
        completion_reason = "all_out";
    }
    if (!is_completed && legal_balls_count >= max_legal_balls) {
        is_completed = true;
        completion_reason = "overs_completed";
    }

    double run_rate =
        legal_balls_count > 0
            ? js_to_fixed_num((double)total_runs / balls_to_overs_fraction(legal_balls_count), 2)
            : 0.0;

    std::vector<BatterInningsStat> sorted_batters = batters.values;
    std::stable_sort(sorted_batters.begin(), sorted_batters.end(),
                     [](const BatterInningsStat &a, const BatterInningsStat &b) {
                         return a.batting_order < b.batting_order;
                     });

    InningsScorecard sc;
    sc.innings_index = 0; // the original hardcodes these three
    sc.total_runs = total_runs;
    sc.total_wickets = total_wickets;
    sc.legal_balls_count = legal_balls_count;
    sc.overs_formatted = format_overs(legal_balls_count);
    sc.run_rate = run_rate;
    sc.extras = extras;
    sc.batters = std::move(sorted_batters);
    sc.bowlers = std::move(bowling_stats);
    sc.fall_of_wickets = std::move(fall_of_wickets);
    sc.partnerships = std::move(partnerships);
    sc.over_summaries = std::move(over_summaries);
    sc.did_not_bat_player_ids = std::move(did_not_bat_player_ids);
    sc.current_striker_id = current_striker_id;
    sc.current_non_striker_id = current_non_striker_id;
    sc.current_bowler_id = current_bowler_id;
    sc.is_completed = is_completed;
    sc.completion_reason = completion_reason;
    sc.target_runs = target_runs;
    sc.is_super_over = is_super_over;
    return sc;
}

// ---------------------------------------------------------------------------
// calculateMatchMVPPoints
// ---------------------------------------------------------------------------

OrderedMap<std::string, MvpPoints> calculate_match_mvp_points(
    const std::vector<InningsScorecard> &scorecards) {
    OrderedMap<std::string, MvpPoints> mvp_map;

    for (const auto &sc : scorecards) {
        // Batting
        for (const auto &b : sc.batters) {
            auto &p = mvp_map.ensure(b.player_id);
            int64_t bat_pts = b.runs;
            if (b.runs >= 100) bat_pts += 50;
            else if (b.runs >= 50) bat_pts += 20;
            else if (b.runs >= 30) bat_pts += 10;
            if (b.runs >= 15 && b.strike_rate >= 150.0) bat_pts += 10;
            p.bat += bat_pts;
            p.total += bat_pts;
        }

        // Bowling
        for (const auto &bw : sc.bowlers) {
            auto &p = mvp_map.ensure(bw.player_id);
            int64_t bowl_pts = bw.wickets * 25;
            if (bw.wickets >= 5) bowl_pts += 50;
            else if (bw.wickets >= 3) bowl_pts += 20;
            bowl_pts += bw.maidens * 20;
            if (bw.legal_balls >= 12 && bw.economy < 6.0) bowl_pts += 15;
            p.bowl += bowl_pts;
            p.total += bowl_pts;
        }

        // Fielding (credited on the dismissed batter's row)
        for (const auto &b : sc.batters) {
            if (!b.is_out) continue;
            if (!b.fielder_ids.has_value()) continue;
            for (const auto &f_id : *b.fielder_ids) {
                auto &p = mvp_map.ensure(f_id);
                if (b.wicket_type == WicketType::RunOut) {
                    p.field += 15;
                    p.total += 15;
                } else if (b.wicket_type == WicketType::Caught ||
                           b.wicket_type == WicketType::CaughtBehind ||
                           b.wicket_type == WicketType::CaughtBowled ||
                           b.wicket_type == WicketType::Stumped) {
                    p.field += 10;
                    p.total += 10;
                }
            }
        }
    }

    return mvp_map;
}

// ---------------------------------------------------------------------------
// calculateTournamentPointsTable
// ---------------------------------------------------------------------------

std::vector<PointsTableRow> calculate_tournament_points_table(
    const std::vector<TournamentMatchSummary> &matches, const std::vector<std::string> &team_ids,
    int64_t win_points, int64_t tie_points, int64_t nr_points,
    const OrderedMap<std::string, Player> &players_map) {
    OrderedMap<std::string, PointsTableRow> table;
    for (const auto &t_id : team_ids) {
        PointsTableRow row;
        row.team_id = t_id;
        table.ensure(t_id) = row;
    }

    for (const auto &m : matches) {
        if (m.status != "completed") continue;
        if (m.innings.size() < 2) continue;

        const auto &inn1 = m.innings[0];
        const auto &inn2 = m.innings[1];
        // Real batting squads (NOT empty): replayInnings only marks "all_out"
        // when a squad is present, so the ICC full-quota NRR rule can fire.
        const std::vector<std::string> empty;
        const auto &team_a_ids =
            m.team_a_player_ids.has_value() ? *m.team_a_player_ids : empty;
        const auto &team_b_ids =
            m.team_b_player_ids.has_value() ? *m.team_b_player_ids : empty;
        const std::vector<std::string> &inn1_squad =
            (m.team_a_id.has_value() && inn1.batting_team_id == *m.team_a_id) ? team_a_ids
                                                                               : team_b_ids;
        const std::vector<std::string> &inn2_squad =
            (m.team_a_id.has_value() && inn2.batting_team_id == *m.team_a_id) ? team_a_ids
                                                                               : team_b_ids;
        auto sc1 = replay_innings(inn1.ball_events, m.rules, inn1_squad, {}, players_map,
                                  std::nullopt, std::nullopt);
        auto sc2 = replay_innings(inn2.ball_events, m.rules, inn2_squad, {}, players_map,
                                  sc1.total_runs + 1, std::nullopt);

        const std::string &team1 = inn1.batting_team_id;
        const std::string &team2 = inn2.batting_team_id;

        if (!table.contains(team1)) continue;
        if (!table.contains(team2)) continue;

        table.get(team1)->played++;
        table.get(team2)->played++;

        if (m.winner_team_id.has_value() && *m.winner_team_id == team1) {
            auto *t1 = table.get(team1);
            t1->won++;
            t1->points += win_points;
            table.get(team2)->lost++;
        } else if (m.winner_team_id.has_value() && *m.winner_team_id == team2) {
            auto *t2 = table.get(team2);
            t2->won++;
            t2->points += win_points;
            table.get(team1)->lost++;
        } else if (sc1.total_runs == sc2.total_runs) {
            auto *t1 = table.get(team1);
            t1->tied++;
            t1->points += tie_points;
            auto *t2 = table.get(team2);
            t2->tied++;
            t2->points += tie_points;
        } else {
            auto *t1 = table.get(team1);
            t1->no_result++;
            t1->points += nr_points;
            auto *t2 = table.get(team2);
            t2->no_result++;
            t2->points += nr_points;
        }

        // NRR: full overs quota used if all out
        double inn1_overs_faced =
            (sc1.completion_reason.has_value() && *sc1.completion_reason == "all_out")
                ? (double)m.rules.overs
                : balls_to_overs_fraction(sc1.legal_balls_count);
        double inn2_overs_faced =
            (sc2.completion_reason.has_value() && *sc2.completion_reason == "all_out")
                ? (double)m.rules.overs
                : balls_to_overs_fraction(sc2.legal_balls_count);

        auto *t1 = table.get(team1);
        t1->runs_scored += sc1.total_runs;
        t1->overs_faced += inn1_overs_faced;
        t1->runs_conceded += sc2.total_runs;
        t1->overs_bowled += inn2_overs_faced;

        auto *t2 = table.get(team2);
        t2->runs_scored += sc2.total_runs;
        t2->overs_faced += inn2_overs_faced;
        t2->runs_conceded += sc1.total_runs;
        t2->overs_bowled += inn1_overs_faced;
    }

    // Final NRR, then sort by points desc, NRR desc (stable, like JS sort)
    std::vector<PointsTableRow> rows = table.values;
    for (auto &row : rows) {
        double for_rate = row.overs_faced > 0.0 ? (double)row.runs_scored / row.overs_faced
                                                 : 0.0;
        double against_rate =
            row.overs_bowled > 0.0 ? (double)row.runs_conceded / row.overs_bowled : 0.0;
        row.nrr = js_to_fixed_num(for_rate - against_rate, 3);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const PointsTableRow &a,
                                                  const PointsTableRow &b) {
        if (a.points != b.points) return a.points > b.points;
        return a.nrr > b.nrr;
    });
    return rows;
}

// ---------------------------------------------------------------------------
// generateRoundRobinFixtures — the circle method
// ---------------------------------------------------------------------------

std::vector<RoundRobinFixture> generate_round_robin_fixtures(
    const std::vector<std::string> &team_ids, const std::string &tournament_id) {
    std::vector<std::string> teams = team_ids;
    if (teams.size() % 2 != 0) teams.push_back("BYE");

    int64_t num_rounds = (int64_t)teams.size() - 1;
    size_t half = teams.size() / 2;
    std::vector<RoundRobinFixture> fixtures;

    std::vector<std::string> current_teams = teams;

    for (int64_t round = 0; round < std::max<int64_t>(0, num_rounds); round++) {
        for (size_t i = 0; i < half; i++) {
            const std::string &team_a = current_teams[i];
            const std::string &team_b = current_teams[current_teams.size() - 1 - i];

            if (team_a != "BYE" && team_b != "BYE") {
                RoundRobinFixture f;
                f.id = "fix_" + tournament_id + "_" + std::to_string(round + 1) + "_" +
                       std::to_string(i + 1);
                f.tournament_id = tournament_id;
                f.round_name = "Round " + std::to_string(round + 1);
                f.team_a_id = team_a;
                f.team_b_id = team_b;
                f.status = "pending";
                fixtures.push_back(f);
            }
        }

        // Rotate, keeping the first fixed
        if (!current_teams.empty()) {
            std::string fixed = current_teams[0];
            std::vector<std::string> rest(current_teams.begin() + 1, current_teams.end());
            if (!rest.empty()) {
                std::string last = rest.back();
                rest.pop_back();
                std::vector<std::string> next;
                next.push_back(fixed);
                next.push_back(last);
                next.insert(next.end(), rest.begin(), rest.end());
                current_teams = next;
            }
        }
    }

    return fixtures;
}

// ---------------------------------------------------------------------------
// generateBallCommentary — template-based, zero network, zero AI
// ---------------------------------------------------------------------------

// JS replace() swaps only the FIRST underscore.
static std::string replace_first_underscore(const std::string &s) {
    auto pos = s.find('_');
    if (pos == std::string::npos) return s;
    return s.substr(0, pos) + " " + s.substr(pos + 1);
}

std::string generate_ball_commentary(const CommentaryBall &ball, const std::string &striker_name,
                                     const std::string &bowler_name) {
    if (ball.wicket.has_value()) {
        const auto &w = *ball.wicket;
        switch (w.wicket_type) {
        case WicketType::Bowled:
            return "WICKET! Clean bowled! " + bowler_name + " breaks through the defence of " +
                   striker_name + ". Absolute ripper!";
        case WicketType::Caught:
        case WicketType::CaughtBehind:
            return "WICKET! In the air and TAKEN! " + striker_name + " departs off the bowling of " +
                   bowler_name + ".";
        case WicketType::Lbw:
            return "WICKET! Loud appeal, given! " + striker_name + " trapped in front by " +
                   bowler_name + ".";
        case WicketType::RunOut:
            return "WICKET! Run out! Direct hit or quick work at the stumps finds " + striker_name +
                   " short of ground.";
        case WicketType::Stumped:
            return "WICKET! Stumped! " + striker_name +
                   " steps out, beaten in flight, keeper takes the bails off in a flash.";
        default:
            return "WICKET! " + striker_name + " is dismissed (" +
                   replace_first_underscore(wicket_type_name(w.wicket_type)) +
                   "). Big moment in the match!";
        }
    }

    if (ball.extra_type == "wide")
        return bowler_name + " sprays it wide outside the tramline. Wide called by the umpire.";
    if (ball.extra_type == "no_ball")
        return "No-ball called! Overstepping by " + bowler_name + ". Free hit coming up!";
    if (ball.extra_type == "bye")
        return "Beaten outside off, batters steal " + std::to_string(ball.extra_runs) + " bye(s).";
    if (ball.extra_type == "leg_bye")
        return "Off the pads, deflects into the gap for " + std::to_string(ball.extra_runs) +
               " leg-bye(s).";

    std::string dir_text = ball.shot_direction.has_value()
                               ? " toward " + replace_first_underscore(*ball.shot_direction)
                               : "";

    switch (ball.runs_bat) {
    case 0:
        return bowler_name + " lands it on a good length to " + striker_name +
               ", defended cleanly. Dot ball.";
    case 1:
        return striker_name + " works it gently" + dir_text + " for a brisk single.";
    case 2:
        return "Nicely placed in the gap" + dir_text +
               ". Excellent running between the wickets for a brace.";
    case 3:
        return "Pushed deep into the outfield" + dir_text +
               ", good hustle allows them to turn for three runs.";
    case 4:
        return "FOUR! Beautifully timed by " + striker_name + dir_text +
               ", races across the turf for a boundary!";
    case 6:
        return "SIX! High, handsome and into the crowd! Massive hit by " + striker_name +
               dir_text + "!";
    default:
        return striker_name + " picks up " + std::to_string(ball.runs_bat) + " runs" + dir_text +
               ".";
    }
}

} // namespace gscpp
