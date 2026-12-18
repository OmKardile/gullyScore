// gscpp checker — DIFF step: replays every recorded case against the C++
// port, with the same semantics as the Rust checker (js_values_agree
// comparison, $threw marker, recorded-from.json fingerprint guard).
//
// Exits:
//   0  every recorded case matches
//   1  at least one case mismatched (or the files could not be read)
//   2  the recording is STALE (engine sources changed since `record` ran)
#include "js_helpers.h"
#include "domain.h"
#include "scoring.h"

#include <openssl/sha.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace gscpp {

// declared in stats.cpp / prediction.cpp
std::optional<DetailedPlayerProfileStats> calculate_player_detailed_stats(
    const std::string &player_id, const std::vector<Match> &matches,
    const OrderedMap<std::string, Player> &players_map,
    const OrderedMap<std::string, Team> &teams_map);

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
void to_json(json &j, const BattingFirstEquation &v);
void to_json(json &j, const ChasingEquation &v);
void to_json(json &j, const NrrScenarioRequirement &v);
NrrScenarioRequirement calculate_nrr_scenario(const std::string &team_a_id,
                                               const std::string &team_b_id,
                                               const std::string &target_team_id,
                                               const std::vector<PointsTableRow> &points_table,
                                               const MatchRules &match_rules);

// ---- typed argument views -------------------------------------------------

struct LegalBallsArgs { int64_t legal_balls; };
struct WicketTypeArgs { WicketType wicket_type; };
struct CreaseArgs {
    std::optional<std::vector<BallEvent>> ball_events;
    MatchRules rules;
    std::vector<std::string> batting_squad_ids, bowling_squad_ids;
};
struct DismissalTextArgs {
    DismissalInfo dismissal;
    OrderedMap<std::string, Player> players_map;
    std::string bowler_id;
};
struct ReplayInningsArgs {
    std::vector<BallEvent> ball_events;
    MatchRules rules;
    std::vector<std::string> batting_squad_ids, bowling_squad_ids;
    OrderedMap<std::string, Player> players_map;
    std::optional<int64_t> target_runs;
    std::optional<bool> is_super_over;
};
struct MvpArgs { std::vector<InningsScorecard> scorecards; };
struct TournamentTableArgs {
    std::vector<TournamentMatchSummary> matches;
    std::vector<std::string> team_ids;
    std::optional<int64_t> win_points, tie_points, nr_points;
    std::optional<OrderedMap<std::string, Player>> players_map;
};
struct RoundRobinArgs { std::vector<std::string> team_ids; std::string tournament_id; };
struct CommentaryArgs { CommentaryBall ball; std::string striker_name, bowler_name; };
struct LiveWinArgs {
    Match match;
    InningsScorecard current_scorecard;
    std::optional<int64_t> first_innings_total;
    std::optional<double> head_to_head_factor;
};
struct ProjectedScoreArgs {
    int64_t current_runs, legal_balls_faced, total_overs, wickets_lost, total_wickets;
    std::optional<std::string> ball_type;
};
struct BatterProjArgs {
    int64_t current_runs, balls_faced, legal_balls_remaining_in_innings,
        team_wickets_remaining;
};
struct PreMatchArgs {
    Team team_a, team_b;
    std::vector<Match> all_matches;
    MatchRules rules;
    std::optional<std::string> venue;
};
struct SimulateArgs {
    Tournament tournament;
    std::vector<FixtureLite> fixtures;
    std::vector<Match> completed_matches;
    std::vector<PointsTableRow> current_points_table;
    std::optional<int64_t> iterations;
};
struct NrrArgs {
    std::string team_a_id, team_b_id, target_team_id;
    std::vector<PointsTableRow> points_table;
    MatchRules match_rules;
};
struct PlayerStatsArgs {
    std::string player_id;
    std::vector<Match> matches;
    OrderedMap<std::string, Player> players_map;
    OrderedMap<std::string, Team> teams_map;
};

