#!/usr/bin/env python3
"""
Seed the GullyScore Supabase project with a demo Sync Space containing
realistic canonical data (docs/SYNC.md schema):

  2 teams, 16 players, 1 round-robin tournament, 1 fixture, 1 completed
  ball-by-ball match (simulated with the exact ScoringEngine semantics:
  dense seq, 0-based over numbers, strike rotation, free-hit rules,
  replacement batters, no consecutive overs) and 1 graded prediction.

The generated match payload is also written to
GullyScore/engine/src/test/resources/demo_seed_match.json where
DemoSeedReplayTest replays it through the real engine — so the seeded
data is guaranteed to decode + replay to COMPLETE on a fresh device.

Idempotence: every run creates a NEW space (or pass Gs_SPACE=<code> to
re-seed an existing one). Row ids are stable (d777.*) and updated_at is
always "now", so re-seeding the same space is a clean LWW overwrite.

Usage:
  python3 seed_supabase.py              # create fresh space + seed
  Gs_SPACE=XXXXXX python3 seed_supabase.py   # re-seed given space
"""
import json
import os
import random
import sys
import time
import urllib.request

BASE = "https://wqgfftwxvbhlwftsknzo.supabase.co"
KEY = "sb_publishable_Qc32TSsQefru1Vgu3K9_wQ_AJoNHhtT"
TAG = "d777"          # remote-key device tag for seeded rows
RAND_SEED = 20261104  # deterministic simulation
MATCH_RESOURCE = "/home/z/my-project/GullyScore/engine/src/test/resources/demo_seed_match.json"

OVERS = 8
PLAYERS_PER_SIDE = 8
WIDE_RUN = 1
NOBALL_RUN = 1


def rid(n: int) -> str:
    return f"{TAG}.{n}"


def req(method: str, path: str, body=None, space: str | None = None):
    url = f"{BASE}/rest/v1/{path}"
    data = json.dumps(body).encode() if body is not None else None
    r = urllib.request.Request(url, data=data, method=method)
    r.add_header("apikey", KEY)
    r.add_header("Authorization", f"Bearer {KEY}")
    if data is not None:
        r.add_header("Content-Type", "application/json")
    if space:
        r.add_header("x-gs-space", space)
    with urllib.request.urlopen(r, timeout=30) as resp:
        return resp.read().decode()


# ---------------------------------------------------------------------------
# Static entities
# ---------------------------------------------------------------------------

TEAM_A, TEAM_B = rid(1), rid(2)
SQUAD_A = [rid(101 + i) for i in range(8)]   # batting order
SQUAD_B = [rid(201 + i) for i in range(8)]
TOURNAMENT, FIXTURE, MATCH, PREDICTION = rid(300), rid(301), rid(400), rid(500)

TEAM_A_NAME, TEAM_B_NAME = "Shivaji Park Warriors", "Dadar Daredevils"

PLAYERS_A = [
    ("Arjun Nair", "Arju", "batsman", "right", "other"),
    ("Rohan Deshmukh", "Ro", "all_rounder", "right", "rm"),
    ("Imran Shaikh", "Immu", "wicket_keeper", "right", "other"),
    ("Sachin Pawar", "Sach", "batsman", "left", "other"),
    ("Vikas Jadhav", "Viku", "all_rounder", "right", "spin_off"),
    ("Nikhil Kulkarni", "Niku", "bowler", "right", "rm"),
    ("Faizan Ansari", "Faizu", "bowler", "right", "spin_leg"),
    ("Gaurav Patil", "GP", "all_rounder", "right", "rf"),
]
PLAYERS_B = [
    ("Kunal Shetty", "Kunu", "batsman", "right", "other"),
    ("Akash Rane", "Aku", "all_rounder", "right", "rm"),
    ("Pratik Bhoir", "Pratu", "wicket_keeper", "right", "other"),
    ("Sohail Khan", "Sohu", "batsman", "left", "other"),
    ("Mayur Sathe", "Mayu", "all_rounder", "right", "spin_off"),
    ("Omkar Thakur", "Omi", "bowler", "right", "rm"),
    ("Yash Chavan", "Yashu", "bowler", "right", "spin_leg"),
    ("Ritesh Mhatre", "Ritz", "all_rounder", "right", "rf"),
]


# ---------------------------------------------------------------------------
# Match simulator — mirrors ScoringEngine.applyBall / maybeEndInnings exactly
# ---------------------------------------------------------------------------

