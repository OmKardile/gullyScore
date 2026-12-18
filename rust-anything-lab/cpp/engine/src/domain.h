// gscpp engine — domain types + JSON wire (de)serialization.
//
// Port of rust/engine/src/scoring.rs domain types. Wire format is camelCase
// JSON identical to the TypeScript/Rust engines, so cases.jsonl replays
// byte-for-byte the same way.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace gscpp {

using json = nlohmann::ordered_json;

// ---------------------------------------------------------------------------
// Enums (snake_case wire names)
// ---------------------------------------------------------------------------

enum class BallType { Tennis, Leather, Box };
enum class ExtraType { None, Wide, NoBall, Bye, LegBye, Penalty };
enum class WicketType {
    Bowled, Caught, CaughtBowled, CaughtBehind, Lbw, RunOut, Stumped,
    HitWicket, HitBallTwice, ObstructingField, HandledBall, TimedOut,
    RetiredOut, RetiredHurt,
};
enum class DismissedEnd { Striker, NonStriker };
enum class PlayerRole { Batsman, Bowler, AllRounder, WicketKeeper };
enum class BattingHand { Right, Left };
enum class BowlingStyle { Rf, Rm, SpinOff, SpinLeg, Lf, Lm, Sla, Other };
enum class MatchStatus { Setup, Live, Completed, Abandoned };

const char *ball_type_name(BallType t);
const char *extra_type_name(ExtraType t);
const char *wicket_type_name(WicketType t);
BallType ball_type_from_str(const std::string &s);
ExtraType extra_type_from_str(const std::string &s);
WicketType wicket_type_from_str(const std::string &s);

// ---------------------------------------------------------------------------
// Domain structs (camelCase wire)
// ---------------------------------------------------------------------------

struct DismissalInfo {
    WicketType wicket_type{};
    std::string dismissed_player_id;
    DismissedEnd dismissed_end{};
    std::vector<std::string> fielder_ids;
    int64_t runs_completed{};
};

struct BallEvent {
    std::string striker_id;
    std::string non_striker_id;
    std::string bowler_id;
    int64_t runs_bat{};
    ExtraType extra_type{};
    int64_t extra_runs{};
    bool is_legal{};
    std::optional<DismissalInfo> wicket;
};

struct MatchRules {
    int64_t overs{};
    int64_t players_per_side{};
    BallType ball_type{};
    int64_t wide_run_value{};
    int64_t no_ball_run_value{};
    bool free_hit_on_no_ball{};
    bool last_man_batting{};
    int64_t max_overs_per_bowler{};
    bool no_consecutive_overs{};
    bool super_over_on_tie{};
    bool track_shot_direction{};
};

struct Player {
    std::string id;
    std::string name;
    std::optional<std::string> nickname;
    PlayerRole role{};
    BattingHand batting_hand{};
    BowlingStyle bowling_style{};
    std::optional<std::string> photo_uri;
    bool is_archived{};
    int64_t created_at{};
    std::optional<int64_t> updated_at;
};

struct LiveCreaseState {
    std::string striker_id, non_striker_id, bowler_id;
    bool pending_batter{};
};

struct ExtrasBreakdown {
    int64_t wides{}, no_balls{}, byes{}, leg_byes{}, penalties{}, total{};
};

struct BatterInningsStat {
    std::string player_id;
    int64_t runs{}, balls_faced{}, fours{}, sixes{};
    double strike_rate{};
    bool is_out{};
    std::optional<std::string> dismissal_text;
    std::optional<std::string> dismissed_by_bowler_id;
    std::optional<std::vector<std::string>> fielder_ids;
    std::optional<WicketType> wicket_type;
    int64_t batting_order{};
};

struct BowlerInningsStat {
    double overs{}; // decimal overs, e.g. 3.4
    int64_t legal_balls{}, maidens{}, runs_conceded{}, wickets{};
    double economy{};
    int64_t wides{}, no_balls{}, dots{};
    std::string player_id;
};

struct FallOfWicket {
    int64_t wicket_number{}, score{};
    std::string overs;
    std::string player_id;
    int64_t partnership_runs{};
};

struct Partnership {
    int64_t wicket_number{};
    std::string player1_id;
    int64_t player1_runs{}, player1_balls{};
    std::string player2_id;
    int64_t player2_runs{}, player2_balls{};
    int64_t total_runs{}, total_balls{};
};

