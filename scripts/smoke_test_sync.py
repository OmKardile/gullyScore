#!/usr/bin/env python3
"""End-to-end smoke test of the GullyScore sync API using ONLY the publishable key
and the x-gs-space header — exactly what both apps (Android + web) will do."""
import json
import urllib.request

BASE = "https://wqgfftwxvbhlwftsknzo.supabase.co"
KEY = "sb_publishable_Qc32TSsQefru1Vgu3K9_wQ_AJoNHhtT"

def call(method, path, body=None, space=None):
    url = f"{BASE}{path}"
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(url, data=data, method=method)
    req.add_header("apikey", KEY)
    req.add_header("Authorization", f"Bearer {KEY}")
    req.add_header("Content-Type", "application/json")
    if space:
        req.add_header("x-gs-space", space)
    try:
        with urllib.request.urlopen(req, timeout=15) as r:
            txt = r.read().decode()
            return r.status, (json.loads(txt) if txt else None)
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()[:300]

# 1. create a space
st, body = call("POST", "/rest/v1/rpc/gs_create_space", {"p_name": "Smoke Test Space"})
print("create_space:", st, body)
code = body.strip('"') if isinstance(body, str) else None
assert st == 200 and code, "space creation failed"
print("SPACE CODE:", code)

# 2. push two rows
rows = [
    {"id": "d42.7", "kind": "team", "updated_at": 1730000000000, "updated_by": "smoke-test",
     "payload": {"id": "d42.7", "name": "Shivaji Park Warriors", "shortName": "SPW",
                  "color": "#0E1B2E", "playerIds": ["d42.3"], "isArchived": False,
                  "updatedAt": 1730000000000}},
    {"id": "d42.3", "kind": "player", "updated_at": 1730000000000, "updated_by": "smoke-test",
     "payload": {"id": "d42.3", "name": "Omkar Kardile", "nickname": "Omi",
                  "role": "all_rounder", "battingHand": "right", "bowlingStyle": "rm",
                  "teamId": "d42.7", "isArchived": False, "updatedAt": 1730000000000}},
]
st, body = call("POST", "/rest/v1/rpc/gs_push_rows", {"p_rows": rows}, space=code)
print("push_rows:", st, body)

# 3. push again with STALE data (older updated_at) — LWW should reject silently
stale = [dict(rows[0], updated_at=1720000000000,
              payload=dict(rows[0]["payload"], name="STALE NAME", updatedAt=1720000000000))]
st, body = call("POST", "/rest/v1/rpc/gs_push_rows", {"p_rows": stale}, space=code)
print("push_stale:", st, body)

# 4. pull
st, body = call("GET", "/rest/v1/gs_rows?select=id,kind,payload,updated_at,updated_by&order=updated_at.asc",
                space=code)
print("pull:", st)
for r in (body or []):
    print("  ", r["id"], r["kind"], r["payload"].get("name"), r["updated_at"])

# 5. wrong code must be rejected
st, body = call("GET", "/rest/v1/gs_rows?select=id", space="WRONGCOD")
print("wrong code (expect 401/empty):", st, str(body)[:80])

# 6. no header must be rejected
st, body = call("GET", "/rest/v1/gs_rows?select=id")
print("no header (expect 401):", st, str(body)[:80])

print("\nRESULT:", "PASS" if st in (401, 403) else "CHECK")
