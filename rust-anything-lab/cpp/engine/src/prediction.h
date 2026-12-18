// gscpp prediction engine — public header.
#pragma once
#include "domain.h"
#include "scoring.h"

namespace gscpp {

LiveWinProbability calculate_live_win_probability(const Match &match,
                                                  const InningsScorecard &current_scorecard,
                                                  std::optional<int64_t> first_innings_total,
                                                  double head_to_head_factor);
ProjectedScoreModel calculate_projected_score(int64_t current_runs,
                                               int64_t legal_balls_faced, int64_t total_overs,
                                               int64_t wickets_lost, int64_t total_wickets,
                                               const std::string &ball_type);
BatterMilestoneProjection calculate_batter_projection(int64_t current_runs,
                                                       int64_t balls_faced,
                                                       int64_t legal_balls_remaining_in_innings,
                                                       int64_t team_wickets_remaining);
PreMatchPrediction calculate_pre_match_prediction(const Team &team_a, const Team &team_b,
                                                   const std::vector<Match> &all_matches,
                                                   const MatchRules &rules,
                                                   std::optional<std::string> venue);
std::vector<TournamentSimulationResult> simulate_tournament_outcomes(
    const Tournament &tournament, const std::vector<FixtureLite> &fixtures,
    const std::vector<Match> &completed_matches,
    const std::vector<PointsTableRow> &current_points_table, int64_t iterations);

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
NrrScenarioRequirement calculate_nrr_scenario(const std::string &team_a_id,
                                              const std::string &team_b_id,
                                              const std::string &target_team_id,
                                              const std::vector<PointsTableRow> &points_table,
                                              const MatchRules &match_rules);
void to_json(json &j, const BattingFirstEquation &v);
void to_json(json &j, const ChasingEquation &v);
void to_json(json &j, const NrrScenarioRequirement &v);

double overs_fraction(int64_t legal_balls);

} // namespace gscpp