struct OverSummary {
    int64_t over_number{};
    std::string bowler_id;
    int64_t runs{}, wickets{};
    std::vector<BallEvent> balls;
    int64_t cumulative_score{}, cumulative_wickets{};
};

struct InningsScorecard {
    int64_t innings_index{};
    std::string batting_team_id, bowling_team_id;
    int64_t total_runs{}, total_wickets{}, legal_balls_count{};
    std::string overs_formatted;
    double run_rate{};
    ExtrasBreakdown extras;
    std::vector<BatterInningsStat> batters;
    std::vector<BowlerInningsStat> bowlers;
    std::vector<FallOfWicket> fall_of_wickets;
    std::vector<Partnership> partnerships;
    std::vector<OverSummary> over_summaries;
    std::vector<std::string> did_not_bat_player_ids;
    std::string current_striker_id, current_non_striker_id, current_bowler_id;
    bool is_completed{};
    std::optional<std::string> completion_reason;
    std::optional<int64_t> target_runs;
    std::optional<bool> is_super_over;
};

struct MvpPoints {
    int64_t total{}, bat{}, bowl{}, field{};
};

struct PointsTableRow {
    std::string team_id;
    int64_t played{}, won{}, lost{}, tied{}, no_result{}, points{};
    double nrr{};
    int64_t runs_scored{}, runs_conceded{};
    double overs_faced{}, overs_bowled{};
};

struct TournamentMatchInnings {
    std::string batting_team_id, bowling_team_id;
    std::vector<BallEvent> ball_events;
};

struct TournamentMatchSummary {
    MatchRules rules;
    std::string status;
    std::optional<std::string> winner_team_id;
    std::optional<std::string> result_text;
    std::optional<std::string> team_a_id;
    std::optional<std::vector<std::string>> team_a_player_ids;
    std::optional<std::vector<std::string>> team_b_player_ids;
    std::vector<TournamentMatchInnings> innings;
};

struct RoundRobinFixture {
    std::string id, tournament_id, round_name, team_a_id, team_b_id, status;
};

struct CommentaryBall {
    int64_t runs_bat{};
    std::string extra_type;
    int64_t extra_runs{};
    bool is_legal{};
    std::optional<DismissalInfo> wicket;
    std::optional<std::string> shot_direction;
};

// stats.rs types -------------------------------------------------------------

struct Team {
    std::string id, name, short_name, color, monogram;
    std::optional<std::string> captain_id;
    std::vector<std::string> player_ids;
    std::optional<bool> is_archived;
    int64_t created_at{};
    std::optional<int64_t> updated_at;
};

struct MatchInnings {
    std::string batting_team_id, bowling_team_id;
    std::optional<int64_t> target_runs;
    std::optional<bool> is_super_over;
    std::vector<BallEvent> ball_events;
};

struct Match {
    std::string id, team_a_id, team_b_id;
    std::vector<std::string> team_a_player_ids, team_b_player_ids;
    std::string date, venue;
    MatchRules rules;
    MatchStatus status{};
    int64_t current_innings_index{};
    std::vector<MatchInnings> innings;
    std::optional<std::string> result_text;
    std::optional<std::string> winner_team_id;
    std::optional<std::string> player_of_the_match_id;
    int64_t updated_at{};
};

// prediction.rs output types --------------------------------------------------

struct LiveWinProbability {
    int64_t team_a_win_prob{}, team_b_win_prob{}, tie_prob{};
    std::string favorite_team_id, margin_description, key_factor;
};

struct ProjectedScoreModel {
    int64_t at_current_rate{}, at_par_rate{}, projected_min{},
        projected_median{}, projected_max{};
    double acceleration_factor{};
    int64_t par_score{};
};

struct BatterMilestoneProjection {
    std::string player_id;
    int64_t current_runs{}, balls_faced{}, projected_runs{};
    std::optional<int64_t> next_milestone;
    std::optional<int64_t> estimated_balls_to_milestone;
    int64_t probability_of_milestone{};
};

struct PreMatchPrediction {
    int64_t team_a_win_prob{}, team_b_win_prob{};
    std::string head_to_head_summary;
    int64_t predicted_par_score{};
    std::string toss_advantage;
    int64_t toss_advantage_pct{};
    std::string prediction_rationale;
};