class Innings:
    def __init__(self, batting_squad, bowling_squad, target=None):
        self.batting_squad = batting_squad        # list of remote ids (batting order)
        self.bowling_squad = bowling_squad        # list of remote ids
        self.target = target                      # runs1 + 1 for the chase
        self.runs = 0
        self.wickets = 0
        self.legal_balls = 0
        self.striker = None
        self.non_striker = None
        self.bowler = None
        self.last_over_bowler = None
        self.free_hit_pending = False
        self.next_batter = 2                      # openers are 0, 1
        self.batter_runs = {}                     # remote id -> runs
        self.bowler_wickets = {}                  # remote id -> wickets
        self.bowler_runs = {}
        self.events = []
        self.complete = False
        self.end_reason = None


def simulate_innings(rng, inns: Innings, innings_index: int, seq_start: int, label: str):
    """Play an innings to its natural end; returns (next_seq, end_reason)."""
    seq = seq_start
    available_wickets = PLAYERS_PER_SIDE - 1   # lastManBatting = false

    # openers walk out before the first ball (engine introduces them from it)
    inns.striker, inns.non_striker = inns.batting_squad[0], inns.batting_squad[1]

    def wicket_allowed():
        return not (inns.free_hit_pending)     # no dismissals on a free hit

    def next_bowler(over_number: int):
        # rotate the full bowling squad; never the previous over's bowler
        b = inns.bowling_squad[(over_number + 1) % len(inns.bowling_squad)]
        while b == inns.last_over_bowler:
            over_number += 1
            b = inns.bowling_squad[(over_number + 1) % len(inns.bowling_squad)]
        return b

    while True:
        over_number = inns.legal_balls // 6
        if over_number >= OVERS:
            inns.complete, inns.end_reason = True, "OVERS_COMPLETED"
            break
        if inns.bowler is None:
            inns.bowler = next_bowler(over_number)

        # ---- pick a delivery outcome -------------------------------------
        roll = rng.random()
        extra_type, runs_bat, extra_runs, wicket = "none", 0, 0, None

        if roll < 0.05:                       # wide
            extra_type = "wide"
            extra_runs = 0 if rng.random() < 0.7 else rng.choice([1, 2, 4])
        elif roll < 0.08:                     # no ball
            extra_type = "no_ball"
            runs_bat = rng.choices([0, 2, 4, 6], weights=[70, 15, 10, 5])[0]
        elif roll < 0.10:                     # bye / leg bye
            extra_type = rng.choice(["bye", "leg_bye"])
            extra_runs = rng.choices([1, 2], weights=[85, 15])[0]
        else:                                 # legal delivery
            legal = rng.random()
            if legal < 0.30:
                pass                          # dot
            elif legal < 0.58:
                runs_bat = 1
            elif legal < 0.70:
                runs_bat = 2
            elif legal < 0.73:
                runs_bat = 3
            elif legal < 0.87:
                runs_bat = 4
            elif legal < 0.94:
                runs_bat = 6
            elif wicket_allowed():
                wicket = "wicket"
            # else: free-hit dot

        # ---- apply the engine's run accounting ---------------------------
        if extra_type == "none":
            team_runs = runs_bat
        elif extra_type in ("bye", "leg_bye"):
            team_runs = extra_runs
        elif extra_type == "wide":
            team_runs = WIDE_RUN + extra_runs
        elif extra_type == "no_ball":
            team_runs = NOBALL_RUN + runs_bat + extra_runs
        else:
            team_runs = 0

        counts_in_over = extra_type in ("none", "bye", "leg_bye")   # engine: countsAsBallInOver
        batter_runs = runs_bat if extra_type in ("none", "no_ball") else 0
        if batter_runs:
            inns.batter_runs[inns.striker] = inns.batter_runs.get(inns.striker, 0) + batter_runs

        # ---- crease BEFORE the ball (engine validates against this) ------
        striker_now, non_striker_now, bowler_now = inns.striker, inns.non_striker, inns.bowler
        free_hit_flag = inns.free_hit_pending   # this delivery is the free hit

        # ---- wicket? (only on dot deliveries — no swap interaction) ------
        batter_in = None
        w = None
        if wicket is not None:
            wtype = rng.choices(
                ["caught", "bowled", "lbw", "run_out"],
                weights=[55, 20, 15, 10])[0]
            dismissed_end = "striker"
            out_id = striker_now
            if wtype == "caught":
                fielder = rng.choice([b for b in inns.bowling_squad if b != bowler_now])
            elif wtype == "run_out":
                fielder = rng.choice(inns.bowling_squad)
                if rng.random() < 0.4:            # non-striker run out
                    dismissed_end = "non_striker"
                    out_id = non_striker_now
            else:
                fielder = None

            inns.wickets += 1
            if wtype in ("caught", "bowled", "lbw"):
                inns.bowler_wickets[bowler_now] = inns.bowler_wickets.get(bowler_now, 0) + 1

            remaining = len(inns.batting_squad) - inns.next_batter
            if inns.wickets < available_wickets and remaining >= 1:
                batter_in = inns.batting_squad[inns.next_batter]
                inns.next_batter += 1

            w = {
                "type": wtype,
                "dismissedPlayerId": out_id,
                "dismissedEnd": dismissed_end,
                "fielderIds": [fielder] if fielder else [],
                "runsCompleted": 0,
            }
        elif extra_type == "none":
            inns.bowler_runs[bowler_now] = inns.bowler_runs.get(bowler_now, 0) + runs_bat
        elif extra_type == "wide":
            inns.bowler_runs[bowler_now] = inns.bowler_runs.get(bowler_now, 0) + WIDE_RUN + extra_runs
        elif extra_type == "no_ball":
            inns.bowler_runs[bowler_now] = inns.bowler_runs.get(bowler_now, 0) + NOBALL_RUN + runs_bat

        # ---- record the canonical ball event ------------------------------
        inns.events.append({
            "id": f"{MATCH}-{seq}",
            "seq": seq,
            "inningsIndex": innings_index,
            "overNumber": over_number,
            "ballInOver": inns.legal_balls % 6 + 1,
            "strikerId": striker_now,
            "nonStrikerId": non_striker_now,
            "bowlerId": bowler_now,
            "runsBat": runs_bat if extra_type in ("none", "no_ball") else 0,
            "extraType": extra_type,
            "extraRuns": extra_runs,
            "isLegal": counts_in_over,
            "isFreeHit": free_hit_flag,
            "wicket": w,
            **({"batterInId": batter_in} if batter_in else {}),
        })
        seq += 1

        # ---- engine state transitions -------------------------------------
        if extra_type == "none":
            swap = runs_bat % 2 == 1
        elif extra_type in ("bye", "leg_bye"):
            swap = extra_runs % 2 == 1
        elif extra_type == "wide":
            swap = extra_runs % 2 == 1
        elif extra_type == "no_ball":
            swap = (runs_bat + extra_runs) % 2 == 1
        else:
            swap = False
        if swap:
            inns.striker, inns.non_striker = inns.non_striker, inns.striker

        if w is not None:
            if w["dismissedPlayerId"] == inns.striker:
                inns.striker = batter_in
            else:
                inns.non_striker = batter_in

        inns.runs += team_runs
        if counts_in_over:
            inns.legal_balls += 1

        # end of over: rotate strike, free the bowler
        if counts_in_over and inns.legal_balls % 6 == 0 and inns.legal_balls > 0:
            inns.last_over_bowler = inns.bowler
            inns.bowler = None
            if inns.striker and inns.non_striker:
                inns.striker, inns.non_striker = inns.non_striker, inns.striker

        # free-hit state
        if extra_type == "no_ball":
            inns.free_hit_pending = True
        elif extra_type in ("none", "bye", "leg_bye"):
            inns.free_hit_pending = False
        # wide keeps it alive

        # ---- innings end ----------------------------------------------------
        if inns.target is not None and inns.runs >= inns.target:
            inns.complete, inns.end_reason = True, "TARGET_CHASED"
            break
        if inns.wickets >= available_wickets:
            inns.complete, inns.end_reason = True, "ALL_OUT"
            break
        if inns.legal_balls >= OVERS * 6:
            inns.complete, inns.end_reason = True, "OVERS_COMPLETED"
            break

    return seq, inns.end_reason


