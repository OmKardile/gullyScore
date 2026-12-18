// JSON wire (de)serialization for the gscpp domain — camelCase, matching
// the TypeScript/Rust wire format exactly (skip_serializing_if None ↔
// nlohmann optional fields are simply absent).
#include "domain.h"

namespace gscpp {

// ---------------------------------------------------------------------------
// Enum names (snake_case wire)
// ---------------------------------------------------------------------------

const char *ball_type_name(BallType t) {
    switch (t) {
    case BallType::Tennis: return "tennis";
    case BallType::Leather: return "leather";
    case BallType::Box: return "box";
    }
    return "tennis";
}
BallType ball_type_from_str(const std::string &s) {
    if (s == "leather") return BallType::Leather;
    if (s == "box") return BallType::Box;
    return BallType::Tennis;
}
const char *extra_type_name(ExtraType t) {
    switch (t) {
    case ExtraType::None: return "none";
    case ExtraType::Wide: return "wide";
    case ExtraType::NoBall: return "no_ball";
    case ExtraType::Bye: return "bye";
    case ExtraType::LegBye: return "leg_bye";
    case ExtraType::Penalty: return "penalty";
    }
    return "none";
}
ExtraType extra_type_from_str(const std::string &s) {
    if (s == "wide") return ExtraType::Wide;
    if (s == "no_ball") return ExtraType::NoBall;
    if (s == "bye") return ExtraType::Bye;
    if (s == "leg_bye") return ExtraType::LegBye;
    if (s == "penalty") return ExtraType::Penalty;
    return ExtraType::None;
}
const char *wicket_type_name(WicketType t) {
    switch (t) {
    case WicketType::Bowled: return "bowled";
    case WicketType::Caught: return "caught";
    case WicketType::CaughtBowled: return "caught_bowled";
    case WicketType::CaughtBehind: return "caught_behind";
    case WicketType::Lbw: return "lbw";
    case WicketType::RunOut: return "run_out";
    case WicketType::Stumped: return "stumped";
    case WicketType::HitWicket: return "hit_wicket";
    case WicketType::HitBallTwice: return "hit_ball_twice";
    case WicketType::ObstructingField: return "obstructing_field";
    case WicketType::HandledBall: return "handled_ball";
    case WicketType::TimedOut: return "timed_out";
    case WicketType::RetiredOut: return "retired_out";
    case WicketType::RetiredHurt: return "retired_hurt";
    }
    return "bowled";
}
WicketType wicket_type_from_str(const std::string &s) {
    if (s == "caught") return WicketType::Caught;
    if (s == "caught_bowled") return WicketType::CaughtBowled;
    if (s == "caught_behind") return WicketType::CaughtBehind;
    if (s == "lbw") return WicketType::Lbw;
    if (s == "run_out") return WicketType::RunOut;
    if (s == "stumped") return WicketType::Stumped;
    if (s == "hit_wicket") return WicketType::HitWicket;
    if (s == "hit_ball_twice") return WicketType::HitBallTwice;
    if (s == "obstructing_field") return WicketType::ObstructingField;
    if (s == "handled_ball") return WicketType::HandledBall;
    if (s == "timed_out") return WicketType::TimedOut;
    if (s == "retired_out") return WicketType::RetiredOut;
    if (s == "retired_hurt") return WicketType::RetiredHurt;
    return WicketType::Bowled;
}
const char *dismissed_end_name(DismissedEnd t) {
    return t == DismissedEnd::Striker ? "striker" : "non_striker";
}
DismissedEnd dismissed_end_from_str(const std::string &s) {
    return s == "non_striker" ? DismissedEnd::NonStriker : DismissedEnd::Striker;
}
const char *player_role_name(PlayerRole t) {
    switch (t) {
    case PlayerRole::Batsman: return "batsman";
    case PlayerRole::Bowler: return "bowler";
    case PlayerRole::AllRounder: return "all_rounder";
    case PlayerRole::WicketKeeper: return "wicket_keeper";
    }
    return "batsman";
}
PlayerRole player_role_from_str(const std::string &s) {
    if (s == "bowler") return PlayerRole::Bowler;
    if (s == "all_rounder") return PlayerRole::AllRounder;
    if (s == "wicket_keeper") return PlayerRole::WicketKeeper;
    return PlayerRole::Batsman;
}
const char *batting_hand_name(BattingHand t) {
    return t == BattingHand::Right ? "right" : "left";
}
BattingHand batting_hand_from_str(const std::string &s) {
    return s == "left" ? BattingHand::Left : BattingHand::Right;
}
const char *bowling_style_name(BowlingStyle t) {
    switch (t) {
    case BowlingStyle::Rf: return "rf";
    case BowlingStyle::Rm: return "rm";
    case BowlingStyle::SpinOff: return "spin_off";
    case BowlingStyle::SpinLeg: return "spin_leg";
    case BowlingStyle::Lf: return "lf";
    case BowlingStyle::Lm: return "lm";
    case BowlingStyle::Sla: return "sla";
    case BowlingStyle::Other: return "other";
    }
    return "other";
}
BowlingStyle bowling_style_from_str(const std::string &s) {
    if (s == "rf") return BowlingStyle::Rf;
    if (s == "rm") return BowlingStyle::Rm;
    if (s == "spin_off") return BowlingStyle::SpinOff;
    if (s == "spin_leg") return BowlingStyle::SpinLeg;
    if (s == "lf") return BowlingStyle::Lf;
    if (s == "lm") return BowlingStyle::Lm;
    if (s == "sla") return BowlingStyle::Sla;
    return BowlingStyle::Other;
}
const char *match_status_name(MatchStatus t) {
    switch (t) {
    case MatchStatus::Setup: return "setup";
    case MatchStatus::Live: return "live";
    case MatchStatus::Completed: return "completed";
    case MatchStatus::Abandoned: return "abandoned";
    }
    return "setup";
}
MatchStatus match_status_from_str(const std::string &s) {
    if (s == "live") return MatchStatus::Live;
    if (s == "completed") return MatchStatus::Completed;
    if (s == "abandoned") return MatchStatus::Abandoned;
    return MatchStatus::Setup;
}

// ---------------------------------------------------------------------------
// Enum JSON
// ---------------------------------------------------------------------------

void to_json(json &j, const BallType &t) { j = ball_type_name(t); }
void from_json(const json &j, BallType &t) { t = ball_type_from_str(j.get<std::string>()); }
void to_json(json &j, const ExtraType &t) { j = extra_type_name(t); }
void from_json(const json &j, ExtraType &t) { t = extra_type_from_str(j.get<std::string>()); }
void to_json(json &j, const WicketType &t) { j = wicket_type_name(t); }
void from_json(const json &j, WicketType &t) { t = wicket_type_from_str(j.get<std::string>()); }
void to_json(json &j, const DismissedEnd &t) { j = dismissed_end_name(t); }
void from_json(const json &j, DismissedEnd &t) { t = dismissed_end_from_str(j.get<std::string>()); }
void to_json(json &j, const PlayerRole &t) { j = player_role_name(t); }
void from_json(const json &j, PlayerRole &t) { t = player_role_from_str(j.get<std::string>()); }
void to_json(json &j, const BattingHand &t) { j = batting_hand_name(t); }
void from_json(const json &j, BattingHand &t) { t = batting_hand_from_str(j.get<std::string>()); }
void to_json(json &j, const BowlingStyle &t) { j = bowling_style_name(t); }
void from_json(const json &j, BowlingStyle &t) { t = bowling_style_from_str(j.get<std::string>()); }
void to_json(json &j, const MatchStatus &t) { j = match_status_name(t); }
void from_json(const json &j, MatchStatus &t) { t = match_status_from_str(j.get<std::string>()); }

// ---------------------------------------------------------------------------
// Struct JSON — helpers
// ---------------------------------------------------------------------------

template <typename T>
void set_opt(json &j, const char *key, const std::optional<T> &v) {
    if (v.has_value()) j[key] = *v;
}
template <typename T>
void get_opt(const json &j, const char *key, std::optional<T> &v) {
    if (j.contains(key) && !j.at(key).is_null()) v = j.at(key).get<T>();
}

// ---------------------------------------------------------------------------
// Struct JSON
// ---------------------------------------------------------------------------

void to_json(json &j, const DismissalInfo &v) {
    j = json{{"type", v.wicket_type},
             {"dismissedPlayerId", v.dismissed_player_id},
             {"dismissedEnd", v.dismissed_end},
             {"fielderIds", v.fielder_ids},
             {"runsCompleted", v.runs_completed}};
}
void from_json(const json &j, DismissalInfo &v) {
    j.at("type").get_to(v.wicket_type);
    j.at("dismissedPlayerId").get_to(v.dismissed_player_id);
    j.at("dismissedEnd").get_to(v.dismissed_end);
    j.at("fielderIds").get_to(v.fielder_ids);
    j.at("runsCompleted").get_to(v.runs_completed);
}

void to_json(json &j, const BallEvent &v) {
    j = json{{"strikerId", v.striker_id},
             {"nonStrikerId", v.non_striker_id},
             {"bowlerId", v.bowler_id},
             {"runsBat", v.runs_bat},
             {"extraType", v.extra_type},
             {"extraRuns", v.extra_runs},
             {"isLegal", v.is_legal}};
    set_opt(j, "wicket", v.wicket);
}
void from_json(const json &j, BallEvent &v) {
    j.at("strikerId").get_to(v.striker_id);
    j.at("nonStrikerId").get_to(v.non_striker_id);
    j.at("bowlerId").get_to(v.bowler_id);
    j.at("runsBat").get_to(v.runs_bat);
    j.at("extraType").get_to(v.extra_type);
    j.at("extraRuns").get_to(v.extra_runs);
    j.at("isLegal").get_to(v.is_legal);
    get_opt(j, "wicket", v.wicket);
}

void to_json(json &j, const MatchRules &v) {
    j = json{{"overs", v.overs},
             {"playersPerSide", v.players_per_side},
             {"ballType", v.ball_type},
             {"wideRunValue", v.wide_run_value},
             {"noBallRunValue", v.no_ball_run_value},
             {"freeHitOnNoBall", v.free_hit_on_no_ball},
             {"lastManBatting", v.last_man_batting},
             {"maxOversPerBowler", v.max_overs_per_bowler},
             {"noConsecutiveOvers", v.no_consecutive_overs},
             {"superOverOnTie", v.super_over_on_tie},
             {"trackShotDirection", v.track_shot_direction}};
}
void from_json(const json &j, MatchRules &v) {
    j.at("overs").get_to(v.overs);
    j.at("playersPerSide").get_to(v.players_per_side);
    j.at("ballType").get_to(v.ball_type);
    j.at("wideRunValue").get_to(v.wide_run_value);
    j.at("noBallRunValue").get_to(v.no_ball_run_value);
    j.at("freeHitOnNoBall").get_to(v.free_hit_on_no_ball);
    j.at("lastManBatting").get_to(v.last_man_batting);
    j.at("maxOversPerBowler").get_to(v.max_overs_per_bowler);
    j.at("noConsecutiveOvers").get_to(v.no_consecutive_overs);
    j.at("superOverOnTie").get_to(v.super_over_on_tie);
    j.at("trackShotDirection").get_to(v.track_shot_direction);
}

void to_json(json &j, const Player &v) {
    j = json{{"id", v.id},
             {"name", v.name},
             {"role", v.role},
             {"battingHand", v.batting_hand},
             {"bowlingStyle", v.bowling_style},
             {"isArchived", v.is_archived},
             {"createdAt", v.created_at}};
    set_opt(j, "nickname", v.nickname);
    set_opt(j, "photoUri", v.photo_uri);
    set_opt(j, "updatedAt", v.updated_at);
}
void from_json(const json &j, Player &v) {
    j.at("id").get_to(v.id);
    j.at("name").get_to(v.name);
    j.at("role").get_to(v.role);
    j.at("battingHand").get_to(v.batting_hand);
    j.at("bowlingStyle").get_to(v.bowling_style);
    j.at("isArchived").get_to(v.is_archived);
    j.at("createdAt").get_to(v.created_at);
    get_opt(j, "nickname", v.nickname);
    get_opt(j, "photoUri", v.photo_uri);
    get_opt(j, "updatedAt", v.updated_at);
}

void to_json(json &j, const LiveCreaseState &v) {
    j = json{{"strikerId", v.striker_id},
             {"nonStrikerId", v.non_striker_id},
             {"bowlerId", v.bowler_id},
             {"pendingBatter", v.pending_batter}};
}
void from_json(const json &j, LiveCreaseState &v) {
    j.at("strikerId").get_to(v.striker_id);
    j.at("nonStrikerId").get_to(v.non_striker_id);
    j.at("bowlerId").get_to(v.bowler_id);
    j.at("pendingBatter").get_to(v.pending_batter);
}

void to_json(json &j, const ExtrasBreakdown &v) {
    j = json{{"wides", v.wides},   {"noBalls", v.no_balls}, {"byes", v.byes},
             {"legByes", v.leg_byes}, {"penalties", v.penalties}, {"total", v.total}};
}
void from_json(const json &j, ExtrasBreakdown &v) {
    j.at("wides").get_to(v.wides);
    j.at("noBalls").get_to(v.no_balls);
    j.at("byes").get_to(v.byes);
    j.at("legByes").get_to(v.leg_byes);
    j.at("penalties").get_to(v.penalties);
    j.at("total").get_to(v.total);
}

void to_json(json &j, const BatterInningsStat &v) {
    j = json{{"playerId", v.player_id},   {"runs", v.runs},
             {"ballsFaced", v.balls_faced}, {"fours", v.fours},
             {"sixes", v.sixes},           {"strikeRate", v.strike_rate},
             {"isOut", v.is_out},          {"battingOrder", v.batting_order}};
    set_opt(j, "dismissalText", v.dismissal_text);
    set_opt(j, "dismissedByBowlerId", v.dismissed_by_bowler_id);
    set_opt(j, "fielderIds", v.fielder_ids);
    set_opt(j, "wicketType", v.wicket_type);
}
void from_json(const json &j, BatterInningsStat &v) {
    j.at("playerId").get_to(v.player_id);
    j.at("runs").get_to(v.runs);
    j.at("ballsFaced").get_to(v.balls_faced);
    j.at("fours").get_to(v.fours);
    j.at("sixes").get_to(v.sixes);
    j.at("strikeRate").get_to(v.strike_rate);
    j.at("isOut").get_to(v.is_out);
    j.at("battingOrder").get_to(v.batting_order);
    get_opt(j, "dismissalText", v.dismissal_text);
    get_opt(j, "dismissedByBowlerId", v.dismissed_by_bowler_id);
    get_opt(j, "fielderIds", v.fielder_ids);
    get_opt(j, "wicketType", v.wicket_type);
}

void to_json(json &j, const BowlerInningsStat &v) {
    j = json{{"overs", v.overs},
             {"legalBalls", v.legal_balls},
             {"maidens", v.maidens},
             {"runsConceded", v.runs_conceded},
             {"wickets", v.wickets},
             {"economy", v.economy},
             {"wides", v.wides},
             {"noBalls", v.no_balls},
             {"dots", v.dots},
             {"playerId", v.player_id}};
}
void from_json(const json &j, BowlerInningsStat &v) {
    j.at("overs").get_to(v.overs);
    j.at("legalBalls").get_to(v.legal_balls);
    j.at("maidens").get_to(v.maidens);
    j.at("runsConceded").get_to(v.runs_conceded);
    j.at("wickets").get_to(v.wickets);
    j.at("economy").get_to(v.economy);
    j.at("wides").get_to(v.wides);
    j.at("noBalls").get_to(v.no_balls);
    j.at("dots").get_to(v.dots);
    j.at("playerId").get_to(v.player_id);
}

void to_json(json &j, const FallOfWicket &v) {
    j = json{{"wicketNumber", v.wicket_number}, {"score", v.score},
             {"overs", v.overs},               {"playerId", v.player_id},
             {"partnershipRuns", v.partnership_runs}};
}
void from_json(const json &j, FallOfWicket &v) {
    j.at("wicketNumber").get_to(v.wicket_number);
    j.at("score").get_to(v.score);
    j.at("overs").get_to(v.overs);
    j.at("playerId").get_to(v.player_id);
    j.at("partnershipRuns").get_to(v.partnership_runs);
}

void to_json(json &j, const Partnership &v) {
    j = json{{"wicketNumber", v.wicket_number},
             {"player1Id", v.player1_id},
             {"player1Runs", v.player1_runs},
             {"player1Balls", v.player1_balls},
             {"player2Id", v.player2_id},
             {"player2Runs", v.player2_runs},
             {"player2Balls", v.player2_balls},
             {"totalRuns", v.total_runs},
             {"totalBalls", v.total_balls}};
}
void from_json(const json &j, Partnership &v) {
    j.at("wicketNumber").get_to(v.wicket_number);
    j.at("player1Id").get_to(v.player1_id);
    j.at("player1Runs").get_to(v.player1_runs);
    j.at("player1Balls").get_to(v.player1_balls);
    j.at("player2Id").get_to(v.player2_id);
    j.at("player2Runs").get_to(v.player2_runs);
    j.at("player2Balls").get_to(v.player2_balls);
    j.at("totalRuns").get_to(v.total_runs);
    j.at("totalBalls").get_to(v.total_balls);
}

void to_json(json &j, const OverSummary &v) {
    j = json{{"overNumber", v.over_number}, {"bowlerId", v.bowler_id},
             {"runs", v.runs},             {"wickets", v.wickets},
             {"balls", v.balls},           {"cumulativeScore", v.cumulative_score},
             {"cumulativeWickets", v.cumulative_wickets}};
}
void from_json(const json &j, OverSummary &v) {
    j.at("overNumber").get_to(v.over_number);
    j.at("bowlerId").get_to(v.bowler_id);
    j.at("runs").get_to(v.runs);
    j.at("wickets").get_to(v.wickets);
    j.at("balls").get_to(v.balls);
    j.at("cumulativeScore").get_to(v.cumulative_score);
    j.at("cumulativeWickets").get_to(v.cumulative_wickets);
}

void to_json(json &j, const InningsScorecard &v) {
    j = json{{"inningsIndex", v.innings_index},
             {"battingTeamId", v.batting_team_id},
             {"bowlingTeamId", v.bowling_team_id},
             {"totalRuns", v.total_runs},
             {"totalWickets", v.total_wickets},
             {"legalBallsCount", v.legal_balls_count},
             {"oversFormatted", v.overs_formatted},
             {"runRate", v.run_rate},
             {"extras", v.extras},
             {"batters", v.batters},
             {"bowlers", v.bowlers},
             {"fallOfWickets", v.fall_of_wickets},
             {"partnerships", v.partnerships},
             {"overSummaries", v.over_summaries},
             {"didNotBatPlayerIds", v.did_not_bat_player_ids},
             {"currentStrikerId", v.current_striker_id},
             {"currentNonStrikerId", v.current_non_striker_id},
             {"currentBowlerId", v.current_bowler_id},
             {"isCompleted", v.is_completed}};
    set_opt(j, "completionReason", v.completion_reason);
    set_opt(j, "targetRuns", v.target_runs);
    set_opt(j, "isSuperOver", v.is_super_over);
}
void from_json(const json &j, InningsScorecard &v) {
    j.at("inningsIndex").get_to(v.innings_index);
    j.at("battingTeamId").get_to(v.batting_team_id);
    j.at("bowlingTeamId").get_to(v.bowling_team_id);
    j.at("totalRuns").get_to(v.total_runs);
    j.at("totalWickets").get_to(v.total_wickets);
    j.at("legalBallsCount").get_to(v.legal_balls_count);
    j.at("oversFormatted").get_to(v.overs_formatted);
    j.at("runRate").get_to(v.run_rate);
    j.at("extras").get_to(v.extras);
    j.at("batters").get_to(v.batters);
    j.at("bowlers").get_to(v.bowlers);
    j.at("fallOfWickets").get_to(v.fall_of_wickets);
    j.at("partnerships").get_to(v.partnerships);
    j.at("overSummaries").get_to(v.over_summaries);
    j.at("didNotBatPlayerIds").get_to(v.did_not_bat_player_ids);
    j.at("currentStrikerId").get_to(v.current_striker_id);
    j.at("currentNonStrikerId").get_to(v.current_non_striker_id);
    j.at("currentBowlerId").get_to(v.current_bowler_id);
    j.at("isCompleted").get_to(v.is_completed);
    get_opt(j, "completionReason", v.completion_reason);
    get_opt(j, "targetRuns", v.target_runs);
    get_opt(j, "isSuperOver", v.is_super_over);
}

void to_json(json &j, const MvpPoints &v) {
    j = json{{"total", v.total}, {"bat", v.bat}, {"bowl", v.bowl}, {"field", v.field}};
}
void from_json(const json &j, MvpPoints &v) {
    j.at("total").get_to(v.total);
    j.at("bat").get_to(v.bat);
    j.at("bowl").get_to(v.bowl);
    j.at("field").get_to(v.field);
}

void to_json(json &j, const PointsTableRow &v) {
    j = json{{"teamId", v.team_id},       {"played", v.played},
             {"won", v.won},             {"lost", v.lost},
             {"tied", v.tied},           {"noResult", v.no_result},
             {"points", v.points},       {"nrr", v.nrr},
             {"runsScored", v.runs_scored}, {"oversFaced", v.overs_faced},
             {"runsConceded", v.runs_conceded}, {"oversBowled", v.overs_bowled}};
}
void from_json(const json &j, PointsTableRow &v) {
    j.at("teamId").get_to(v.team_id);
    j.at("played").get_to(v.played);
    j.at("won").get_to(v.won);
    j.at("lost").get_to(v.lost);
    j.at("tied").get_to(v.tied);
    j.at("noResult").get_to(v.no_result);
    j.at("points").get_to(v.points);
    j.at("nrr").get_to(v.nrr);
    j.at("runsScored").get_to(v.runs_scored);
    j.at("oversFaced").get_to(v.overs_faced);
    j.at("runsConceded").get_to(v.runs_conceded);
    j.at("oversBowled").get_to(v.overs_bowled);
}

void to_json(json &j, const TournamentMatchInnings &v) {
    j = json{{"battingTeamId", v.batting_team_id},
             {"bowlingTeamId", v.bowling_team_id},
             {"ballEvents", v.ball_events}};
}
void from_json(const json &j, TournamentMatchInnings &v) {
    j.at("battingTeamId").get_to(v.batting_team_id);
    j.at("bowlingTeamId").get_to(v.bowling_team_id);
    j.at("ballEvents").get_to(v.ball_events);
}

void to_json(json &j, const TournamentMatchSummary &v) {
    j = json{{"rules", v.rules}, {"status", v.status}, {"innings", v.innings}};
    set_opt(j, "winnerTeamId", v.winner_team_id);
    set_opt(j, "resultText", v.result_text);
    set_opt(j, "teamAId", v.team_a_id);
    set_opt(j, "teamAPlayerIds", v.team_a_player_ids);
    set_opt(j, "teamBPlayerIds", v.team_b_player_ids);
}
void from_json(const json &j, TournamentMatchSummary &v) {
    j.at("rules").get_to(v.rules);
    j.at("status").get_to(v.status);
    j.at("innings").get_to(v.innings);
    get_opt(j, "winnerTeamId", v.winner_team_id);
    get_opt(j, "resultText", v.result_text);
    get_opt(j, "teamAId", v.team_a_id);
    get_opt(j, "teamAPlayerIds", v.team_a_player_ids);
    get_opt(j, "teamBPlayerIds", v.team_b_player_ids);
}

void to_json(json &j, const RoundRobinFixture &v) {
    j = json{{"id", v.id},           {"tournamentId", v.tournament_id},
             {"roundName", v.round_name}, {"teamAId", v.team_a_id},
             {"teamBId", v.team_b_id}, {"status", v.status}};
}
void from_json(const json &j, RoundRobinFixture &v) {
    j.at("id").get_to(v.id);
    j.at("tournamentId").get_to(v.tournament_id);
    j.at("roundName").get_to(v.round_name);
    j.at("teamAId").get_to(v.team_a_id);
    j.at("teamBId").get_to(v.team_b_id);
    j.at("status").get_to(v.status);
}

void to_json(json &j, const CommentaryBall &v) {
    j = json{{"runsBat", v.runs_bat}, {"extraType", v.extra_type},
             {"extraRuns", v.extra_runs}, {"isLegal", v.is_legal}};
    set_opt(j, "wicket", v.wicket);
    set_opt(j, "shotDirection", v.shot_direction);
}
void from_json(const json &j, CommentaryBall &v) {
    j.at("runsBat").get_to(v.runs_bat);
    j.at("extraType").get_to(v.extra_type);
    j.at("extraRuns").get_to(v.extra_runs);
    j.at("isLegal").get_to(v.is_legal);
    get_opt(j, "wicket", v.wicket);
    get_opt(j, "shotDirection", v.shot_direction);
}

void to_json(json &j, const Team &v) {
    j = json{{"id", v.id},         {"name", v.name},       {"shortName", v.short_name},
             {"color", v.color},   {"monogram", v.monogram}, {"playerIds", v.player_ids},
             {"createdAt", v.created_at}};
    set_opt(j, "captainId", v.captain_id);
    set_opt(j, "isArchived", v.is_archived);
    set_opt(j, "updatedAt", v.updated_at);
}
void from_json(const json &j, Team &v) {
    j.at("id").get_to(v.id);
    j.at("name").get_to(v.name);
    j.at("shortName").get_to(v.short_name);
    j.at("color").get_to(v.color);
    j.at("monogram").get_to(v.monogram);
    j.at("playerIds").get_to(v.player_ids);
    j.at("createdAt").get_to(v.created_at);
    get_opt(j, "captainId", v.captain_id);
    get_opt(j, "isArchived", v.is_archived);
    get_opt(j, "updatedAt", v.updated_at);
}

void to_json(json &j, const MatchInnings &v) {
    j = json{{"battingTeamId", v.batting_team_id},
             {"bowlingTeamId", v.bowling_team_id},
             {"ballEvents", v.ball_events}};
    set_opt(j, "targetRuns", v.target_runs);
    set_opt(j, "isSuperOver", v.is_super_over);
}
void from_json(const json &j, MatchInnings &v) {
    j.at("battingTeamId").get_to(v.batting_team_id);
    j.at("bowlingTeamId").get_to(v.bowling_team_id);
    j.at("ballEvents").get_to(v.ball_events);
    get_opt(j, "targetRuns", v.target_runs);
    get_opt(j, "isSuperOver", v.is_super_over);
}

void to_json(json &j, const Match &v) {
    j = json{{"id", v.id},
             {"teamAId", v.team_a_id},
             {"teamBId", v.team_b_id},
             {"teamAPlayerIds", v.team_a_player_ids},
             {"teamBPlayerIds", v.team_b_player_ids},
             {"date", v.date},
             {"venue", v.venue},
             {"rules", v.rules},
             {"status", v.status},
             {"currentInningsIndex", v.current_innings_index},
             {"innings", v.innings},
             {"updatedAt", v.updated_at}};
    set_opt(j, "resultText", v.result_text);
    set_opt(j, "winnerTeamId", v.winner_team_id);
    set_opt(j, "playerOfTheMatchId", v.player_of_the_match_id);
}
void from_json(const json &j, Match &v) {
    j.at("id").get_to(v.id);
    j.at("teamAId").get_to(v.team_a_id);
    j.at("teamBId").get_to(v.team_b_id);
    j.at("teamAPlayerIds").get_to(v.team_a_player_ids);
    j.at("teamBPlayerIds").get_to(v.team_b_player_ids);
    j.at("date").get_to(v.date);
    j.at("venue").get_to(v.venue);
    j.at("rules").get_to(v.rules);
    j.at("status").get_to(v.status);
    j.at("currentInningsIndex").get_to(v.current_innings_index);
    j.at("innings").get_to(v.innings);
    j.at("updatedAt").get_to(v.updated_at);
    get_opt(j, "resultText", v.result_text);
    get_opt(j, "winnerTeamId", v.winner_team_id);
    get_opt(j, "playerOfTheMatchId", v.player_of_the_match_id);
}

void to_json(json &j, const LiveWinProbability &v) {
    j = json{{"teamAWinProb", v.team_a_win_prob},
             {"teamBWinProb", v.team_b_win_prob},
             {"tieProb", v.tie_prob},
             {"favoriteTeamId", v.favorite_team_id},
             {"marginDescription", v.margin_description},
             {"keyFactor", v.key_factor}};
}
void from_json(const json &j, LiveWinProbability &v) {
    j.at("teamAWinProb").get_to(v.team_a_win_prob);
    j.at("teamBWinProb").get_to(v.team_b_win_prob);
    j.at("tieProb").get_to(v.tie_prob);
    j.at("favoriteTeamId").get_to(v.favorite_team_id);
    j.at("marginDescription").get_to(v.margin_description);
    j.at("keyFactor").get_to(v.key_factor);
}

void to_json(json &j, const ProjectedScoreModel &v) {
    j = json{{"atCurrentRate", v.at_current_rate},
             {"atParRate", v.at_par_rate},
             {"projectedMin", v.projected_min},
             {"projectedMedian", v.projected_median},
             {"projectedMax", v.projected_max},
             {"accelerationFactor", v.acceleration_factor},
             {"parScore", v.par_score}};
}
void from_json(const json &j, ProjectedScoreModel &v) {
    j.at("atCurrentRate").get_to(v.at_current_rate);
    j.at("atParRate").get_to(v.at_par_rate);
    j.at("projectedMin").get_to(v.projected_min);
    j.at("projectedMedian").get_to(v.projected_median);
    j.at("projectedMax").get_to(v.projected_max);
    j.at("accelerationFactor").get_to(v.acceleration_factor);
    j.at("parScore").get_to(v.par_score);
}

void to_json(json &j, const BatterMilestoneProjection &v) {
    // key order matches the TS/Rust wire exactly
    j = json{{"playerId", v.player_id},
             {"currentRuns", v.current_runs},
             {"ballsFaced", v.balls_faced},
             {"projectedRuns", v.projected_runs}};
    // None must serialize as JSON null (serde does; the expected output shows
    // "nextMilestone":null / "estimatedBallsToMilestone":null present)
    j["nextMilestone"] = v.next_milestone.has_value() ? json(*v.next_milestone) : json(nullptr);
    j["estimatedBallsToMilestone"] = v.estimated_balls_to_milestone.has_value()
                                         ? json(*v.estimated_balls_to_milestone)
                                         : json(nullptr);
    j["probabilityOfMilestone"] = v.probability_of_milestone;
}
void from_json(const json &j, BatterMilestoneProjection &v) {
    j.at("playerId").get_to(v.player_id);
    j.at("currentRuns").get_to(v.current_runs);
    j.at("ballsFaced").get_to(v.balls_faced);
    j.at("projectedRuns").get_to(v.projected_runs);
    j.at("probabilityOfMilestone").get_to(v.probability_of_milestone);
    get_opt(j, "nextMilestone", v.next_milestone);
    get_opt(j, "estimatedBallsToMilestone", v.estimated_balls_to_milestone);
}

void to_json(json &j, const PreMatchPrediction &v) {
    j = json{{"teamAWinProb", v.team_a_win_prob},
             {"teamBWinProb", v.team_b_win_prob},
             {"headToHeadSummary", v.head_to_head_summary},
             {"predictedParScore", v.predicted_par_score},
             {"tossAdvantage", v.toss_advantage},
             {"tossAdvantagePct", v.toss_advantage_pct},
             {"predictionRationale", v.prediction_rationale}};
}
void from_json(const json &j, PreMatchPrediction &v) {
    j.at("teamAWinProb").get_to(v.team_a_win_prob);
    j.at("teamBWinProb").get_to(v.team_b_win_prob);
    j.at("headToHeadSummary").get_to(v.head_to_head_summary);
    j.at("predictedParScore").get_to(v.predicted_par_score);
    j.at("tossAdvantage").get_to(v.toss_advantage);
    j.at("tossAdvantagePct").get_to(v.toss_advantage_pct);
    j.at("predictionRationale").get_to(v.prediction_rationale);
}

void to_json(json &j, const TournamentSimulationResult &v) {
    j = json{{"teamId", v.team_id},
             {"championProbability", v.champion_probability},
             {"topTwoProbability", v.top_two_probability},
             {"projectedAveragePoints", v.projected_average_points},
             {"projectedRank", v.projected_rank}};
}
void from_json(const json &j, TournamentSimulationResult &v) {
    j.at("teamId").get_to(v.team_id);
    j.at("championProbability").get_to(v.champion_probability);
    j.at("topTwoProbability").get_to(v.top_two_probability);
    j.at("projectedAveragePoints").get_to(v.projected_average_points);
    j.at("projectedRank").get_to(v.projected_rank);
}

void to_json(json &j, const Tournament &v) {
    j = json{{"id", v.id},
             {"name", v.name},
             {"teamIds", v.team_ids},
             {"winPoints", v.win_points},
             {"tiePoints", v.tie_points}};
    set_opt(j, "nrPoints", v.nr_points);
}
void from_json(const json &j, Tournament &v) {
    j.at("id").get_to(v.id);
    j.at("name").get_to(v.name);
    j.at("teamIds").get_to(v.team_ids);
    j.at("winPoints").get_to(v.win_points);
    j.at("tiePoints").get_to(v.tie_points);
    get_opt(j, "nrPoints", v.nr_points);
}

void to_json(json &j, const FixtureLite &v) {
    j = json{{"status", v.status}, {"teamAId", v.team_a_id}, {"teamBId", v.team_b_id}};
    set_opt(j, "matchId", v.match_id);
}
void from_json(const json &j, FixtureLite &v) {
    j.at("status").get_to(v.status);
    j.at("teamAId").get_to(v.team_a_id);
    j.at("teamBId").get_to(v.team_b_id);
    get_opt(j, "matchId", v.match_id);
}

void to_json(json &j, const PlayerRecentInnings &v) {
    j = json{{"matchId", v.match_id},         {"matchDate", v.match_date},
             {"venue", v.venue},               {"opponentTeamId", v.opponent_team_id},
             {"opponentName", v.opponent_name}, {"opponentShort", v.opponent_short},
             {"runs", v.runs},                 {"ballsFaced", v.balls_faced},
             {"fours", v.fours},               {"sixes", v.sixes},
             {"strikeRate", v.strike_rate},    {"isOut", v.is_out},
             {"result", v.result},             {"resultText", v.result_text}};
    set_opt(j, "dismissalText", v.dismissal_text);
}
void from_json(const json &j, PlayerRecentInnings &v) {
    j.at("matchId").get_to(v.match_id);
    j.at("matchDate").get_to(v.match_date);
    j.at("venue").get_to(v.venue);
    j.at("opponentTeamId").get_to(v.opponent_team_id);
    j.at("opponentName").get_to(v.opponent_name);
    j.at("opponentShort").get_to(v.opponent_short);
    j.at("runs").get_to(v.runs);
    j.at("ballsFaced").get_to(v.balls_faced);
    j.at("fours").get_to(v.fours);
    j.at("sixes").get_to(v.sixes);
    j.at("strikeRate").get_to(v.strike_rate);
    j.at("isOut").get_to(v.is_out);
    j.at("result").get_to(v.result);
    j.at("resultText").get_to(v.result_text);
    get_opt(j, "dismissalText", v.dismissal_text);
}

void to_json(json &j, const PlayerRecentSpell &v) {
    j = json{{"matchId", v.match_id},           {"matchDate", v.match_date},
             {"venue", v.venue},                 {"opponentTeamId", v.opponent_team_id},
             {"opponentName", v.opponent_name},  {"opponentShort", v.opponent_short},
             {"oversFormatted", v.overs_formatted}, {"maidens", v.maidens},
             {"runsConceded", v.runs_conceded},  {"wickets", v.wickets},
             {"economy", v.economy},             {"result", v.result}};
}
void from_json(const json &j, PlayerRecentSpell &v) {
    j.at("matchId").get_to(v.match_id);
    j.at("matchDate").get_to(v.match_date);
    j.at("venue").get_to(v.venue);
    j.at("opponentTeamId").get_to(v.opponent_team_id);
    j.at("opponentName").get_to(v.opponent_name);
    j.at("opponentShort").get_to(v.opponent_short);
    j.at("oversFormatted").get_to(v.overs_formatted);
    j.at("maidens").get_to(v.maidens);
    j.at("runsConceded").get_to(v.runs_conceded);
    j.at("wickets").get_to(v.wickets);
    j.at("economy").get_to(v.economy);
    j.at("result").get_to(v.result);
}

void to_json(json &j, const MatchLogBatting &v) {
    j = json{{"runs", v.runs},         {"balls", v.balls},   {"fours", v.fours},
             {"sixes", v.sixes},       {"strikeRate", v.strike_rate}, {"isOut", v.is_out}};
    set_opt(j, "dismissalText", v.dismissal_text);
}
void from_json(const json &j, MatchLogBatting &v) {
    j.at("runs").get_to(v.runs);
    j.at("balls").get_to(v.balls);
    j.at("fours").get_to(v.fours);
    j.at("sixes").get_to(v.sixes);
    j.at("strikeRate").get_to(v.strike_rate);
    j.at("isOut").get_to(v.is_out);
    get_opt(j, "dismissalText", v.dismissal_text);
}

void to_json(json &j, const MatchLogBowling &v) {
    j = json{{"oversFormatted", v.overs_formatted}, {"maidens", v.maidens},
             {"runs", v.runs},                     {"wickets", v.wickets},
             {"economy", v.economy},               {"dots", v.dots}};
}
void from_json(const json &j, MatchLogBowling &v) {
    j.at("oversFormatted").get_to(v.overs_formatted);
    j.at("maidens").get_to(v.maidens);
    j.at("runs").get_to(v.runs);
    j.at("wickets").get_to(v.wickets);
    j.at("economy").get_to(v.economy);
    j.at("dots").get_to(v.dots);
}

void to_json(json &j, const MatchLogFielding &v) {
    j = json{{"catches", v.catches}, {"stumpings", v.stumpings}, {"runOuts", v.run_outs}};
}
void from_json(const json &j, MatchLogFielding &v) {
    j.at("catches").get_to(v.catches);
    j.at("stumpings").get_to(v.stumpings);
    j.at("runOuts").get_to(v.run_outs);
}

void to_json(json &j, const PlayerMatchLogItem &v) {
    j = json{{"matchId", v.match_id},
             {"matchDate", v.match_date},
             {"venue", v.venue},
             {"teamId", v.team_id},
             {"teamName", v.team_name},
             {"teamShort", v.team_short},
             {"opponentId", v.opponent_id},
             {"opponentName", v.opponent_name},
             {"opponentShort", v.opponent_short},
             {"opponentColor", v.opponent_color},
             {"result", v.result},
             {"resultText", v.result_text},
             {"isPlayerOfTheMatch", v.is_player_of_the_match},
             {"mvpPoints", v.mvp_points}};
    if (v.batting) j["batting"] = *v.batting;
    if (v.bowling) j["bowling"] = *v.bowling;
    if (v.fielding) j["fielding"] = *v.fielding;
}
void from_json(const json &j, PlayerMatchLogItem &v) {
    j.at("matchId").get_to(v.match_id);
    j.at("matchDate").get_to(v.match_date);
    j.at("venue").get_to(v.venue);
    j.at("teamId").get_to(v.team_id);
    j.at("teamName").get_to(v.team_name);
    j.at("teamShort").get_to(v.team_short);
    j.at("opponentId").get_to(v.opponent_id);
    j.at("opponentName").get_to(v.opponent_name);
    j.at("opponentShort").get_to(v.opponent_short);
    j.at("opponentColor").get_to(v.opponent_color);
    j.at("result").get_to(v.result);
    j.at("resultText").get_to(v.result_text);
    j.at("isPlayerOfTheMatch").get_to(v.is_player_of_the_match);
    j.at("mvpPoints").get_to(v.mvp_points);
    if (j.contains("batting")) v.batting = j.at("batting").get<MatchLogBatting>();
    if (j.contains("bowling")) v.bowling = j.at("bowling").get<MatchLogBowling>();
    if (j.contains("fielding")) v.fielding = j.at("fielding").get<MatchLogFielding>();
}

void to_json(json &j, const BestBowling &v) {
    j = json{{"wickets", v.wickets}, {"runs", v.runs}};
}
void from_json(const json &j, BestBowling &v) {
    j.at("wickets").get_to(v.wickets);
    j.at("runs").get_to(v.runs);
}

void to_json(json &j, const MilestoneProjection &v) {
    j = json{{"target", v.target}, {"runsNeeded", v.runs_needed},
             {"projectedMatches", v.projected_matches}};
}
void from_json(const json &j, MilestoneProjection &v) {
    j.at("target").get_to(v.target);
    j.at("runsNeeded").get_to(v.runs_needed);
    j.at("projectedMatches").get_to(v.projected_matches);
}

void to_json(json &j, const BowlingMilestoneProjection &v) {
    j = json{{"target", v.target}, {"wicketsNeeded", v.wickets_needed},
             {"projectedMatches", v.projected_matches}};
}
void from_json(const json &j, BowlingMilestoneProjection &v) {
    j.at("target").get_to(v.target);
    j.at("wicketsNeeded").get_to(v.wickets_needed);
    j.at("projectedMatches").get_to(v.projected_matches);
}

void to_json(json &j, const DetailedPlayerProfileStats &v) {
    j = json{
        {"player", v.player},       {"teams", v.teams},
        {"matchesCount", v.matches_count}, {"matchesWon", v.matches_won},
        {"winPercentage", v.win_percentage}, {"potmCount", v.potm_count},
        {"totalMvpPoints", v.total_mvp_points},
        {"battingMvpPoints", v.batting_mvp_points},
        {"bowlingMvpPoints", v.bowling_mvp_points},
        {"fieldingMvpPoints", v.fielding_mvp_points},
        {"battingInnings", v.batting_innings}, {"notOuts", v.not_outs},
        {"runs", v.runs},           {"ballsFaced", v.balls_faced},
        {"highestScore", v.highest_score},
        {"highestScoreNotOut", v.highest_score_not_out},
        {"battingAverage", v.batting_average},
        {"battingStrikeRate", v.batting_strike_rate},
        {"fours", v.fours},         {"sixes", v.sixes},
        {"boundaryRuns", v.boundary_runs},
        {"boundaryRunsPct", v.boundary_runs_pct},
        {"ballsPerBoundary", v.balls_per_boundary},
        {"thirties", v.thirties},   {"fifties", v.fifties},
        {"hundreds", v.hundreds},   {"ducks", v.ducks},
        {"recentInnings", v.recent_innings},
        {"bowlingInnings", v.bowling_innings},
        {"legalBallsBowled", v.legal_balls_bowled},
        {"oversBowledFormatted", v.overs_bowled_formatted},
        {"maidens", v.maidens},    {"runsConceded", v.runs_conceded},
        {"wickets", v.wickets},    {"bowlingAverage", v.bowling_average},
        {"bowlingEconomy", v.bowling_economy},
        {"bowlingStrikeRate", v.bowling_strike_rate},
        {"bestBowling", v.best_bowling},
        {"threeWickets", v.three_wickets}, {"fiveWickets", v.five_wickets},
        {"dotBalls", v.dot_balls},  {"dotBallPct", v.dot_ball_pct},
        {"widesConceded", v.wides_conceded},
        {"noBallsConceded", v.no_balls_conceded},
        {"recentSpells", v.recent_spells},
        {"catches", v.catches},     {"stumpings", v.stumpings},
        {"runOuts", v.run_outs},
        {"totalFieldingDismissals", v.total_fielding_dismissals},
        {"matchLogs", v.match_logs},
        {"nextBattingMilestone", v.next_batting_milestone},
        {"nextBowlingMilestone", v.next_bowling_milestone}};
}
void from_json(const json &j, DetailedPlayerProfileStats &v) {
    j.at("player").get_to(v.player);
    j.at("teams").get_to(v.teams);
    j.at("matchesCount").get_to(v.matches_count);
    j.at("matchesWon").get_to(v.matches_won);
    j.at("winPercentage").get_to(v.win_percentage);
    j.at("potmCount").get_to(v.potm_count);
    j.at("totalMvpPoints").get_to(v.total_mvp_points);
    j.at("battingMvpPoints").get_to(v.batting_mvp_points);
    j.at("bowlingMvpPoints").get_to(v.bowling_mvp_points);
    j.at("fieldingMvpPoints").get_to(v.fielding_mvp_points);
    j.at("battingInnings").get_to(v.batting_innings);
    j.at("notOuts").get_to(v.not_outs);
    j.at("runs").get_to(v.runs);
    j.at("ballsFaced").get_to(v.balls_faced);
    j.at("highestScore").get_to(v.highest_score);
    j.at("highestScoreNotOut").get_to(v.highest_score_not_out);
    j.at("battingAverage").get_to(v.batting_average);
    j.at("battingStrikeRate").get_to(v.batting_strike_rate);
    j.at("fours").get_to(v.fours);
    j.at("sixes").get_to(v.sixes);
    j.at("boundaryRuns").get_to(v.boundary_runs);
    j.at("boundaryRunsPct").get_to(v.boundary_runs_pct);
    j.at("ballsPerBoundary").get_to(v.balls_per_boundary);
    j.at("thirties").get_to(v.thirties);
    j.at("fifties").get_to(v.fifties);
    j.at("hundreds").get_to(v.hundreds);
    j.at("ducks").get_to(v.ducks);
    j.at("recentInnings").get_to(v.recent_innings);
    j.at("bowlingInnings").get_to(v.bowling_innings);
    j.at("legalBallsBowled").get_to(v.legal_balls_bowled);
    j.at("oversBowledFormatted").get_to(v.overs_bowled_formatted);
    j.at("maidens").get_to(v.maidens);
    j.at("runsConceded").get_to(v.runs_conceded);
    j.at("wickets").get_to(v.wickets);
    j.at("bowlingAverage").get_to(v.bowling_average);
    j.at("bowlingEconomy").get_to(v.bowling_economy);
    j.at("bowlingStrikeRate").get_to(v.bowling_strike_rate);
    j.at("bestBowling").get_to(v.best_bowling);
    j.at("threeWickets").get_to(v.three_wickets);
    j.at("fiveWickets").get_to(v.five_wickets);
    j.at("dotBalls").get_to(v.dot_balls);
    j.at("dotBallPct").get_to(v.dot_ball_pct);
    j.at("widesConceded").get_to(v.wides_conceded);
    j.at("noBallsConceded").get_to(v.no_balls_conceded);
    j.at("recentSpells").get_to(v.recent_spells);
    j.at("catches").get_to(v.catches);
    j.at("stumpings").get_to(v.stumpings);
    j.at("runOuts").get_to(v.run_outs);
    j.at("totalFieldingDismissals").get_to(v.total_fielding_dismissals);
    j.at("matchLogs").get_to(v.match_logs);
    j.at("nextBattingMilestone").get_to(v.next_batting_milestone);
    j.at("nextBowlingMilestone").get_to(v.next_bowling_milestone);
}

} // namespace gscpp
