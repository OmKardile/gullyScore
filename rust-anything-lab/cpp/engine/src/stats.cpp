// gscpp player stats engine — port of rust/engine/src/stats.rs
// (calculatePlayerDetailedStats, the pure override path).
#include "js_helpers.h"
#include "scoring.h"

#include <algorithm>

namespace gscpp {

std::optional<DetailedPlayerProfileStats> calculate_player_detailed_stats(
    const std::string &player_id, const std::vector<Match> &matches,
    const OrderedMap<std::string, Player> &players_map,
    const OrderedMap<std::string, Team> &teams_map) {
    const Player *player = players_map.get(player_id);
    if (!player) return std::nullopt;

    // Teams this player belongs to (Object.values insertion order)
    std::vector<Team> teams;
    for (const auto &t : teams_map.values) {
        for (const auto &id : t.player_ids)
            if (id == player_id) { teams.push_back(t); break; }
    }

    int64_t matches_count = 0, matches_won = 0, potm_count = 0;
    int64_t batting_mvp_points = 0, bowling_mvp_points = 0, fielding_mvp_points = 0;

    int64_t batting_innings = 0, not_outs = 0, runs = 0, balls_faced = 0;
    int64_t highest_score = 0;
    bool highest_score_not_out = false;
    int64_t fours = 0, sixes = 0, thirties = 0, fifties = 0, hundreds = 0, ducks = 0;
    std::vector<PlayerRecentInnings> recent_innings;

    int64_t bowling_innings = 0, legal_balls_bowled = 0, maidens = 0, runs_conceded = 0,
        wickets = 0;
    BestBowling best_bowling{0, 999};
    int64_t three_wickets = 0, five_wickets = 0, dot_balls = 0, wides_conceded = 0,
        no_balls_conceded = 0;
    std::vector<PlayerRecentSpell> recent_spells;

    int64_t catches = 0, stumpings = 0, run_outs = 0;
    std::vector<PlayerMatchLogItem> match_logs;

    // Chronological ascending (stable, like JS sort)
    std::vector<const Match *> sorted_matches;
    for (const auto &m : matches) sorted_matches.push_back(&m);
    std::stable_sort(sorted_matches.begin(), sorted_matches.end(),
                     [](const Match *a, const Match *b) {
                         return a->updated_at < b->updated_at;
                     });

    for (const auto *m : sorted_matches) {
        bool in_team_a = false, in_team_b = false;
        for (const auto &id : m->team_a_player_ids) if (id == player_id) in_team_a = true;
        for (const auto &id : m->team_b_player_ids) if (id == player_id) in_team_b = true;

        // Appeared in ball events even if not in the formal team list
        bool appeared_in_events = false;
        for (const auto &inn : m->innings) {
            for (const auto &b : inn.ball_events) {
                if (b.striker_id == player_id || b.non_striker_id == player_id ||
                    b.bowler_id == player_id) {
                    appeared_in_events = true;
                    break;
                }
                if (b.wicket.has_value()) {
                    for (const auto &f : b.wicket->fielder_ids)
                        if (f == player_id) appeared_in_events = true;
                }
                if (appeared_in_events) break;
            }
            if (appeared_in_events) break;
        }
        if (!in_team_a && !in_team_b && !appeared_in_events) continue;

        matches_count++;

        const std::string &player_team_id =
            in_team_a ? m->team_a_id : (in_team_b ? m->team_b_id : m->team_a_id);
        const std::string &opponent_team_id =
            (player_team_id == m->team_a_id) ? m->team_b_id : m->team_a_id;
        const Team *player_team = teams_map.get(player_team_id);
        const Team *opponent_team = teams_map.get(opponent_team_id);

        if (m->winner_team_id.has_value() && *m->winner_team_id == player_team_id)
            matches_won++;
        bool is_potm =
            m->player_of_the_match_id.has_value() && *m->player_of_the_match_id == player_id;
        if (is_potm) potm_count++;

        std::string match_result = "nr";
        if (m->winner_team_id.has_value()) {
            match_result = (*m->winner_team_id == player_team_id) ? "win" : "loss";
        } else if (m->status == MatchStatus::Completed) {
            match_result = "tie";
        }

        // Replay every innings for the exact scorecard
        std::vector<InningsScorecard> scorecards;
        for (size_t idx = 0; idx < m->innings.size(); idx++) {
            const auto &inn = m->innings[idx];
            // Stored target, with the runsBat-only fallback (documented quirk
            // of the original: wides/no-balls/byes are excluded).
            std::optional<int64_t> target;
            if (idx > 0) {
                if (inn.target_runs.has_value()) {
                    target = inn.target_runs;
                } else if (!m->innings.empty()) {
                    int64_t sum = 0;
                    for (const auto &b : m->innings[0].ball_events) sum += b.runs_bat;
                    target = sum + 1;
                }
            }
            scorecards.push_back(replay_innings(
                inn.ball_events, m->rules,
                (inn.batting_team_id == m->team_a_id) ? m->team_a_player_ids
                                                      : m->team_b_player_ids,
                (inn.bowling_team_id == m->team_a_id) ? m->team_a_player_ids
                                                      : m->team_b_player_ids,
                players_map, target, inn.is_super_over));
        }

        auto mvp_map = calculate_match_mvp_points(scorecards);
        MvpPoints player_mvp{};
        if (auto *p = mvp_map.get(player_id)) player_mvp = *p;
        batting_mvp_points += player_mvp.bat;
        bowling_mvp_points += player_mvp.bowl;
        fielding_mvp_points += player_mvp.field;

        std::optional<MatchLogBatting> match_batting;
        std::optional<MatchLogBowling> match_bowling;
        MatchLogFielding match_fielding{0, 0, 0};

        for (const auto &sc : scorecards) {
            // 1. Batting
            const BatterInningsStat *b_stat = nullptr;
            for (const auto &b : sc.batters)
                if (b.player_id == player_id) { b_stat = &b; break; }
            if (b_stat) {
                batting_innings++;
                runs += b_stat->runs;
                balls_faced += b_stat->balls_faced;
                fours += b_stat->fours;
                sixes += b_stat->sixes;

                if (b_stat->runs > highest_score) {
                    highest_score = b_stat->runs;
                    highest_score_not_out = !b_stat->is_out;
                } else if (b_stat->runs == highest_score && !b_stat->is_out) {
                    highest_score_not_out = true;
                }

                if (!b_stat->is_out) not_outs++;
                if (b_stat->is_out && b_stat->runs == 0) ducks++;
                if (b_stat->runs >= 100) hundreds++;
                else if (b_stat->runs >= 50) fifties++;
                else if (b_stat->runs >= 30) thirties++;

                MatchLogBatting mb;
                mb.runs = b_stat->runs;
                mb.balls = b_stat->balls_faced;
                mb.fours = b_stat->fours;
                mb.sixes = b_stat->sixes;
                mb.strike_rate = b_stat->strike_rate;
                mb.is_out = b_stat->is_out;
                mb.dismissal_text = b_stat->dismissal_text;
                match_batting = mb;

                PlayerRecentInnings ri;
                ri.match_id = m->id;
                // locale-dependent TS fallback intentionally not ported:
                // the recorder always supplies a non-empty date
                ri.match_date = m->date;
                ri.venue = m->venue.empty() ? "Local Ground" : m->venue;
                ri.opponent_team_id = opponent_team_id;
                ri.opponent_name =
                    (opponent_team && !opponent_team->name.empty()) ? opponent_team->name
                                                                    : "Opponent";
                ri.opponent_short =
                    (opponent_team && !opponent_team->short_name.empty())
                        ? opponent_team->short_name
                        : "OPP";
                ri.runs = b_stat->runs;
                ri.balls_faced = b_stat->balls_faced;
                ri.fours = b_stat->fours;
                ri.sixes = b_stat->sixes;
                ri.strike_rate = b_stat->strike_rate;
                ri.is_out = b_stat->is_out;
                ri.dismissal_text = b_stat->dismissal_text;
                ri.result = match_result;
                ri.result_text = m->result_text.value_or("");
                recent_innings.push_back(ri);
            }

            // 2. Bowling
            const BowlerInningsStat *bw_stat = nullptr;
            for (const auto &bw : sc.bowlers)
                if (bw.player_id == player_id) { bw_stat = &bw; break; }
            if (bw_stat && bw_stat->legal_balls > 0) {
                bowling_innings++;
                legal_balls_bowled += bw_stat->legal_balls;
                runs_conceded += bw_stat->runs_conceded;
                wickets += bw_stat->wickets;
                maidens += bw_stat->maidens;
                dot_balls += bw_stat->dots;
                wides_conceded += bw_stat->wides;
                no_balls_conceded += bw_stat->no_balls;

                if (bw_stat->wickets >= 5) five_wickets++;
                else if (bw_stat->wickets >= 3) three_wickets++;

                if (bw_stat->wickets > best_bowling.wickets ||
                    (bw_stat->wickets == best_bowling.wickets &&
                     bw_stat->runs_conceded < best_bowling.runs)) {
                    best_bowling.wickets = bw_stat->wickets;
                    best_bowling.runs = bw_stat->runs_conceded;
                }

                std::string overs_formatted = std::to_string(bw_stat->legal_balls / 6) + "." +
                                               std::to_string(bw_stat->legal_balls % 6);

                MatchLogBowling mlb;
                mlb.overs_formatted = overs_formatted;
                mlb.maidens = bw_stat->maidens;
                mlb.runs = bw_stat->runs_conceded;
                mlb.wickets = bw_stat->wickets;
                mlb.economy = bw_stat->economy;
                mlb.dots = bw_stat->dots;
                match_bowling = mlb;

                PlayerRecentSpell rs;
                rs.match_id = m->id;
                rs.match_date = m->date;
                rs.venue = m->venue.empty() ? "Local Ground" : m->venue;
                rs.opponent_team_id = opponent_team_id;
                rs.opponent_name =
                    (opponent_team && !opponent_team->name.empty()) ? opponent_team->name
                                                                     : "Opponent";
                rs.opponent_short =
                    (opponent_team && !opponent_team->short_name.empty())
                        ? opponent_team->short_name
                        : "OPP";
                rs.overs_formatted = overs_formatted;
                rs.maidens = bw_stat->maidens;
                rs.runs_conceded = bw_stat->runs_conceded;
                rs.wickets = bw_stat->wickets;
                rs.economy = bw_stat->economy;
                rs.result = match_result;
                recent_spells.push_back(rs);
            }

            // 3. Fielding (credited on the dismissed batter's row)
            for (const auto &b : sc.batters) {
                if (!b.is_out || !b.fielder_ids.has_value()) continue;
                bool involved = false;
                for (const auto &f : *b.fielder_ids)
                    if (f == player_id) involved = true;
                if (!involved) continue;
                if (b.wicket_type == WicketType::RunOut) {
                    run_outs++;
                    match_fielding.run_outs++;
                } else if (b.wicket_type == WicketType::Stumped) {
                    stumpings++;
                    match_fielding.stumpings++;
                } else {
                    catches++;
                    match_fielding.catches++;
                }
            }
        }

        PlayerMatchLogItem log;
        log.match_id = m->id;
        log.match_date = m->date;
        log.venue = m->venue.empty() ? "Local Ground" : m->venue;
        log.team_id = player_team_id;
        log.team_name = (player_team && !player_team->name.empty()) ? player_team->name
                                                                    : "My Team";
        log.team_short =
            (player_team && !player_team->short_name.empty()) ? player_team->short_name : "TM";
        log.opponent_id = opponent_team_id;
        log.opponent_name =
            (opponent_team && !opponent_team->name.empty()) ? opponent_team->name : "Opponent";
        log.opponent_short =
            (opponent_team && !opponent_team->short_name.empty()) ? opponent_team->short_name
                                                                  : "OPP";
        log.opponent_color = opponent_team ? opponent_team->color : "#5B5F66";
        log.result = match_result;
        log.result_text = m->result_text.value_or("Match Completed");
        log.is_player_of_the_match = is_potm;
        log.mvp_points = player_mvp;
        log.batting = match_batting;
        log.bowling = match_bowling;
        if (match_fielding.catches > 0 || match_fielding.stumpings > 0 ||
            match_fielding.run_outs > 0)
            log.fielding = match_fielding;
        match_logs.push_back(log);
    }

    // Batting derived stats
    int64_t outs = batting_innings - not_outs;
    double batting_average =
        outs > 0 ? js_to_fixed_num((double)runs / (double)outs, 1) : (double)runs;
    double batting_strike_rate =
        balls_faced > 0 ? js_to_fixed_num(((double)runs / (double)balls_faced) * 100.0, 1) : 0.0;
    int64_t boundary_runs = 4 * fours + 6 * sixes;
    double boundary_runs_pct =
        runs > 0 ? js_to_fixed_num(((double)boundary_runs / (double)runs) * 100.0, 1) : 0.0;
    int64_t total_boundaries = fours + sixes;
    double balls_per_boundary =
        total_boundaries > 0
            ? js_to_fixed_num((double)balls_faced / (double)total_boundaries, 1)
            : 0.0;

    // Bowling derived stats
    double total_overs_fraction = (double)legal_balls_bowled / 6.0;
    std::string overs_bowled_formatted = std::to_string(legal_balls_bowled / 6) + "." +
                                         std::to_string(legal_balls_bowled % 6);
    double bowling_average =
        wickets > 0 ? js_to_fixed_num((double)runs_conceded / (double)wickets, 1) : 0.0;
    double bowling_economy =
        total_overs_fraction > 0.0
            ? js_to_fixed_num((double)runs_conceded / total_overs_fraction, 2)
            : 0.0;
    double bowling_strike_rate =
        wickets > 0 ? js_to_fixed_num((double)legal_balls_bowled / (double)wickets, 1) : 0.0;
    double dot_ball_pct =
        legal_balls_bowled > 0
            ? js_to_fixed_num(((double)dot_balls / (double)legal_balls_bowled) * 100.0, 1)
            : 0.0;

    if (best_bowling.wickets == 0 && best_bowling.runs == 999) best_bowling.runs = 0;

    // Milestones
    int64_t next_batting_target;
    if (runs < 50) next_batting_target = 50;
    else if (runs < 100) next_batting_target = 100;
    else if (runs < 250) next_batting_target = 250;
    else next_batting_target =
             (int64_t)std::ceil((double)(runs + 1) / 250.0) * 250;
    int64_t runs_needed = std::max<int64_t>(0, next_batting_target - runs);
    double avg_runs_per_match =
        batting_innings > 0 ? (double)runs / (double)batting_innings : 15.0;
    int64_t projected_batting_matches =
        avg_runs_per_match > 0.0 ? (int64_t)std::ceil((double)runs_needed / avg_runs_per_match)
                                 : 1;

    int64_t next_bowling_target;
    if (wickets < 5) next_bowling_target = 5;
    else if (wickets < 10) next_bowling_target = 10;
    else if (wickets < 25) next_bowling_target = 25;
    else next_bowling_target = (int64_t)std::ceil((double)(wickets + 1) / 25.0) * 25;
    int64_t wickets_needed = std::max<int64_t>(0, next_bowling_target - wickets);
    double avg_wickets_per_match =
        bowling_innings > 0 ? (double)wickets / (double)bowling_innings : 1.0;
    int64_t projected_bowling_matches =
        avg_wickets_per_match > 0.0
            ? (int64_t)std::ceil((double)wickets_needed / avg_wickets_per_match)
            : 1;

    double win_percentage =
        matches_count > 0
            ? js_to_fixed_num(((double)matches_won / (double)matches_count) * 100.0, 1)
            : 0.0;

    // Newest first (reverse of chronological)
    std::reverse(recent_innings.begin(), recent_innings.end());
    std::reverse(recent_spells.begin(), recent_spells.end());
    std::reverse(match_logs.begin(), match_logs.end());

    DetailedPlayerProfileStats st;
    st.player = *player;
    st.teams = std::move(teams);
    st.matches_count = matches_count;
    st.matches_won = matches_won;
    st.win_percentage = win_percentage;
    st.potm_count = potm_count;
    st.total_mvp_points = batting_mvp_points + bowling_mvp_points + fielding_mvp_points;
    st.batting_mvp_points = batting_mvp_points;
    st.bowling_mvp_points = bowling_mvp_points;
    st.fielding_mvp_points = fielding_mvp_points;
    st.batting_innings = batting_innings;
    st.not_outs = not_outs;
    st.runs = runs;
    st.balls_faced = balls_faced;
    st.highest_score = highest_score;
    st.highest_score_not_out = highest_score_not_out;
    st.batting_average = batting_average;
    st.batting_strike_rate = batting_strike_rate;
    st.fours = fours;
    st.sixes = sixes;
    st.boundary_runs = boundary_runs;
    st.boundary_runs_pct = boundary_runs_pct;
    st.balls_per_boundary = balls_per_boundary;
    st.thirties = thirties;
    st.fifties = fifties;
    st.hundreds = hundreds;
    st.ducks = ducks;
    st.recent_innings = std::move(recent_innings);
    st.bowling_innings = bowling_innings;
    st.legal_balls_bowled = legal_balls_bowled;
    st.overs_bowled_formatted = overs_bowled_formatted;
    st.maidens = maidens;
    st.runs_conceded = runs_conceded;
    st.wickets = wickets;
    st.bowling_average = bowling_average;
    st.bowling_economy = bowling_economy;
    st.bowling_strike_rate = bowling_strike_rate;
    st.best_bowling = best_bowling;
    st.three_wickets = three_wickets;
    st.five_wickets = five_wickets;
    st.dot_balls = dot_balls;
    st.dot_ball_pct = dot_ball_pct;
    st.wides_conceded = wides_conceded;
    st.no_balls_conceded = no_balls_conceded;
    st.recent_spells = std::move(recent_spells);
    st.catches = catches;
    st.stumpings = stumpings;
    st.run_outs = run_outs;
    st.total_fielding_dismissals = catches + stumpings + run_outs;
    st.match_logs = std::move(match_logs);
    st.next_batting_milestone = MilestoneProjection{next_batting_target, runs_needed,
                                                    projected_batting_matches};
    st.next_bowling_milestone =
        BowlingMilestoneProjection{next_bowling_target, wickets_needed,
                                   projected_bowling_matches};
    return st;
}

} // namespace gscpp
