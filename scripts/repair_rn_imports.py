#!/usr/bin/env python3
"""Repair: the migration script joined import tokens with spaces instead of ", ".
Rebuild the react-native import from its tokens (order preserved, SafeAreaView
already removed) and verify by parsing with bun afterwards."""
import re

FILES = [
    "src/components/scoring/ScoringScreen.tsx",
    "src/components/help/FaqScreen.tsx",
    "src/components/help/HelpScreen.tsx",
    "src/components/match/MatchSetupScreen.tsx",
    "src/components/match/MatchDetailScreen.tsx",
    "src/components/home/HomeScreen.tsx",
    "src/components/tournaments/TournamentsScreen.tsx",
    "src/components/gallery/ComponentGalleryScreen.tsx",
    "src/components/teams/TeamsPlayersScreen.tsx",
    "src/components/stats/StatsScreen.tsx",
    "src/components/settings/SettingsScreen.tsx",
]

RN = re.compile(r'import \{([^{}]*?)\} from "react-native";', re.DOTALL)


def main() -> None:
    for path in FILES:
        src = open(path, encoding="utf-8").read()
        m = RN.search(src)
        assert m, f"{path}: RN import not found"
        spec = m.group(1)
        tokens = [t for t in re.split(r"[\s,]+", spec) if t]
        assert "SafeAreaView" not in tokens, f"{path}: SafeAreaView still present"
        assert len(tokens) >= 1, f"{path}: no tokens left"
        rebuilt = "import { " + ", ".join(tokens) + ' } from "react-native";'
        src = src[: m.start()] + rebuilt + src[m.end():]
        open(path, "w", encoding="utf-8").write(src)
        print(f"REPAIRED {path} ({len(tokens)} imports)")


if __name__ == "__main__":
    main()