// OrderedMap JSON adapters (args come in as JSON objects — insertion order
// follows the object's key order, like the Rust IndexMap).
template <typename V>
void from_json_map(const json &j, OrderedMap<std::string, V> &m) {
    for (auto it = j.begin(); it != j.end(); ++it) {
        // keys.size() is the insertion index
        auto &v = m.ensure(it.key());
        v = it.value().template get<V>();
    }
}
template <typename V>
void to_json_map(json &j, const OrderedMap<std::string, V> &m) {
    j = json::object();
    for (size_t i = 0; i < m.keys.size(); i++) j[m.keys[i]] = m.values[i];
}

// ---------------------------------------------------------------------------
// nlohmann from_json for the arg structs (manual, to wire OrderedMap fields)
// ---------------------------------------------------------------------------

#define ARG(type, body) \
    inline void from_json(const json &j, type &a) body

ARG(LegalBallsArgs, {
    j.at("legalBalls").get_to(a.legal_balls);
})
ARG(WicketTypeArgs, {
    j.at("type").get_to(a.wicket_type);
})
ARG(CreaseArgs, {
    if (j.contains("ballEvents") && !j.at("ballEvents").is_null())
        a.ball_events = j.at("ballEvents").get<std::vector<BallEvent>>();
    j.at("rules").get_to(a.rules);
    j.at("battingSquadIds").get_to(a.batting_squad_ids);
    j.at("bowlingSquadIds").get_to(a.bowling_squad_ids);
})
ARG(DismissalTextArgs, {
    j.at("dismissal").get_to(a.dismissal);
    from_json_map(j.at("playersMap"), a.players_map);
    j.at("bowlerId").get_to(a.bowler_id);
})
ARG(ReplayInningsArgs, {
    j.at("ballEvents").get_to(a.ball_events);
    j.at("rules").get_to(a.rules);
    j.at("battingSquadIds").get_to(a.batting_squad_ids);
    j.at("bowlingSquadIds").get_to(a.bowling_squad_ids);
    from_json_map(j.at("playersMap"), a.players_map);
    if (j.contains("targetRuns") && !j.at("targetRuns").is_null())
        a.target_runs = j.at("targetRuns").get<int64_t>();
    if (j.contains("isSuperOver") && !j.at("isSuperOver").is_null())
        a.is_super_over = j.at("isSuperOver").get<bool>();
})
ARG(MvpArgs, { j.at("scorecards").get_to(a.scorecards); })
ARG(TournamentTableArgs, {
    j.at("matches").get_to(a.matches);
    j.at("teamIds").get_to(a.team_ids);
    if (j.contains("winPoints")) a.win_points = j.at("winPoints").get<int64_t>();
    if (j.contains("tiePoints")) a.tie_points = j.at("tiePoints").get<int64_t>();
    if (j.contains("nrPoints")) a.nr_points = j.at("nrPoints").get<int64_t>();
    if (j.contains("playersMap") && !j.at("playersMap").is_null())
        from_json_map(j.at("playersMap"), a.players_map.emplace());
})
ARG(RoundRobinArgs, {
    j.at("teamIds").get_to(a.team_ids);
    j.at("tournamentId").get_to(a.tournament_id);
})
ARG(CommentaryArgs, {
    j.at("ball").get_to(a.ball);
    j.at("strikerName").get_to(a.striker_name);
    j.at("bowlerName").get_to(a.bowler_name);
})
ARG(LiveWinArgs, {
    j.at("match").get_to(a.match);
    j.at("currentScorecard").get_to(a.current_scorecard);
    if (j.contains("firstInningsTotal") && !j.at("firstInningsTotal").is_null())
        a.first_innings_total = j.at("firstInningsTotal").get<int64_t>();
    if (j.contains("headToHeadFactor") && !j.at("headToHeadFactor").is_null())
        a.head_to_head_factor = j.at("headToHeadFactor").get<double>();
})
ARG(ProjectedScoreArgs, {
    j.at("currentRuns").get_to(a.current_runs);
    j.at("legalBallsFaced").get_to(a.legal_balls_faced);
    j.at("totalOvers").get_to(a.total_overs);
    j.at("wicketsLost").get_to(a.wickets_lost);
    j.at("totalWickets").get_to(a.total_wickets);
    if (j.contains("ballType") && !j.at("ballType").is_null())
        a.ball_type = j.at("ballType").get<std::string>();
})
ARG(BatterProjArgs, {
    j.at("currentRuns").get_to(a.current_runs);
    j.at("ballsFaced").get_to(a.balls_faced);
    j.at("legalBallsRemainingInInnings").get_to(a.legal_balls_remaining_in_innings);
    j.at("teamWicketsRemaining").get_to(a.team_wickets_remaining);
})
ARG(PreMatchArgs, {
    j.at("teamA").get_to(a.team_a);
    j.at("teamB").get_to(a.team_b);
    j.at("allMatches").get_to(a.all_matches);
    j.at("rules").get_to(a.rules);
    if (j.contains("venue") && !j.at("venue").is_null())
        a.venue = j.at("venue").get<std::string>();
})
ARG(SimulateArgs, {
    j.at("tournament").get_to(a.tournament);
    j.at("fixtures").get_to(a.fixtures);
    j.at("completedMatches").get_to(a.completed_matches);
    j.at("currentPointsTable").get_to(a.current_points_table);
    if (j.contains("iterations")) a.iterations = j.at("iterations").get<int64_t>();
})
ARG(NrrArgs, {
    j.at("teamAId").get_to(a.team_a_id);
    j.at("teamBId").get_to(a.team_b_id);
    j.at("targetTeamId").get_to(a.target_team_id);
    j.at("pointsTable").get_to(a.points_table);
    j.at("matchRules").get_to(a.match_rules);
})
ARG(PlayerStatsArgs, {
    j.at("playerId").get_to(a.player_id);
    j.at("matches").get_to(a.matches);
    from_json_map(j.at("playersMap"), a.players_map);
    from_json_map(j.at("teamsMap"), a.teams_map);
})

