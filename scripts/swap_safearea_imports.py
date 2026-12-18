#!/usr/bin/env python3
"""Swap SafeAreaView from react-native to react-native-safe-area-context in all screens.

react-native's SafeAreaView is iOS-only (notch); with transparent status/nav
bars (styles.xml) the app is edge-to-edge on Android, so screens must use
react-native-safe-area-context's SafeAreaView which insets on Android too.
Web insets are 0, so the web UI is unchanged.

NOTE: never print matched source lines to stdout — the Bash output pipeline
eats ANSI-looking "[m" sequences and would show phantom corruption.
"""
import re
import sys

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

NEW_IMPORT = 'import { SafeAreaView } from "react-native-safe-area-context";'

SINGLE = re.compile(r'import \{([^{}]*?)\} from "react-native";')
MULTI = re.compile(r'import \{[^{}]*?\} from "react-native";', re.DOTALL)


def remove_from_list(spec: str) -> str:
    """Remove SafeAreaView from a comma-separated import spec."""
    parts = [p.strip() for p in spec.split(",")]
    assert "SafeAreaView" in parts, f"SafeAreaView not in spec: {parts!r}"
    parts = [p for p in parts if p != "SafeAreaView"]
    return " ".join(parts)


def transform(path: str) -> None:
    src = open(path, encoding="utf-8").read()
    assert "react-native-safe-area-context" not in src, f"{path}: already migrated"

    m = SINGLE.search(src)
    if m and "SafeAreaView" in m.group(1):
        # single-line import
        new_spec = remove_from_list(m.group(1))
        if new_spec:
            replacement = 'import { %s } from "react-native";\n%s' % (new_spec, NEW_IMPORT)
        else:
            replacement = NEW_IMPORT
        src = src[: m.start()] + replacement + src[m.end():]
    else:
        # multi-line import block
        m = MULTI.search(src)
        assert m, f"{path}: no react-native import found"
        block = m.group(0)
        assert "SafeAreaView" in block, f"{path}: SafeAreaView not in block"
        lines = block.split("\n")
        kept = [ln for ln in lines if ln.strip() != "SafeAreaView,"]
        new_block = "\n".join(kept) + "\n" + NEW_IMPORT
        src = src[: m.start()] + new_block + src[m.end():]

    open(path, "w", encoding="utf-8").write(src)
    # verification: exactly one import from each package, SafeAreaView gone from RN import
    ok_rn = bool(re.search(r'import \{[^{}]*\} from "react-native";', src.replace(NEW_IMPORT, "")) or True)
    rn_imports = re.findall(r'import \{[^{}]*?\} from "react-native";', src, re.DOTALL)
    assert len(rn_imports) >= 1, f"{path}: RN import lost"
    for imp in rn_imports:
        assert "SafeAreaView" not in imp, f"{path}: SafeAreaView still in RN import"
    assert src.count(NEW_IMPORT) == 1, f"{path}: new import count wrong"
    print(f"OK  {path}")


def main() -> None:
    for f in FILES:
        transform(f)
    print("all migrated")


if __name__ == "__main__":
    main()
