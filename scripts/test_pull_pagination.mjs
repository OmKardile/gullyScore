// Live verification of the sync pull-pagination fix (run: node test_pull_pagination.mjs).
//
// Bug A being verified: gs_rows pulls are capped at 1000 rows; the old sync
// coordinator advanced the cursor to the max updated_at of a SINGLE pull, so
// joining a space with >1000 rows silently skipped everything past row 1000,
// and rows sharing a boundary millisecond could be cut by the page limit.
//
// This script, against the REAL Supabase REST backend (publishable key only):
//  1. creates a throwaway Sync Space
//  2. pushes 1005 rows: p0000..p0995 unique ms; p0996..p1000 share ONE ms
//     (the boundary-straddling group); p1001..p1004 unique later ms
//  3. runs the OLD single-pull algorithm  -> asserts it misses rows (bug demo)
//  4. runs the NEW paged algorithm (exact URL semantics of src/storage/sync.ts)
//     -> asserts every row is retrieved
const BASE = "https://wqgfftwxvbhlwftsknzo.supabase.co";
const KEY = "sb_publishable_Qc32TSsQefru1Vgu3K9_wQ_AJoNHhtT";
const LIMIT = 1000;
const TOTAL = 1005;

const headers = (space) => {
  const h = {
    apikey: KEY,
    Authorization: `Bearer ${KEY}`,
    "Content-Type": "application/json",
  };
  if (space) h["x-gs-space"] = space;
  return h;
};

async function rpc(name, body, space) {
  const res = await fetch(`${BASE}/rest/v1/rpc/${name}`, {
    method: "POST",
    headers: headers(space),
    body: JSON.stringify(body),
  });
  const text = await res.text();
  if (!res.ok) throw new Error(`rpc ${name}: HTTP ${res.status} — ${text.slice(0, 200)}`);
  return text;
}

// Mirrors src/storage/cloud.ts pullRows (gt cursor | inclusive same-ms window).
async function pull(space, sinceMs, inclusive = false) {
  const filter = inclusive
    ? `updated_at=gte.${sinceMs}&updated_at=lt.${sinceMs + 1}`
    : `updated_at=gt.${sinceMs}`;
  const url =
    `${BASE}/rest/v1/gs_rows?select=id,kind,payload,updated_at,updated_by` +
    `&${filter}&order=updated_at.asc&limit=${LIMIT}`;
  const res = await fetch(url, { headers: headers(space) });
  const text = await res.text();
  if (!res.ok) throw new Error(`pull: HTTP ${res.status} — ${text.slice(0, 200)}`);
  return JSON.parse(text);
}

async function main() {
  // 1. throwaway space
  const raw = await rpc("gs_create_space", { p_name: "Pagination Test (throwaway)" });
  const code = raw.replace(/"/g, "").trim();
  if (!/^[A-Z0-9]{8}$/.test(code)) throw new Error(`bad space code: ${code}`);
  console.log("space:", code);

  // 2. push 1005 rows in batches of 100 (same batching as the app)
  const base = Date.now() - 86400000;
  const rows = [];
  for (let i = 0; i < TOTAL; i++) {
    const ms =
      i <= 995 ? base + i : i <= 1000 ? base + 996 : base + 1001 + (i - 1001);
    rows.push({
      id: `d424242.p${String(i).padStart(4, "0")}`,
      kind: "team",
      payload: { name: `Team ${i}`, deleted: false },
      updated_at: ms,
      updated_by: "pagination-test",
    });
  }
  for (let i = 0; i < rows.length; i += 100) {
    await rpc("gs_push_rows", { p_rows: rows.slice(i, i + 100) }, code);
  }
  console.log("pushed:", rows.length, "rows (p0996..p1000 share updated_at =", base + 996 + ")");

  // 3. OLD algorithm — one pull, cursor jumps to its max
  const oldPage = await pull(code, 0);
  const oldSeen = new Set(oldPage.map((r) => r.id));
  console.log(`OLD single-pull algorithm: retrieved ${oldSeen.size}/${TOTAL}` +
    (oldSeen.size < TOTAL ? `  -> ${TOTAL - oldSeen.size} rows SILENTLY LOST (the bug)` : ""));
  if (oldSeen.size >= TOTAL) {
    throw new Error("old algorithm unexpectedly retrieved everything — test data setup is wrong");
  }

  // 4. NEW algorithm — page loop + same-ms boundary catch-up (mirrors sync.ts)
  let since = 0;
  const seen = new Set();
  let boundaryPulls = 0;
  for (let page = 0; page < 20; page++) {
    const batch = await pull(code, since);
    if (batch.length === 0) break;
    let pageMax = since;
    for (const r of batch) {
      pageMax = Math.max(pageMax, r.updated_at);
      seen.add(r.id);
    }
    since = pageMax;
    if (batch.length < LIMIT) break;
    const boundary = await pull(code, since, true);
    boundaryPulls++;
    for (const r of boundary) seen.add(r.id);
  }
  console.log(`NEW paged algorithm: retrieved ${seen.size}/${TOTAL} (boundary catch-up pulls: ${boundaryPulls})`);

  const missing = rows.filter((r) => !seen.has(r.id)).map((r) => r.id);
  if (missing.length > 0) {
    console.log("MISSING:", missing.join(", "));
    throw new Error("NEW algorithm lost rows");
  }
  if (seen.size !== TOTAL) throw new Error(`NEW algorithm retrieved ${seen.size}, expected exactly ${TOTAL}`);
  console.log("\nRESULT: PASS — pagination fix verified against the live backend");
}

main().catch((e) => {
  console.error("RESULT: FAIL —", e.message);
  process.exit(1);
});
