#!/usr/bin/env python3
"""Apply the GullyScore Supabase migration — proper dollar-quote-aware splitter."""
import psycopg2

SQL_FILE = "/home/z/my-project/GullyScore/supabase/migrations/001_sync_spaces.sql"
PASSWORD = "omkardile84@gmail.com's Project"

def split_statements(sql: str):
    """Character-level split on ';' outside $$..$$ dollar quotes and '--' comments."""
    stmts = []
    cur = []
    in_dollar = False
    in_comment = False
    i = 0
    n = len(sql)
    while i < n:
        ch = sql[i]
        nxt = sql[i + 1] if i + 1 < n else ""
        if in_comment:
            if ch == "\n":
                in_comment = False
                cur.append(ch)
            i += 1
            continue
        if not in_dollar and ch == "-" and nxt == "-":
            in_comment = True
            i += 2
            continue
        if ch == "$" and nxt == "$":
            in_dollar = not in_dollar
            cur.append("$$")
            i += 2
            continue
        if not in_dollar and ch == ";":
            stmt = "".join(cur).strip()
            if stmt:
                stmts.append(stmt)
            cur = []
            i += 1
            continue
        cur.append(ch)
        i += 1
    tail = "".join(cur).strip()
    if tail:
        stmts.append(tail)
    return stmts

def main():
    sql = open(SQL_FILE).read()
    stmts = split_statements(sql)
    print(f"{len(stmts)} statements parsed")
    conn = psycopg2.connect(
        host="aws-0-eu-north-1.pooler.supabase.com", port=6543, dbname="postgres",
        user="postgres.wqgfftwxvbhlwftsknzo", password=PASSWORD,
        connect_timeout=10, sslmode="require")
    conn.autocommit = True
    cur = conn.cursor()
    failed = 0
    for s in stmts:
        try:
            cur.execute(s)
        except Exception as e:
            failed += 1
            print("FAIL:", str(e)[:160])
            print("  STMT:", " ".join(s.split())[:130])
    print(f"failed: {failed}")
    cur.execute("select routine_name from information_schema.routines where routine_schema='public' and routine_name like 'gs_%' order by 1")
    print("routines:", [r[0] for r in cur.fetchall()])
    cur.execute("select tgname from pg_trigger where not tgisinternal and tgname like 'gs_%'")
    print("triggers:", [r[0] for r in cur.fetchall()])
    cur.execute("select policyname from pg_policies where schemaname='public' and tablename like 'gs_%' order by 1")
    print("policies:", [r[0] for r in cur.fetchall()])
    conn.close()

if __name__ == "__main__":
    main()