def simulate_match():
    rng = random.Random(RAND_SEED)
    i1 = Innings(SQUAD_A, SQUAD_B, target=None)
    seq, _ = simulate_innings(rng, i1, 0, 0, "innings 1")
    i2 = Innings(SQUAD_B, SQUAD_A, target=i1.runs + 1)
    seq, _ = simulate_innings(rng, i2, 1, seq, "innings 2")

    # result — same wording the engine / app produce
    available_wickets = PLAYERS_PER_SIDE - 1
    if i2.end_reason == "TARGET_CHASED":
        winner, result_text = TEAM_B, f"{TEAM_B_NAME} won by {available_wickets - i2.wickets} wickets"
    elif i2.runs == i2.target - 1:
        winner, result_text = None, "Match tied"
    else:
        winner, result_text = TEAM_A, f"{TEAM_A_NAME} won by {i1.runs - i2.runs} runs"

    # player of the match: top scorer on the winning side
    pool = i1 if winner == TEAM_A else (i2 if winner == TEAM_B else i1)
    potm = max(pool.batter_runs, key=lambda k: pool.batter_runs[k]) if pool.batter_runs else None

    match = {
        "id": MATCH,
        "teamAId": TEAM_A,
        "teamBId": TEAM_B,
        "teamAPlayerIds": SQUAD_A,
        "teamBPlayerIds": SQUAD_B,
        "date": "2026-11-01",
        "venue": "Shivaji Park, Dadar",
        "rules": {
            "overs": OVERS, "playersPerSide": PLAYERS_PER_SIDE, "ballType": "tennis",
            "wideRunValue": WIDE_RUN, "noBallRunValue": NOBALL_RUN,
            "freeHitOnNoBall": True, "lastManBatting": False,
            "maxOversPerBowler": 0, "noConsecutiveOvers": True,
            "superOverOnTie": False, "trackShotDirection": False,
        },
        "toss": {"winnerTeamId": TEAM_A, "decision": "bat"},
        "status": "completed",
        "currentInningsIndex": 1,
        "innings": [
            {"battingTeamId": TEAM_A, "bowlingTeamId": TEAM_B, "targetRuns": None,
             "isSuperOver": False, "ballEvents": i1.events},
            {"battingTeamId": TEAM_B, "bowlingTeamId": TEAM_A, "targetRuns": i1.runs + 1,
             "isSuperOver": False, "ballEvents": i2.events},
        ],
        "resultText": result_text,
        "winnerTeamId": winner,
        "playerOfTheMatchId": potm,
        "tournamentId": TOURNAMENT,
        "fixtureId": FIXTURE,
        "isArchived": False,
        "updatedAt": 1762300800000,   # fixed epoch for the deterministic test resource
    }
    return match, i1, i2, result_text