#undef ARG


// ---- dispatch ------------------------------------------------------------

static std::string json_dumps(const json &j) {
    return j.dump();
}

static std::optional<json> dispatch(const std::string &f, const json &args) {
    try {
        if (f == "formatOvers") {
            auto a = args.get<LegalBallsArgs>();
            return json(format_overs(a.legal_balls));
        }
        if (f == "parseOversToDecimal") {
            auto a = args.get<LegalBallsArgs>();
            return json(parse_overs_to_decimal(a.legal_balls));
        }
        if (f == "ballsToOversFraction") {
            auto a = args.get<LegalBallsArgs>();
            return json(balls_to_overs_fraction(a.legal_balls));
        }
        if (f == "isDismissalCreditedToBowler") {
            auto a = args.get<WicketTypeArgs>();
            return json(is_dismissal_credited_to_bowler(a.wicket_type));
        }
        if (f == "deriveLiveCrease") {
            auto a = args.get<CreaseArgs>();
            auto state = derive_live_crease(a.ball_events, a.rules, a.batting_squad_ids,
                                            a.bowling_squad_ids);
            if (!state.has_value()) return json(nullptr);
            return json(*state);
        }
        if (f == "getDismissalText") {
            auto a = args.get<DismissalTextArgs>();
            return json(get_dismissal_text(a.dismissal, a.players_map, a.bowler_id));
        }
        if (f == "replayInnings") {
            auto a = args.get<ReplayInningsArgs>();
            auto sc = replay_innings(a.ball_events, a.rules, a.batting_squad_ids,
                                     a.bowling_squad_ids, a.players_map, a.target_runs,
                                     a.is_super_over);
            return json(sc);
        }
        if (f == "calculateMatchMVPPoints") {
            auto a = args.get<MvpArgs>();
            json j;
            to_json_map(j, calculate_match_mvp_points(a.scorecards));
            return j;
        }
        if (f == "calculateTournamentPointsTable") {
            auto a = args.get<TournamentTableArgs>();
            OrderedMap<std::string, Player> empty;
            auto rows = calculate_tournament_points_table(
                a.matches, a.team_ids, a.win_points.value_or(2), a.tie_points.value_or(1),
                a.nr_points.value_or(1),
                a.players_map.has_value() ? *a.players_map : empty);
            return json(rows);
        }
        if (f == "generateRoundRobinFixtures") {
            auto a = args.get<RoundRobinArgs>();
            return json(generate_round_robin_fixtures(a.team_ids, a.tournament_id));
        }
        if (f == "generateBallCommentary") {
            auto a = args.get<CommentaryArgs>();
            return json(generate_ball_commentary(a.ball, a.striker_name, a.bowler_name));
        }
        if (f == "calculateLiveWinProbability") {
            auto a = args.get<LiveWinArgs>();
            auto p = calculate_live_win_probability(a.match, a.current_scorecard,
                                                     a.first_innings_total,
                                                     a.head_to_head_factor.value_or(0.5));
            return json(p);
        }
        if (f == "calculateProjectedScore") {
            auto a = args.get<ProjectedScoreArgs>();
            auto m = calculate_projected_score(
                a.current_runs, a.legal_balls_faced, a.total_overs, a.wickets_lost,
                a.total_wickets, a.ball_type.value_or("tennis"));
            return json(m);
        }
        if (f == "calculateBatterProjection") {
            auto a = args.get<BatterProjArgs>();
            return json(calculate_batter_projection(
                a.current_runs, a.balls_faced, a.legal_balls_remaining_in_innings,
                a.team_wickets_remaining));
        }
        if (f == "calculatePreMatchPrediction") {
            auto a = args.get<PreMatchArgs>();
            auto p = calculate_pre_match_prediction(a.team_a, a.team_b, a.all_matches,
                                                     a.rules, a.venue);
            return json(p);
        }
        if (f == "simulateTournamentOutcomes") {
            auto a = args.get<SimulateArgs>();
            auto r = simulate_tournament_outcomes(a.tournament, a.fixtures,
                                                   a.completed_matches,
                                                   a.current_points_table,
                                                   a.iterations.value_or(800));
            return json(r);
        }
        if (f == "calculateNrrScenario") {
            auto a = args.get<NrrArgs>();
            auto r = calculate_nrr_scenario(a.team_a_id, a.team_b_id, a.target_team_id,
                                            a.points_table, a.match_rules);
            return json(r);
        }
        if (f == "calculatePlayerDetailedStats") {
            auto a = args.get<PlayerStatsArgs>();
            auto r = calculate_player_detailed_stats(a.player_id, a.matches, a.players_map,
                                                    a.teams_map);
            if (!r.has_value()) return json(nullptr);
            return json(*r);
        }
        return std::nullopt; // unknown fn: harness error
    } catch (const std::exception &e) {
        fprintf(stderr, "dispatch error in %s: %s\n", f.c_str(), e.what());
        return std::nullopt;
    }
}

} // namespace gscpp

