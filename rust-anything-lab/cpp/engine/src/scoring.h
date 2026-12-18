// gscpp scoring engine — public header.
#pragma once
#include "domain.h"
#include <optional>

namespace gscpp {

// Ordered map: JS object insertion order matters for batters/bowlers/MVP.
template <typename K, typename V>
struct OrderedMap {
    std::vector<K> keys;
    std::unordered_map<K, size_t> index;
    std::vector<V> values;

    bool contains(const K &k) const { return index.count(k) > 0; }
    V *get(const K &k) {
        auto it = index.find(k);
        return it == index.end() ? nullptr : &values[it->second];
    }
    const V *get(const K &k) const {
        auto it = index.find(k);
        return it == index.end() ? nullptr : &values[it->second];
    }
    V &ensure(const K &k) {
        auto it = index.find(k);
        if (it != index.end()) return values[it->second];
        index[k] = values.size();
        keys.push_back(k);
        values.emplace_back();
        return values.back();
    }
};

std::string format_overs(int64_t legal_balls);
double parse_overs_to_decimal(int64_t legal_balls);
double balls_to_overs_fraction(int64_t legal_balls);
bool is_dismissal_credited_to_bowler(WicketType t);

std::optional<LiveCreaseState> derive_live_crease(
    const std::optional<std::vector<BallEvent>> &ball_events, const MatchRules &rules,
    const std::vector<std::string> &batting_squad_ids,
    const std::vector<std::string> &bowling_squad_ids);

std::string get_dismissal_text(const DismissalInfo &dismissal,
                               const OrderedMap<std::string, Player> &players_map,
                               const std::string &bowler_id);

InningsScorecard replay_innings(
    const std::vector<BallEvent> &ball_events, const MatchRules &rules,
    const std::vector<std::string> &batting_squad_ids,
    const std::vector<std::string> &bowling_squad_ids,
    const OrderedMap<std::string, Player> &players_map,
    std::optional<int64_t> target_runs, std::optional<bool> is_super_over);

OrderedMap<std::string, MvpPoints> calculate_match_mvp_points(
    const std::vector<InningsScorecard> &scorecards);

std::vector<PointsTableRow> calculate_tournament_points_table(
    const std::vector<TournamentMatchSummary> &matches,
    const std::vector<std::string> &team_ids, int64_t win_points, int64_t tie_points,
    int64_t nr_points, const OrderedMap<std::string, Player> &players_map);

std::vector<RoundRobinFixture> generate_round_robin_fixtures(
    const std::vector<std::string> &team_ids, const std::string &tournament_id);

std::string generate_ball_commentary(const CommentaryBall &ball,
                                     const std::string &striker_name,
                                     const std::string &bowler_name);

} // namespace gscpp