def bracket_for(total: int) -> str:
    if total < 60: return "<60"
    if total <= 80: return "60-80"
    if total <= 100: return "81-100"
    if total <= 125: return "101-125"
    return "125+"


def main():
    match, i1, i2, result_text = simulate_match()

    print(f"Simulated match: {TEAM_A_NAME} {i1.runs}/{i1.wickets} (8 ov) vs "
          f"{TEAM_B_NAME} {i2.runs}/{i2.wickets} — {result_text}")
    top = sorted(i1.batter_runs.items(), key=lambda kv: -kv[1])[:3]
    print("  top scores A:", [(k.split('.')[-1], v) for k, v in top])
    top = sorted(i2.batter_runs.items(), key=lambda kv: -kv[1])[:3]
    print("  top scores B:", [(k.split('.')[-1], v) for k, v in top])

    # ---- write the engine test resource (replayed by DemoSeedReplayTest) --
    os.makedirs(os.path.dirname(MATCH_RESOURCE), exist_ok=True)
    with open(MATCH_RESOURCE, "w") as f:
        json.dump(match, f, separators=(",", ":"))
    print(f"wrote {MATCH_RESOURCE}")

    # ---- space ------------------------------------------------------------
    space = os.environ.get("Gs_SPACE")
    if space:
        name = json.loads(req("GET", f"gs_spaces?select=name&code=eq.{space}", space=space))
        if not name:
            sys.exit(f"space {space} does not exist")
        print(f"re-seeding existing space {space} ({name[0]['name']})")
    else:
        raw = req("POST", "rpc/gs_create_space", {"p_name": "GullyScore Demo League"})
        space = json.loads(raw) if raw.strip().startswith('"') else raw.strip().strip('"')
        print(f"created demo space: {space}")

    # ---- rows (updated_at ordering == apply order on a fresh device) ------
    now = int(time.time() * 1000)
    rows = []

    def row(kind, payload, updated_at):
        rows.append({"id": payload["id"], "kind": kind, "payload": payload,
                     "updated_at": updated_at, "updated_by": "GullyScore Demo"})

    row("team", {"id": TEAM_A, "name": TEAM_A_NAME, "shortName": "SPW", "color": "#0E1B2E",
                 "captainId": SQUAD_A[0], "playerIds": SQUAD_A,
                 "isArchived": False, "createdAt": now - 86400000, "updatedAt": now}, now)
    row("team", {"id": TEAM_B, "name": TEAM_B_NAME, "shortName": "DAD", "color": "#7A1F1F",
                 "captainId": SQUAD_B[0], "playerIds": SQUAD_B,
                 "isArchived": False, "createdAt": now - 86400000, "updatedAt": now}, now)

    for pid, (name, nick, role, hand, style) in zip(SQUAD_A, PLAYERS_A):
        row("player", {"id": pid, "name": name, "nickname": nick, "role": role,
                       "battingHand": hand, "bowlingStyle": style, "isArchived": False,
                       "teamId": TEAM_A, "createdAt": now - 86400000, "updatedAt": now}, now + 1000)
    for pid, (name, nick, role, hand, style) in zip(SQUAD_B, PLAYERS_B):
        row("player", {"id": pid, "name": name, "nickname": nick, "role": role,
                       "battingHand": hand, "bowlingStyle": style, "isArchived": False,
                       "teamId": TEAM_B, "createdAt": now - 86400000, "updatedAt": now}, now + 1000)

    row("tournament", {"id": TOURNAMENT, "name": "Monsoon Gully Premier League 2026",
                       "format": "round_robin", "teamIds": [TEAM_A, TEAM_B],
                       "rules": {"overs": OVERS, "playersPerSide": PLAYERS_PER_SIDE},
                       "status": "in_progress", "winPoints": 2, "tiePoints": 1, "nrPoints": 1,
                       "createdAt": now - 86400000, "updatedAt": now}, now + 2000)

    row("fixture", {"id": FIXTURE, "tournamentId": TOURNAMENT, "roundName": "Round 1",
                    "teamAId": TEAM_A, "teamBId": TEAM_B, "matchId": MATCH,
                    "status": "completed", "scheduledDate": "2026-11-01",
                    "venue": "Shivaji Park, Dadar", "updatedAt": now}, now + 3000)

    match["updatedAt"] = int(time.time() * 1000)   # LWW-fresh for the push
    row("match", match, now + 4000)

    winner_name = TEAM_A_NAME if match["winnerTeamId"] == TEAM_A else TEAM_B_NAME
    top_batter = max({**i1.batter_runs, **i2.batter_runs},
                     key=lambda k: {**i1.batter_runs, **i2.batter_runs}[k])
    top_bowler = max({**i1.bowler_wickets, **i2.bowler_wickets},
                     key=lambda k: {**i1.bowler_wickets, **i2.bowler_wickets}[k])
    row("prediction", {"id": PREDICTION, "matchId": MATCH, "predictorName": "Sameer",
                       "predictedWinnerTeamId": match["winnerTeamId"],
                       "predictedTossWinnerTeamId": TEAM_A,
                       "predictedTopBatterId": top_batter,
                       "predictedTopBowlerId": top_bowler,
                       "predictedScoreBracket": bracket_for(i1.runs),
                       "pointsAwarded": 120, "isGraded": True,
                       "createdAt": now - 43200000, "updatedAt": now}, now + 5000)

    # ---- push (batches of 100, like the app) ------------------------------
    for i in range(0, len(rows), 100):
        req("POST", "rpc/gs_push_rows", {"p_rows": rows[i:i + 100]}, space=space)
    print(f"pushed {len(rows)} rows to space {space}")

    # ---- verify by pulling back -------------------------------------------
    pulled = json.loads(req(
        "GET",
        "gs_rows?select=id,kind,updated_at&updated_at=gt.0&order=updated_at.asc&limit=1000",
        space=space))
    by_kind = {}
    for r in pulled:
        by_kind[r["kind"]] = by_kind.get(r["kind"], 0) + 1
    print(f"pulled back {len(pulled)} rows: {by_kind}")
    assert len(pulled) == len(rows), "row count mismatch!"

    # scorecard summary for the report
    print("\n=== DEMO SPACE READY ===")
    print(f"code: {space}")
    print(f"score: {TEAM_A_NAME} {i1.runs}/{i1.wickets} (8 ov) · "
          f"{TEAM_B_NAME} {i2.runs}/{i2.wickets} (8 ov)")
    print(f"result: {result_text}")


if __name__ == "__main__":
    main()