// ---------------------------------------------------------------------------
// main — fingerprint guard + case replay + verdict
// ---------------------------------------------------------------------------

static std::string sha256_hex(const std::string &data) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char *)data.data(), data.size(), hash);
    char buf[SHA256_DIGEST_LENGTH * 2 + 1];
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++)
        sprintf(buf + i * 2, "%02x", hash[i]);
    return std::string(buf);
}

int main(int argc, char **argv) {
    using namespace gscpp;
    std::string cases_path = argc > 1 ? argv[1] : "../cases.jsonl";

    // Canonicalize the lab root from the cases path (purely lexical parent
    // of the resolved path, same as the Rust checker).
    std::string abs = cases_path;
    {
        char *rp = realpath(cases_path.c_str(), nullptr);
        if (rp) { abs = rp; free(rp); }
    }
    size_t slash = abs.rfind('/');
    std::string lab_root = (slash == std::string::npos) ? "." : abs.substr(0, slash);
    slash = lab_root.rfind('/');
    std::string repo_root = (slash == std::string::npos) ? ".." : lab_root.substr(0, slash);

    // ---- 1. stale-recording guard (recorded-from.json fingerprint) --------
    std::string rf_path = lab_root + "/recorded-from.json";
    std::ifstream rf_file(rf_path);
    if (!rf_file) {
        fprintf(stderr, "STALE RECORDING: %s is missing — run `bun record/record.mjs`\n",
                rf_path.c_str());
        return 2;
    }
    std::stringstream rf_ss;
    rf_ss << rf_file.rdbuf();
    json rf;
    try {
        rf = json::parse(rf_ss.str());
    } catch (...) {
        fprintf(stderr, "STALE RECORDING: %s does not parse\n", rf_path.c_str());
        return 2;
    }
    size_t fingerprinted = 0;
    std::vector<std::string> stale;
    for (auto it = rf["files"].begin(); it != rf["files"].end(); ++it) {
        std::string rel = it.key();
        std::string abs_path = repo_root + "/" + rel;
        std::ifstream f(abs_path, std::ios::binary);
        if (f) {
            std::stringstream ss;
            ss << f.rdbuf();
            fingerprinted++;
            if (sha256_hex(ss.str()) != it.value()["sha256"].get<std::string>())
                stale.push_back(rel);
        } else {
            stale.push_back(rel + " (missing)");
        }
    }
    if (!stale.empty()) {
        fprintf(stderr, "STALE RECORDING: the original changed since the cases were recorded:\n");
        for (auto &s : stale) fprintf(stderr, "  - %s\n", s.c_str());
        return 2;
    }

    // ---- 2. replay every recorded case against the port -------------------
    std::ifstream cases_file(cases_path);
    if (!cases_file) {
        fprintf(stderr, "cannot read %s\n", cases_path.c_str());
        return 1;
    }
    struct Case { std::string id, fn; json args, expected; };
    std::vector<Case> cases;
    {
        std::string line;
        while (std::getline(cases_file, line)) {
            if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
            try {
                auto j = json::parse(line);
                cases.push_back({j["id"], j["fn"], j["args"], j["expected"]});
            } catch (const std::exception &e) {
                fprintf(stderr, "%s: bad case line (%s)\n", cases_path.c_str(), e.what());
                return 1;
            }
        }
    }

    std::map<std::string, std::pair<size_t, size_t>> per_fn; // (matched, total)
    std::vector<std::string> mismatches;

    for (const auto &c : cases) {
        auto &entry = per_fn[c.fn];
        entry.second++;

        auto got = dispatch(c.fn, c.args);
        bool agree;
        std::string note;
        if (got.has_value()) {
            if (c.expected.contains("$threw")) {
                agree = false;
                note = c.id + " " + c.fn + ": original threw ($threw) but port returned " +
                       json_dumps(*got);
            } else if (js_values_agree(*got, c.expected)) {
                agree = true;
            } else {
                agree = false;
                note = c.id + " " + c.fn + ": expected " + c.expected.dump() + " got " +
                       got->dump();
            }
        } else {
            agree = false;
            note = c.id + " " + c.fn + ": harness dispatch failed";
        }
        if (agree) entry.first++;
        else mismatches.push_back(note);
    }

    // ---- 3. verdict --------------------------------------------------------
    size_t total = 0, matched = 0;
    for (auto &[f, p] : per_fn) {
        total += p.second;
        matched += p.first;
    }
    printf("stale check: %zu source file(s) fingerprinted OK\n", fingerprinted);
    for (auto &[f, p] : per_fn)
        printf("  %-29s %4zu/%zu\n", f.c_str(), p.first, p.second);
    if (matched == total && total > 0) {
        printf("diff: %zu/%zu cases match — PASS\n", matched, total);
        return 0;
    }
    printf("diff: %zu/%zu cases match — FAIL\n", matched, total);
    for (size_t i = 0; i < mismatches.size() && i < 20; i++)
        fprintf(stderr, "  MISMATCH %s\n", mismatches[i].c_str());
    if (mismatches.size() > 20)
        fprintf(stderr, "  … and %zu more\n", mismatches.size() - 20);
    return 1;
}