struct TournamentSimulationResult {
    std::string team_id;
    int64_t champion_probability{}, top_two_probability{}, projected_rank{};
    double projected_average_points{};
};

struct Tournament {
    std::string id, name;
    std::vector<std::string> team_ids;
    int64_t win_points{}, tie_points{};
    std::optional<int64_t> nr_points;
};

struct FixtureLite {
    std::string status;
    std::optional<std::string> match_id;
    std::string team_a_id, team_b_id;
};

// stats.rs output types ------------------------------------------------------

struct PlayerRecentInnings {
    std::string match_id, match_date, venue, opponent_team_id, opponent_name,
        opponent_short;
    int64_t runs{}, balls_faced{}, fours{}, sixes{};
    double strike_rate{};
    bool is_out{};
    std::optional<std::string> dismissal_text;
    std::string result, result_text;
};

struct PlayerRecentSpell {
    std::string match_id, match_date, venue, opponent_team_id, opponent_name,
        opponent_short, overs_formatted;
    int64_t maidens{}, runs_conceded{}, wickets{};
    double economy{};
    std::string result;
};

struct MatchLogBatting {
    int64_t runs{}, balls{}, fours{}, sixes{};
    double strike_rate{};
    bool is_out{};
    std::optional<std::string> dismissal_text;
};

struct MatchLogBowling {
    std::string overs_formatted;
    int64_t maidens{}, runs{}, wickets{}, dots{};
    double economy{};
};

struct MatchLogFielding {
    int64_t catches{}, stumpings{}, run_outs{};
};

struct PlayerMatchLogItem {
    std::string match_id, match_date, venue, team_id, team_name, team_short,
        opponent_id, opponent_name, opponent_short, opponent_color, result,
        result_text;
    bool is_player_of_the_match{};
    MvpPoints mvp_points;
    std::optional<MatchLogBatting> batting;
    std::optional<MatchLogBowling> bowling;
    std::optional<MatchLogFielding> fielding;
};

struct BestBowling {
    int64_t wickets{}, runs{};
};

struct MilestoneProjection {
    int64_t target{}, runs_needed{}, projected_matches{};
};

struct BowlingMilestoneProjection {
    int64_t target{}, wickets_needed{}, projected_matches{};
};

struct DetailedPlayerProfileStats {
    Player player;
    std::vector<Team> teams;
    int64_t matches_count{}, matches_won{};
    double win_percentage{};
    int64_t potm_count{}, total_mvp_points{}, batting_mvp_points{},
        bowling_mvp_points{}, fielding_mvp_points{};

    int64_t batting_innings{}, not_outs{}, runs{}, balls_faced{},
        highest_score{};
    bool highest_score_not_out{};
    double batting_average{}, batting_strike_rate{};
    int64_t fours{}, sixes{}, boundary_runs{}, thirties{}, fifties{},
        hundreds{}, ducks{};
    double boundary_runs_pct{}, balls_per_boundary{};
    std::vector<PlayerRecentInnings> recent_innings;

    int64_t bowling_innings{}, legal_balls_bowled{}, maidens{},
        runs_conceded{}, wickets{};
    std::string overs_bowled_formatted;
    double bowling_average{}, bowling_economy{}, bowling_strike_rate{};
    BestBowling best_bowling;
    int64_t three_wickets{}, five_wickets{}, dot_balls{}, wides_conceded{},
        no_balls_conceded{};
    double dot_ball_pct{};
    std::vector<PlayerRecentSpell> recent_spells;

    int64_t catches{}, stumpings{}, run_outs{}, total_fielding_dismissals{};

    std::vector<PlayerMatchLogItem> match_logs;

    MilestoneProjection next_batting_milestone;
    BowlingMilestoneProjection next_bowling_milestone;
};

// ---------------------------------------------------------------------------
// JSON wire: to_json / from_json
// ---------------------------------------------------------------------------

void to_json(json &j, const BallType &t);
void from_json(const json &j, BallType &t);
void to_json(json &j, const ExtraType &t);
void from_json(const json &j, ExtraType &t);
void to_json(json &j, const WicketType &t);
void from_json(const json &j, WicketType &t);
void to_json(json &j, const DismissedEnd &t);
void from_json(const json &j, DismissedEnd &t);
void to_json(json &j, const PlayerRole &t);
void from_json(const json &j, PlayerRole &t);
void to_json(json &j, const BattingHand &t);
void from_json(const json &j, BattingHand &t);
void to_json(json &j, const BowlingStyle &t);
void from_json(const json &j, BowlingStyle &t);
void to_json(json &j, const MatchStatus &t);
void from_json(const json &j, MatchStatus &t);

