// Standalone verification of the short-side all-out fix (round 2, NEW-1).
// Runs the real engine's replayInnings on synthetic event logs.
import { replayInnings } from "../GullyScoreRN/src/engine/scoringEngine";
import type { MatchRules, BallEvent } from "../GullyScoreRN/src/types/cricket";

const rules: MatchRules = {
  overs: 8,
  playersPerSide: 11, // 11-a-side…
  // …but the squad only has 7 players (short side — common gully reality)
  pitchType: "turf",
  ballType: "tennis",
  wideRuns: 1,
  noBallRuns: 1,
  freeHitOnNoBall: true,
  lastManBatting: false,
  noConsecutiveOvers: false,
  maxOversPerBowler: 2,
  trackShotDirection: true,
} as unknown as MatchRules;

const squad7 = ["p1", "p2", "p3", "p4", "p5", "p6", "p7"];
const bowl = ["b1", "b2", "b3", "b4", "b5", "b6", "b7"];

function wicketBall(seq: number, dismissed: string): BallEvent {
  return {
    id: `ball_${seq}`,
    seq,
    inningsIndex: 0,
    overNumber: Math.floor((seq - 1) / 6),
    ballInOver: ((seq - 1) % 6) + 1,
    strikerId: dismissed,
    nonStrikerId: "p_other",
    bowlerId: "b1",
    runsBat: 0,
    extraType: "none",
    extraRuns: 0,
    isLegal: true,
    wicket: { type: "bowled", dismissedPlayerId: dismissed, dismissedEnd: "striker", fielderIds: [], runsCompleted: 0 },
    timestamp: seq,
    commentaryText: "",
  } as unknown as BallEvent;
}

let pass = 0, fail = 0;
function check(name: string, ok: boolean, extra = "") {
  console.log((ok ? "PASS " : "FAIL ") + name + (extra ? " — " + extra : ""));
  ok ? pass++ : fail++;
}

// Case 1: 7-player squad in an 11-a-side match, 6 wickets down → ALL OUT
// (old engine: not completed until 10 wickets — impossible with 7 players).
const sc6 = replayInnings(
  Array.from({ length: 6 }, (_, i) => wicketBall(i + 1, `p${i + 1}`)),
  rules,
  squad7,
  bowl,
  new Map(squad7.map((p, i) => [p, { name: p, id: p } as never])),
  undefined,
  false
);
check("Short side: 7 players, 6 wickets → all out", sc6.isCompleted && sc6.completionReason === "all_out",
  `wickets=${sc6.totalWickets}`);

// Case 2: 5 wickets → NOT all out (2 batters still in).
const sc5 = replayInnings(
  Array.from({ length: 5 }, (_, i) => wicketBall(i + 1, `p${i + 1}`)),
  rules, squad7, bowl,
  new Map(squad7.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Short side: 5 wickets → still in progress", !sc5.isCompleted, `wickets=${sc5.totalWickets}`);

// Case 3: full squad (11 players, 11-a-side), 10 wickets → all out (unchanged).
const squad11 = Array.from({ length: 11 }, (_, i) => `q${i + 1}`);
const sc10 = replayInnings(
  Array.from({ length: 10 }, (_, i) => wicketBall(i + 1, `q${i + 1}`)),
  rules, squad11, bowl,
  new Map(squad11.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Full side: 11 players, 10 wickets → all out (unchanged)", sc10.isCompleted && sc10.completionReason === "all_out");

// Case 4: full squad, 9 wickets → in progress (unchanged).
const sc9 = replayInnings(
  Array.from({ length: 9 }, (_, i) => wicketBall(i + 1, `q${i + 1}`)),
  rules, squad11, bowl,
  new Map(squad11.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Full side: 9 wickets → in progress (unchanged)", !sc9.isCompleted);

// Case 5: 8-a-side with 8-player squad (the demo/normal case), 7 wickets → all out (unchanged).
const rules8 = { ...rules, playersPerSide: 8 } as MatchRules;
const squad8 = squad7.concat(["p8"]);
const sc7of8 = replayInnings(
  Array.from({ length: 7 }, (_, i) => wicketBall(i + 1, `p${i + 1}`)),
  rules8, squad8, bowl,
  new Map(squad8.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Standard: 8 players, 8-a-side, 7 wickets → all out (unchanged)", sc7of8.isCompleted && sc7of8.completionReason === "all_out");

// Case 6: last-man-batting with a 7-player squad: all out at 7 wickets (squad size).
const rulesLM = { ...rules, lastManBatting: true } as MatchRules;
const scLM = replayInnings(
  Array.from({ length: 7 }, (_, i) => wicketBall(i + 1, `p${i + 1}`)),
  rulesLM, squad7, bowl,
  new Map(squad7.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Last-man: 7-player squad, 7 wickets → all out", scLM.isCompleted && scLM.completionReason === "all_out");
const scLM6 = replayInnings(
  Array.from({ length: 6 }, (_, i) => wicketBall(i + 1, `p${i + 1}`)),
  rulesLM, squad7, bowl,
  new Map(squad7.map((p) => [p, { name: p, id: p } as never])),
  undefined, false
);
check("Last-man: 7-player squad, 6 wickets → lone batter continues", !scLM6.isCompleted);

// Case 7: demo match regression — 8-a-side, 8-player squads, no wicket → in progress.
const sc0 = replayInnings([], rules8, squad8, bowl,
  new Map(squad8.map((p) => [p, { name: p, id: p } as never])), undefined, false);
check("Empty innings → in progress", !sc0.isCompleted);

console.log(fail === 0 ? "ALL_ENGINE_CHECKS_PASSED" : `${fail} FAILURES`);
process.exit(fail === 0 ? 0 : 1);
