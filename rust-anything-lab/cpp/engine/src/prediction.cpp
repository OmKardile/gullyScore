// gscpp prediction engine — port of rust/engine/src/prediction.rs.
// 100% offline, deterministic statistical modeling; the Monte Carlo
// simulator uses the seeded xorshift PRNG (documented deviation from
// Math.random(), identical distribution logic).
#include "js_helpers.h"
#include "domain.h"
#include "scoring.h"

namespace gscpp {

// From prediction.rs (wire structs live in domain.h; the requirement struct
// is prediction-local).
struct BattingFirstEquation {
    int64_t assumed_team_score{};
    int64_t max_runs_opponent_allowed{};
    int64_t margin_runs_required{};
};
struct ChasingEquation {
    int64_t target_to_chase{};
    std::string max_overs_allowed;
    int64_t max_balls_allowed{};
};
struct NrrScenarioRequirement {
    std::string team_id;
    std::string target_opponent_id;
    BattingFirstEquation batting_first_equation;
    ChasingEquation chasing_equation;
};
void to_json(json &j, const BattingFirstEquation &v) {
    j = json{{"assumedTeamScore", v.assumed_team_score},
             {"maxRunsOpponentAllowed", v.max_runs_opponent_allowed},
             {"marginRunsRequired", v.margin_runs_required}};
}
void to_json(json &j, const ChasingEquation &v) {
    j = json{{"targetToChase", v.target_to_chase},
             {"maxOversAllowed", v.max_overs_allowed},
             {"maxBallsAllowed", v.max_balls_allowed}};
}
void to_json(json &j, const NrrScenarioRequirement &v) {
    j = json{{"teamId", v.team_id},
             {"targetOpponentId", v.target_opponent_id},
             {"battingFirstEquation", v.batting_first_equation},
             {"chasingEquation", v.chasing_equation}};
}

#include <algorithm>
#include <unordered_map>


// ---------------------------------------------------------------------------
// 1. LIVE WIN PROBABILITY ENGINE
// ---------------------------------------------------------------------------

LiveWinProbability calculate_live_win_probability(
    const Match &match, const InningsScorecard &current_scorecard,
    std::optional<int64_t> first_innings_total, double head_to_head_factor) {
    int64_t current_innings_idx = match.current_innings_index;
    const MatchRules &rules = match.rules;
    int64_t total_overs = rules.overs;
    int64_t max_balls = total_overs * 6;
    int64_t balls_bowled = current_scorecard.legal_balls_count;
    int64_t balls_remaining = std::max<int64_t>(0, max_balls - balls_bowled);

    // Squad-aware wickets ceiling (short gully sides)
    int64_t batting_squad_len = (int64_t)match.team_b_player_ids.size();
    if (current_innings_idx >= 0 && (size_t)current_innings_idx < match.innings.size()) {
        const std::string &bat_id = match.innings[(size_t)current_innings_idx].batting_team_id;
        batting_squad_len = (int64_t)(bat_id == match.team_a_id ? match.team_a_player_ids.size()
                                                                 : match.team_b_player_ids.size());
    }
    int64_t total_wickets = std::max<int64_t>(
        1, std::min<int64_t>(rules.last_man_batting ? rules.players_per_side
                                                     : rules.players_per_side - 1,
                             batting_squad_len - (rules.last_man_batting ? 0 : 1)));
    int64_t wickets_lost = current_scorecard.total_wickets;
    int64_t wickets_in_hand = std::max<int64_t>(0, total_wickets - wickets_lost);

    const std::string &team_a_id = match.team_a_id;
    const std::string &team_b_id = match.team_b_id;
    std::string batting_team_id = team_a_id;
    if (current_innings_idx >= 0 && (size_t)current_innings_idx < match.innings.size()) {
        const std::string &id = match.innings[(size_t)current_innings_idx].batting_team_id;
        if (!id.empty()) batting_team_id = id;
    }
    std::string bowling_team_id = (batting_team_id == team_a_id) ? team_b_id : team_a_id;

    // ---- 1st INNINGS MODEL
    if (current_innings_idx == 0) {
        double base_rpo;
        switch (rules.ball_type) {
        case BallType::Tennis: base_rpo = 8.2; break;
        case BallType::Box: base_rpo = 7.0; break;
        default: base_rpo = 6.8; break;
        }
        double expected_par_total = base_rpo * (double)total_overs;

        // WASP-style remaining-resources curve
        double resource_weight =
            total_wickets > 0
                ? std::pow((double)wickets_in_hand / (double)total_wickets, 0.7) *
                      ((double)balls_remaining / (double)max_balls)
                : (double)balls_remaining / (double)max_balls;

        double projected_runs =
            (double)current_scorecard.total_runs +
            resource_weight * (base_rpo * ((double)balls_remaining / 6.0) * 1.15);

        double delta = projected_runs - expected_par_total;
        // Logistic: delta of 15 runs ≈ 65%
        double z = delta / ((double)total_overs * 2.2);
        double batting_win_prob = 1.0 / (1.0 + std::exp(-z));

        double team_a_prior =
            (batting_team_id == team_a_id) ? head_to_head_factor : 1.0 - head_to_head_factor;
        batting_win_prob = batting_win_prob * 0.85 + team_a_prior * 0.15;

        // Clamp 5%..95% during the 1st innings
        batting_win_prob = std::max(0.05, std::min(0.95, batting_win_prob));
        double bowling_win_prob = 1.0 - batting_win_prob;

        double team_a_prob = (batting_team_id == team_a_id) ? batting_win_prob : bowling_win_prob;
        double team_b_prob = (batting_team_id == team_b_id) ? batting_win_prob : bowling_win_prob;

        std::string fav_id = (team_a_prob >= team_b_prob) ? team_a_id : team_b_id;
        int64_t max_p = (int64_t)std::round(std::max(team_a_prob, team_b_prob) * 100.0);

        LiveWinProbability p;
        p.team_a_win_prob = (int64_t)std::round(team_a_prob * 100.0);
        p.team_b_win_prob = (int64_t)std::round(team_b_prob * 100.0);
        p.tie_prob = 0;
        p.favorite_team_id = fav_id;
        p.margin_description =
            std::to_string(max_p) + "% favored (1st Innings pace)";
        p.key_factor = ((double)wickets_in_hand > (double)total_wickets / 2.0)
                           ? std::to_string(wickets_in_hand) + " wickets in hand favors late surge"
                           : std::to_string(wickets_lost) + " wickets lost increases collapse risk";
        return p;
    }

    // ---- 2nd INNINGS CHASE MODEL
    // JS `targetRuns || fallback`: 0 is falsy.
    int64_t target;
    if (current_scorecard.target_runs.has_value() && *current_scorecard.target_runs != 0)
        target = *current_scorecard.target_runs;
    else if (first_innings_total.has_value())
        target = *first_innings_total + 1;
    else
        target = 1;
    int64_t runs_remaining = std::max<int64_t>(0, target - current_scorecard.total_runs);

    if (current_scorecard.total_runs >= target) {
        bool is_bat_team_a = batting_team_id == team_a_id;
        LiveWinProbability p;
        p.team_a_win_prob = is_bat_team_a ? 100 : 0;
        p.team_b_win_prob = is_bat_team_a ? 0 : 100;
        p.tie_prob = 0;
        p.favorite_team_id = batting_team_id;
        p.margin_description = "Target reached";
        p.key_factor = "Chase successfully completed";
        return p;
    }

    if (wickets_in_hand <= 0 || balls_remaining <= 0) {
        if (current_scorecard.total_runs == target - 1) {
            LiveWinProbability p;
            p.team_a_win_prob = 50;
            p.team_b_win_prob = 50;
            p.tie_prob = 100;
            p.favorite_team_id = "tie";
            p.margin_description = "Scores Level";
            p.key_factor = "Match tied";
            return p;
        }
        bool is_bowl_team_a = bowling_team_id == team_a_id;
        LiveWinProbability p;
        p.team_a_win_prob = is_bowl_team_a ? 100 : 0;
        p.team_b_win_prob = is_bowl_team_a ? 0 : 100;
        p.tie_prob = 0;
        p.favorite_team_id = bowling_team_id;
        p.margin_description = "Target defended";
        p.key_factor =
            wickets_in_hand <= 0 ? "All out" : "Overs exhausted";
        return p;
    }

    double rrr = (double)runs_remaining / ((double)balls_remaining / 6.0);

    double wicket_factor =
        total_wickets > 0 ? std::pow((double)wickets_in_hand / (double)total_wickets, 0.85) : 0.5;

    double runs_per_ball = (double)runs_remaining / (double)balls_remaining;

    double difficulty = (runs_per_ball - 1.2) * 2.4 - (wicket_factor - 0.5) * 2.8;
    double chase_win_prob = 1.0 / (1.0 + std::exp(difficulty));

    double tie_probability = 0.0;
    if (balls_remaining <= 6 && runs_remaining <= 8) {
        tie_probability = 0.08;
        chase_win_prob *= 0.92;
    }

    double defend_win_prob = std::max(0.0, 1.0 - chase_win_prob - tie_probability);

    double team_a_prob = (batting_team_id == team_a_id) ? chase_win_prob : defend_win_prob;
    double team_b_prob = (batting_team_id == team_b_id) ? chase_win_prob : defend_win_prob;

    std::string fav_id = (team_a_prob >= team_b_prob) ? team_a_id : team_b_id;
    int64_t max_pct = (int64_t)std::round(std::max(team_a_prob, team_b_prob) * 100.0);

    LiveWinProbability p;
    p.team_a_win_prob = (int64_t)std::round(team_a_prob * 100.0);
    p.team_b_win_prob = (int64_t)std::round(team_b_prob * 100.0);
    p.tie_prob = (int64_t)std::round(tie_probability * 100.0);
    p.favorite_team_id = fav_id;
    p.margin_description = std::to_string(max_pct) + "% chance · Need " +
                            std::to_string(runs_remaining) + " off " +
                            std::to_string(balls_remaining) + "b (RRR " +
                            js_to_fixed_str(rrr, 1) + ")";
    if (rrr > 11.0) {
        p.key_factor = "High required rate (" + js_to_fixed_str(rrr, 1) +
                       " rpo) puts bowling team on top";
    } else if (wickets_in_hand >= 4) {
        p.key_factor =
            std::to_string(wickets_in_hand) + " wickets in hand provides solid chasing cushion";
    } else {
        p.key_factor = "Tense finish: only " + std::to_string(wickets_in_hand) +
                       " wickets in hand remaining";
    }
    return p;
}

// ---------------------------------------------------------------------------
// 2. PROJECTED SCORE & RESOURCE MODEL
// ---------------------------------------------------------------------------

ProjectedScoreModel calculate_projected_score(int64_t current_runs,
                                               int64_t legal_balls_faced, int64_t total_overs,
                                               int64_t wickets_lost, int64_t total_wickets,
                                               const std::string &ball_type) {
    int64_t max_balls = total_overs * 6;
    int64_t balls_remaining = std::max<int64_t>(0, max_balls - legal_balls_faced);
    double overs_remaining = (double)balls_remaining / 6.0;
    int64_t wickets_in_hand = std::max<int64_t>(0, total_wickets - wickets_lost);

    double par_rpo = (ball_type == "box") ? 7.2 : (ball_type == "tennis") ? 8.4 : 6.8;
    int64_t par_score = (int64_t)std::round(par_rpo * (double)total_overs);

    double crr = legal_balls_faced > 0 ? (double)current_runs / ((double)legal_balls_faced / 6.0)
                                        : par_rpo;
    int64_t at_current_rate =
        (int64_t)std::round((double)current_runs + crr * overs_remaining);

    // Death-overs acceleration
    bool is_death_overs = (double)legal_balls_faced >= (double)max_balls * 0.7;
    bool has_wickets_reserve = (double)wickets_in_hand >= (double)total_wickets * 0.5;

    double acceleration_factor;
    if (is_death_overs && has_wickets_reserve) acceleration_factor = 1.35;
    else if (!has_wickets_reserve) acceleration_factor = 0.85;
    else acceleration_factor = 1.0;

    int64_t at_par_rate = (int64_t)std::round((double)current_runs + par_rpo * overs_remaining);

    int64_t projected_min = std::max<int64_t>(
        current_runs,
        (int64_t)std::round((double)current_runs +
                            std::max(4.5, crr * 0.75) * overs_remaining * 0.9));
    int64_t projected_median = (int64_t)std::round(
        (double)current_runs + crr * overs_remaining * acceleration_factor);
    int64_t projected_max = (int64_t)std::round(
        (double)current_runs + std::max(crr, par_rpo) * overs_remaining * 1.45);

    ProjectedScoreModel m;
    m.at_current_rate = at_current_rate;
    m.at_par_rate = at_par_rate;
    m.projected_min = projected_min;
    m.projected_median = projected_median;
    m.projected_max = projected_max;
    m.acceleration_factor = acceleration_factor;
    m.par_score = par_score;
    return m;
}

// ---------------------------------------------------------------------------
// 3. BATTER MILESTONE & INNINGS PROJECTION
// ---------------------------------------------------------------------------

BatterMilestoneProjection calculate_batter_projection(
    int64_t current_runs, int64_t balls_faced, int64_t legal_balls_remaining_in_innings,
    int64_t team_wickets_remaining) {
    double strike_rate =
        balls_faced > 0 ? ((double)current_runs / (double)balls_faced) * 100.0 : 120.0;
    double runs_per_ball = strike_rate / 100.0;

    // In partnerships a batter faces roughly half the remaining balls
    int64_t expected_balls_to_face = std::min<int64_t>(
        legal_balls_remaining_in_innings,
        (int64_t)std::round((double)legal_balls_remaining_in_innings * 0.52));

    int64_t projected_runs = (int64_t)std::round(
        (double)current_runs + (double)expected_balls_to_face * runs_per_ball);

    std::optional<int64_t> next_milestone;
    if (current_runs < 30) next_milestone = 30;
    else if (current_runs < 50) next_milestone = 50;
    else if (current_runs < 100) next_milestone = 100;

    std::optional<int64_t> estimated_balls_to_milestone;
    int64_t probability_of_milestone = 0;

    if (next_milestone.has_value()) {
        int64_t runs_needed = *next_milestone - current_runs;
        if (runs_per_ball > 0.0) {
            int64_t est = (int64_t)std::ceil((double)runs_needed / runs_per_ball);
            estimated_balls_to_milestone = est;
            if (est <= expected_balls_to_face && team_wickets_remaining >= 2) {
                double ratio = (double)expected_balls_to_face / (double)est;
                probability_of_milestone = std::min<int64_t>(
                    95, (int64_t)std::round(std::min(1.0, ratio) * 85.0));
            } else {
                probability_of_milestone = std::max<int64_t>(
                    5, (int64_t)std::round(
                           ((double)expected_balls_to_face / (double)std::max<int64_t>(est, 1)) *
                           40.0));
            }
        }
    }

    BatterMilestoneProjection b;
    b.player_id = "";
    b.current_runs = current_runs;
    b.balls_faced = balls_faced;
    b.projected_runs = projected_runs;
    b.next_milestone = next_milestone;
    b.estimated_balls_to_milestone = estimated_balls_to_milestone;
    b.probability_of_milestone = probability_of_milestone;
    return b;
}

// ---------------------------------------------------------------------------
// 4. PRE-MATCH HEAD-TO-HEAD PREDICTOR
// ---------------------------------------------------------------------------

PreMatchPrediction calculate_pre_match_prediction(const Team &team_a, const Team &team_b,
                                                   const std::vector<Match> &all_matches,
                                                   const MatchRules &rules,
                                                   std::optional<std::string> venue) {
    std::vector<const Match *> completed_matches;
    for (const auto &m : all_matches)
        if (m.status == MatchStatus::Completed) completed_matches.push_back(&m);

    std::vector<const Match *> h2h;
    for (const auto *m : completed_matches)
        if ((m->team_a_id == team_a.id && m->team_b_id == team_b.id) ||
            (m->team_a_id == team_b.id && m->team_b_id == team_a.id))
            h2h.push_back(m);

    int64_t team_a_wins = 0, team_b_wins = 0;
    for (const auto *m : h2h) {
        if (m->winner_team_id.has_value() && *m->winner_team_id == team_a.id) team_a_wins++;
        if (m->winner_team_id.has_value() && *m->winner_team_id == team_b.id) team_b_wins++;
    }

    std::vector<const Match *> team_a_matches;
    for (const auto *m : completed_matches)
        if (m->team_a_id == team_a.id || m->team_b_id == team_a.id) team_a_matches.push_back(m);
    std::vector<const Match *> team_b_matches;
    for (const auto *m : completed_matches)
        if (m->team_a_id == team_b.id || m->team_b_id == team_b.id) team_b_matches.push_back(m);

    size_t team_a_record = 0;
    for (const auto *m : team_a_matches)
        if (m->winner_team_id.has_value() && *m->winner_team_id == team_a.id) team_a_record++;
    size_t team_b_record = 0;
    for (const auto *m : team_b_matches)
        if (m->winner_team_id.has_value() && *m->winner_team_id == team_b.id) team_b_record++;

    double team_a_rate = team_a_matches.empty() ? 0.5 : (double)team_a_record / (double)team_a_matches.size();
    double team_b_rate = team_b_matches.empty() ? 0.5 : (double)team_b_record / (double)team_b_matches.size();

    // Venue toss bias
    int64_t bat_first_wins = 0, bowl_first_wins = 0;
    std::vector<const Match *> venue_matches;
    for (const auto *m : completed_matches) {
        bool match_venue = !venue.has_value() || m->venue == *venue;
        if (match_venue) venue_matches.push_back(m);
    }
    for (const auto *m : venue_matches) {
        if (m->innings.size() >= 2 && m->winner_team_id.has_value()) {
            if (*m->winner_team_id == m->innings[0].batting_team_id) bat_first_wins++;
            else bowl_first_wins++;
        }
    }

    std::string toss_advantage = "neutral";
    int64_t toss_advantage_pct = 50;
    if (bat_first_wins > bowl_first_wins && venue_matches.size() >= 3) {
        toss_advantage = "bat";
        toss_advantage_pct =
            (int64_t)std::round(((double)bat_first_wins / (double)venue_matches.size()) * 100.0);
    } else if (bowl_first_wins > bat_first_wins && venue_matches.size() >= 3) {
        toss_advantage = "bowl";
        toss_advantage_pct =
            (int64_t)std::round(((double)bowl_first_wins / (double)venue_matches.size()) * 100.0);
    }

    // H2H + recent form (both branches assign in the original; 0.5 is dead)
    double team_a_prob;
    if ((int64_t)h2h.size() >= 2) {
        double h2h_rate = (double)team_a_wins / (double)h2h.size();
        team_a_prob = h2h_rate * 0.6 + team_a_rate * 0.4;
    } else {
        double sum = team_a_rate + team_b_rate;
        team_a_prob = sum > 0.0 ? team_a_rate / sum : 0.5;
    }

    team_a_prob = std::max(0.2, std::min(0.8, team_a_prob));
    double team_b_prob = 1.0 - team_a_prob;

    double base_par_rpo = (rules.ball_type == BallType::Tennis) ? 8.5 : 7.0;
    int64_t predicted_par_score = (int64_t)std::round(base_par_rpo * (double)rules.overs);

    std::string h2h_text;
    if (!h2h.empty()) {
        h2h_text = std::to_string(h2h.size()) + " head-to-head match(es): " + team_a.short_name +
                   " (" + std::to_string(team_a_wins) + ") vs " + team_b.short_name + " (" +
                   std::to_string(team_b_wins) + ")";
    } else {
        h2h_text = "First recorded encounter between these two teams";
    }

    std::string rationale;
    if (team_a_prob > 0.55) {
        rationale = team_a.name + " enters as statistical favorite based on a " +
                    js_to_fixed_str(team_a_rate * 100.0, 0) + "% season win rate.";
    } else if (team_b_prob > 0.55) {
        rationale =
            team_b.name + " favored based on recent match momentum and squad balance.";
    } else {
        rationale = "Evenly matched contest with closely matched win records.";
    }

    PreMatchPrediction p;
    p.team_a_win_prob = (int64_t)std::round(team_a_prob * 100.0);
    p.team_b_win_prob = (int64_t)std::round(team_b_prob * 100.0);
    p.head_to_head_summary = h2h_text;
    p.predicted_par_score = predicted_par_score;
    p.toss_advantage = toss_advantage;
    p.toss_advantage_pct = toss_advantage_pct;
    p.prediction_rationale = rationale;
    return p;
}

// ---------------------------------------------------------------------------
// 5. TOURNAMENT MONTE CARLO SIMULATOR
// ---------------------------------------------------------------------------

static const uint64_t SIM_SEED = 0xC0FFEE;

std::vector<TournamentSimulationResult> simulate_tournament_outcomes(
    const Tournament &tournament, const std::vector<FixtureLite> &fixtures,
    const std::vector<Match> & /*completed_matches*/,
    const std::vector<PointsTableRow> &current_points_table, int64_t iterations) {
    const auto &team_ids = tournament.team_ids;
    std::vector<const FixtureLite *> pending_fixtures;
    for (const auto &f : fixtures)
        if (f.status == "pending" || !f.match_id.has_value()) pending_fixtures.push_back(&f);

    // Tournament already completed — the deterministic branch
    if (pending_fixtures.empty()) {
        std::vector<TournamentSimulationResult> out;
        for (size_t idx = 0; idx < current_points_table.size(); idx++) {
            const auto &row = current_points_table[idx];
            TournamentSimulationResult r;
            r.team_id = row.team_id;
            r.champion_probability = idx == 0 ? 100 : 0;
            r.top_two_probability = idx < 2 ? 100 : 0;
            r.projected_average_points = (double)row.points;
            r.projected_rank = (int64_t)idx + 1;
            out.push_back(r);
        }
        return out;
    }

    // Baseline team strengths from current points & NRR
    std::unordered_map<std::string, double> team_strength;
    for (const auto &t_id : team_ids) {
        const PointsTableRow *row = nullptr;
        for (const auto &r : current_points_table)
            if (r.team_id == t_id) { row = &r; break; }
        double win_rate = 0.5;
        if (row && row->played > 0)
            win_rate = ((double)row->won + (double)row->tied * 0.5) / (double)row->played;
        double nrr_boost = row ? std::max(-1.5, std::min(1.5, row->nrr)) * 0.15 : 0.0;
        team_strength[t_id] = std::max(0.2, std::min(0.8, win_rate + nrr_boost));
    }

    std::unordered_map<std::string, int64_t> champion_count;
    std::unordered_map<std::string, int64_t> top_two_count;
    std::unordered_map<std::string, double> total_simulated_points;
    for (const auto &t_id : team_ids) {
        champion_count[t_id] = 0;
        top_two_count[t_id] = 0;
        total_simulated_points[t_id] = 0.0;
    }

    SeededRng rng(SIM_SEED);
    for (int64_t it = 0; it < std::max<int64_t>(0, iterations); it++) {
        std::unordered_map<std::string, int64_t> sim_points;
        std::unordered_map<std::string, double> sim_nrr;
        for (const auto &t_id : team_ids) {
            const PointsTableRow *row = nullptr;
            for (const auto &r : current_points_table)
                if (r.team_id == t_id) { row = &r; break; }
            sim_points[t_id] = row ? row->points : 0;
            sim_nrr[t_id] = row ? row->nrr : 0.0;
        }

        for (const auto *fix : pending_fixtures) {
            double s_a = 0.5, s_b = 0.5;
            if (team_strength.count(fix->team_a_id)) s_a = team_strength[fix->team_a_id];
            if (team_strength.count(fix->team_b_id)) s_b = team_strength[fix->team_b_id];
            double prob_a = s_a / (s_a + s_b);

            double roll = rng.next_f64();
            if (roll < prob_a) {
                sim_points[fix->team_a_id] += tournament.win_points;
                sim_nrr[fix->team_a_id] += 0.35;
                sim_nrr[fix->team_b_id] -= 0.35;
            } else if (roll < prob_a + 0.05) {
                sim_points[fix->team_a_id] += tournament.tie_points;
                sim_points[fix->team_b_id] += tournament.tie_points;
            } else {
                sim_points[fix->team_b_id] += tournament.win_points;
                sim_nrr[fix->team_b_id] += 0.35;
                sim_nrr[fix->team_a_id] -= 0.35;
            }
        }

        // Rank this iteration (points desc, NRR desc; stable like JS sort)
        std::vector<std::string> ranked = team_ids;
        std::stable_sort(ranked.begin(), ranked.end(),
                         [&](const std::string &a, const std::string &b) {
                             if (sim_points[b] != sim_points[a]) return sim_points[b] < sim_points[a] ? false : true;
                             return sim_nrr[b] < sim_nrr[a] ? false : true;
                         });

        if (!ranked.empty()) {
            champion_count[ranked[0]]++;
            top_two_count[ranked[0]]++;
        }
        if (ranked.size() > 1) top_two_count[ranked[1]]++;

        for (const auto &t_id : team_ids)
            total_simulated_points[t_id] += (double)sim_points[t_id];
    }

    std::vector<TournamentSimulationResult> results;
    for (const auto &t_id : team_ids) {
        TournamentSimulationResult r;
        r.team_id = t_id;
        r.champion_probability =
            (int64_t)std::round(((double)champion_count[t_id] / (double)iterations) * 100.0);
        r.top_two_probability =
            (int64_t)std::round(((double)top_two_count[t_id] / (double)iterations) * 100.0);
        r.projected_average_points =
            js_to_fixed_num(total_simulated_points[t_id] / (double)iterations, 1);
        r.projected_rank = 0;
        results.push_back(r);
    }
    std::stable_sort(results.begin(), results.end(),
                     [](const TournamentSimulationResult &a, const TournamentSimulationResult &b) {
                         return a.champion_probability > b.champion_probability;
                     });
    for (size_t i = 0; i < results.size(); i++) results[i].projected_rank = (int64_t)i + 1;
    return results;
}

// ---------------------------------------------------------------------------
// 6. NRR "WHAT DO WE NEED?" SCENARIO SOLVER
// ---------------------------------------------------------------------------

NrrScenarioRequirement calculate_nrr_scenario(
    const std::string &team_a_id, const std::string &team_b_id,
    const std::string &target_team_id, const std::vector<PointsTableRow> &points_table,
    const MatchRules &match_rules) {
    const PointsTableRow *team_row = nullptr;
    const PointsTableRow *target_row = nullptr;
    for (const auto &r : points_table) {
        if (r.team_id == team_a_id) team_row = &r;
        if (r.team_id == target_team_id) target_row = &r;
    }

    int64_t overs = match_rules.overs;
    int64_t assumed_team_score = (int64_t)std::round((double)overs * 8.5);

    // Team has not played, or target is the same/missing
    if (!team_row || !target_row) {
        NrrScenarioRequirement req;
        req.team_id = team_a_id;
        req.target_opponent_id = team_b_id;
        req.batting_first_equation.assumed_team_score = assumed_team_score;
        req.batting_first_equation.max_runs_opponent_allowed =
            (int64_t)std::round((double)assumed_team_score * 0.75);
        req.batting_first_equation.margin_runs_required =
            (int64_t)std::round((double)assumed_team_score * 0.25);
        req.chasing_equation.target_to_chase = 75;
        req.chasing_equation.max_overs_allowed = js_to_fixed_str((double)overs * 0.75, 1);
        req.chasing_equation.max_balls_allowed =
            (int64_t)std::round((double)overs * 6.0 * 0.75);
        return req;
    }

    double target_nrr = target_row->nrr;
    int64_t current_runs_scored = team_row->runs_scored;
    double current_overs_faced = team_row->overs_faced;
    int64_t current_runs_conceded = team_row->runs_conceded;
    double current_overs_bowled = team_row->overs_bowled;

    // SCENARIO 1: Batting first
    int64_t new_runs_scored = current_runs_scored + assumed_team_score;
    double new_overs_faced = current_overs_faced + (double)overs;
    double for_rate = (double)new_runs_scored / new_overs_faced;

    double required_against_rate = for_rate - (target_nrr + 0.005);
    int64_t max_conceded_allowed = std::max<int64_t>(
        0, (int64_t)std::floor(required_against_rate * (current_overs_bowled + (double)overs) -
                                (double)current_runs_conceded));
    int64_t margin_required = std::max<int64_t>(1, assumed_team_score - max_conceded_allowed);

    // SCENARIO 2: Chasing
    int64_t target_to_chase = assumed_team_score + 1;
    int64_t new_conceded = current_runs_conceded + assumed_team_score;
    double new_bowled = current_overs_bowled + (double)overs;
    double against_rate = (double)new_conceded / new_bowled;

    double required_for_rate = target_nrr + against_rate + 0.005;
    double max_overs_faced_total =
        (double)(current_runs_scored + target_to_chase) / required_for_rate;
    double max_overs_allowed_decimal =
        std::max(1.0, std::min((double)overs, max_overs_faced_total - current_overs_faced));

    int64_t max_balls_allowed =
        std::min<int64_t>(overs * 6, std::max<int64_t>(6, (int64_t)std::floor(max_overs_allowed_decimal * 6.0)));
    std::string max_overs_string =
        std::to_string(max_balls_allowed / 6) + "." + std::to_string(max_balls_allowed % 6);

    NrrScenarioRequirement req;
    req.team_id = team_a_id;
    req.target_opponent_id = team_b_id;
    req.batting_first_equation.assumed_team_score = assumed_team_score;
    req.batting_first_equation.max_runs_opponent_allowed =
        std::min<int64_t>(assumed_team_score - 1, max_conceded_allowed);
    req.batting_first_equation.margin_runs_required = margin_required;
    req.chasing_equation.target_to_chase = target_to_chase;
    req.chasing_equation.max_overs_allowed = max_overs_string;
    req.chasing_equation.max_balls_allowed = max_balls_allowed;
    return req;
}

double overs_fraction(int64_t legal_balls) { return balls_to_overs_fraction(legal_balls); }

} // namespace gscpp