void to_json(json &j, const DismissalInfo &v);
void from_json(const json &j, DismissalInfo &v);
void to_json(json &j, const BallEvent &v);
void from_json(const json &j, BallEvent &v);
void to_json(json &j, const MatchRules &v);
void from_json(const json &j, MatchRules &v);
void to_json(json &j, const Player &v);
void from_json(const json &j, Player &v);
void to_json(json &j, const LiveCreaseState &v);
void from_json(const json &j, LiveCreaseState &v);
void to_json(json &j, const ExtrasBreakdown &v);
void from_json(const json &j, ExtrasBreakdown &v);
void to_json(json &j, const BatterInningsStat &v);
void from_json(const json &j, BatterInningsStat &v);
void to_json(json &j, const BowlerInningsStat &v);
void from_json(const json &j, BowlerInningsStat &v);
void to_json(json &j, const FallOfWicket &v);
void from_json(const json &j, FallOfWicket &v);
void to_json(json &j, const Partnership &v);
void from_json(const json &j, Partnership &v);
void to_json(json &j, const OverSummary &v);
void from_json(const json &j, OverSummary &v);
void to_json(json &j, const InningsScorecard &v);
void from_json(const json &j, InningsScorecard &v);
void to_json(json &j, const MvpPoints &v);
void from_json(const json &j, MvpPoints &v);
void to_json(json &j, const PointsTableRow &v);
void from_json(const json &j, PointsTableRow &v);
void to_json(json &j, const TournamentMatchInnings &v);
void from_json(const json &j, TournamentMatchInnings &v);
void to_json(json &j, const TournamentMatchSummary &v);
void from_json(const json &j, TournamentMatchSummary &v);
void to_json(json &j, const RoundRobinFixture &v);
void from_json(const json &j, RoundRobinFixture &v);
void to_json(json &j, const CommentaryBall &v);
void from_json(const json &j, CommentaryBall &v);
void to_json(json &j, const Team &v);
void from_json(const json &j, Team &v);
void to_json(json &j, const MatchInnings &v);
void from_json(const json &j, MatchInnings &v);
void to_json(json &j, const Match &v);
void from_json(const json &j, Match &v);
void to_json(json &j, const LiveWinProbability &v);
void from_json(const json &j, LiveWinProbability &v);
void to_json(json &j, const ProjectedScoreModel &v);
void from_json(const json &j, ProjectedScoreModel &v);
void to_json(json &j, const BatterMilestoneProjection &v);
void from_json(const json &j, BatterMilestoneProjection &v);
void to_json(json &j, const PreMatchPrediction &v);
void from_json(const json &j, PreMatchPrediction &v);
void to_json(json &j, const TournamentSimulationResult &v);
void from_json(const json &j, TournamentSimulationResult &v);
void to_json(json &j, const Tournament &v);
void from_json(const json &j, Tournament &v);
void to_json(json &j, const FixtureLite &v);
void from_json(const json &j, FixtureLite &v);
void to_json(json &j, const PlayerRecentInnings &v);
void from_json(const json &j, PlayerRecentInnings &v);
void to_json(json &j, const PlayerRecentSpell &v);
void from_json(const json &j, PlayerRecentSpell &v);
void to_json(json &j, const MatchLogBatting &v);
void from_json(const json &j, MatchLogBatting &v);
void to_json(json &j, const MatchLogBowling &v);
void from_json(const json &j, MatchLogBowling &v);
void to_json(json &j, const MatchLogFielding &v);
void from_json(const json &j, MatchLogFielding &v);
void to_json(json &j, const PlayerMatchLogItem &v);
void from_json(const json &j, PlayerMatchLogItem &v);
void to_json(json &j, const BestBowling &v);
void from_json(const json &j, BestBowling &v);
void to_json(json &j, const MilestoneProjection &v);
void from_json(const json &j, MilestoneProjection &v);
void to_json(json &j, const BowlingMilestoneProjection &v);
void from_json(const json &j, BowlingMilestoneProjection &v);
void to_json(json &j, const DetailedPlayerProfileStats &v);
void from_json(const json &j, DetailedPlayerProfileStats &v);

} // namespace gscpp
