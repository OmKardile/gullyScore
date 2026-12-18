// gscpp stats engine — public header.
#pragma once
#include "scoring.h"

namespace gscpp {

std::optional<DetailedPlayerProfileStats> calculate_player_detailed_stats(
    const std::string &player_id, const std::vector<Match> &matches,
    const OrderedMap<std::string, Player> &players_map,
    const OrderedMap<std::string, Team> &teams_map);

} // namespace gscpp
