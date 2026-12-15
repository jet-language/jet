# Design review: database tools (pool, `jet db` migrations, SQL console, inspector, DB facts, app console, Postgres notify)

**Date:** 2026-12-14. **Card:** #6889 (G3, planning, P2; c1-c15 open).
**Baseline:** `dev` at `743ace5c7a0`.
**Inputs read this session:** Tower card #6889 and #4520, #6418, #6386,
#6448, #6868, #6894; decisions D-DB-SCHEMA1, D-DB-TABLE1, D-SQL-SAFETY,
D-DB-SQLKERNEL1, D-DB-AUTH-HOME1, D-MIGRATION-SHAPE1 and D-DATA-EVOLVE1
(all ratified); every source file below at the cited path and line; the
external documents linked in the prior-art section.
**Method:** each claim rests on a file, line, registry row, Tower record or
fetched document read in this session. This revision replaces an earlier,
unlanded draft; its errors are listed under "Corrections to the earlier
draft".

## Verdict

**Do not build the card as one batch.** It covers five subsystems at very
different stages, and four of them wait on owner ballots. Only the pool (c1)
and the transport half of the fact stream (c9) can be built without a ballot.
The risk preview (c3) can also be built once its grammar moves to a toolchain
module (F4), which needs no ballot.

| Area | Criteria | State on `dev` | Blocked on |
|---|---|---|---|
| Pool | c1 | Mostly built (`Core/DB/DB.jet:6324-6815`; case `Tests/Cases/DB/pool_admission_drain_and_receipts_match_on_every_tier.case`) | Nothing: fix F1 and F2, add the tier proof (F3) |
| Migration create and preview | c3 | `jet new migration --preview` is ported (`Compiler/JetCLI/Source/CLI/NewApp.jet`; case `Tests/Cases/DB/migration_preview_names_data_risk_and_writes_nothing.case`) and uses a hand SQL lexer | Risk facts: nothing (F4). The creator verb: B1 |
| `jet db` status, apply, target, step, rollback, receipts, conflicts | c2, c4, c5 | The ledger table already has `operation`, `from_version`, `to_version`, `lock_mode` and `risk` columns (`DB.jet:5975-5979`), and `ledger_drift` already checks `apply` and `rollback` rows (`DB.jet:6090-6095`). Only `direct` rows are written (`DB.jet:6181`), and they record a lock that was not taken (F7). `jet db` is an unported registry row | B1, B6 |
| SQL console and its commands | c6, c7 | Nothing in the Jet tree. The Rust-era console called the MIR evaluator (`git show rust:` of `JetRepl/Console/Sql.jet`, lines 23 and 52) | B5 (executor), B1 (surface), F8 (where it runs) |
| Browser inspector | c8 | Nothing. JetDevServer has `BrowserHost.jet` and Canvas | B3 |
| DB fact stream and EXPLAIN | c9 | Nothing. JETLIVE2 has feature-installed sections (`Compiler/JetRuntime/Source/ObserveLive.jet:18-30`) | Transport: nothing (F10). Per-site identity: B6 |
| App console attach | c10-c14 | Unported rows `repl --console`, `--sandbox` and `--console-ttl` (`Compiler/JetFoundation/Source/Registry/CLICommands.jet:789-791`) | B4 |
| Postgres LISTEN/NOTIFY | c15 | No Postgres code in Core. Cross-server live invalidation polls a version map every second (`DB.jet:5529-5544`) | B2 |

Raise B1-B6 together. Ask the owner in the same batch whether c10-c14 and
c15 belong on their own cards. No criterion may be narrowed or moved without
the owner.

## Ratified decisions this card must build on

Three ratified decisions already settle most of the migration surface. The
earlier draft balloted around them. They are fixed inputs, not options.
D-DB-SCHEMA1 and D-SQL-SAFETY show `archived` on Tower. That is Tower's
age-based retirement of ratified records (`Tools/Tower/App/store.mjs:809-823`);
both are still `status: ratified`.

| Decision (ratified) | What it fixes | Built today? |
|---|---|---|
| D-SQL-SAFETY=A (2026-10-04) | Owned tables come from source and outside tables from `jet-db.lock`. Workflow: `jet db pull --url-env DATABASE_URL`, then `jet db diff --name <name>` writes owned-only migration source for review, then `jet db migrate` applies. #4520 c4 (open) builds exactly "offline `jet db pull`, `diff` and `migrate`, and jet-db.lock" | No (no `jet-db.lock`, `pull` or `diff` anywhere in Core, the registry or the spec) |
| D-DB-SCHEMA1=A (2026-11-01) | "A record is its database table, and migrations are derived and reviewed": `jet db plan` compares the stored schema with the records and writes a migration file to review (its example: `migrations/0004_user.sql`) | No |
| D-DB-TABLE1=A (2026-11-15) | A table is a value, `store.table(name, key:)`. An additive change is one generated step applied when the table opens. A destructive change is a compile error whose fix line is the SQL step to add to `store.table(..., migrate: [steps])`, and each step is recorded once in the migrate ledger | `store.table(name, key:, search:)` is built (`DB.jet:2822`); `migrate:` is not |
| D-MIGRATION-SHAPE1=C (2026-11-28), on D-DATA-EVOLVE1=A | A type's history is one `Migration<T>` DSL value. D-DATA-EVOLVE1 lists database rows among that one description's consumers | Separate from this card |

These leave four real conflicts. Each one goes into B1, and none can be
settled by a worker:

1. **The creator verb.** D-SQL-SAFETY spells `jet db diff --name`, and
   D-DB-SCHEMA1 spells `jet db plan`. The tree also has a ported
   `jet new migration` (`CLICommands.jet:769`) and a registry action
   `jet db migrate new` (`CLICommands.jet:170`). That makes four spellings for
   one meaning.
2. **Where steps live.** D-DB-TABLE1 puts the steps in source
   (`migrate: [steps]`, applied when the table opens). D-DB-SCHEMA1 and
   D-SQL-SAFETY put them in a reviewed file applied by `jet db migrate`. Both
   designs write the same ledger.
3. **The declaration shape and rollback.** c4 needs rollback, so it needs down
   steps and a version. No ratified decision has down steps. A new
   hand-written `DBMigration{up, down}` value would be a fifth migration
   description, next to `db.migrate(scope, name, steps)`, the
   `jet new migration` file, D-DB-TABLE1 steps and `Migration<T>`. Under I8 it
   must prove that none of those four can carry a version and down steps.
4. **Surface ownership.** #4520 c4 owns `pull`, `diff` and `migrate`. #6889 c2
   and c4 own the help surface, status, apply, target, step, lock and
   rollback. "Apply" appears in both. Each part of `jet db` needs one owning
   criterion. Moving text between cards is the owner's call.

## Strongest existing solutions (sources fetched this session)

| Area | System and fact | Source |
|---|---|---|
| Pool deadline | HikariCP: when the pool is full and nothing is idle, `getConnection()` blocks for up to `connectionTimeout` | https://github.com/brettwooldridge/HikariCP (README, `maximumPoolSize`, `connectionTimeout`) |
| Check on checkout | HikariCP `connectionTestQuery` is "executed just before a connection is given to you from the pool"; with JDBC4 drivers it uses `Connection.isValid()` | same README, `connectionTestQuery` |
| Reset on release | PgBouncer `server_reset_query`: "Query sent to server on connection release, before making it available to other clients" | https://www.pgbouncer.org/config.html#server_reset_query |
| Migration history and checksums | Flyway stores a checksum (CRC32 for SQL migrations) per applied migration, and `validate` fails on any difference | https://documentation.red-gate.com/flyway/reference/commands/validate |
| Run and revert | sqlx-cli: `sqlx migrate run`, `sqlx migrate revert`, and offline builds through `cargo sqlx prepare` | https://github.com/launchbadge/sqlx/tree/main/sqlx-cli |
| Status and step rollback | Rails: `bin/rails db:migrate:status`, `bin/rails db:rollback STEP=3` | https://guides.rubyonrails.org/active_record_migrations.html |
| Data-risk lint | Atlas `migrate lint`: each analyzer reports findings with a check code, such as "Dropping table (DS102)", plus data-dependent (LT101) and backward-incompatible (BC103) changes | https://atlasgo.io/versioned/lint |
| Derived migrations | Prisma Migrate "generates SQL migration files from that data model", and "all generated SQL migration files are fully customizable", for example for data migrations (the model D-DB-SCHEMA1 cites) | https://www.prisma.io/docs/orm/prisma-migrate |
| Write-lock forms | SQLite: `BEGIN IMMEDIATE` and `BEGIN EXCLUSIVE` both start a write transaction at once. "EXCLUSIVE and IMMEDIATE are the same in WAL mode, but in other journaling modes, EXCLUSIVE prevents other database connections from reading the database while the transaction is underway" | https://www.sqlite.org/lang_transaction.html |
| Console | `sqlite3` dot commands `.tables`, `.schema`, `.import FILE TABLE` and `.eqp`; `EXPLAIN QUERY PLAN` | https://www.sqlite.org/cli.html, https://www.sqlite.org/eqp.html |
| Console bounds | DuckDB CLI: `-c COMMAND`, `-f FILENAME`, `.maxrows COUNT` | https://duckdb.org/docs/2.0/clients/cli/arguments.html, https://duckdb.org/docs/2.0/clients/cli/dot_commands.html |
| Files as tables | DuckDB queries a CSV with `read_csv(...)` on its one engine | https://duckdb.org/docs/2.0/data/csv/overview.html |
| Script failure | psql exits 3 when a script errors with `ON_ERROR_STOP` set; `--single-transaction` wraps `-c`/`-f` input in one transaction | https://www.postgresql.org/docs/current/app-psql.html |
| Browser inspector | Datasette `--host` "Defaults to 127.0.0.1" | https://docs.datasette.io/en/stable/cli-reference.html |
| Query statistics | `pg_stat_statements` keeps the query text with constants replaced by `$1`-style symbols, and identifies entries by `queryid`, a hash of the normalized query. c9 forbids query text, so Jet needs a key that is not derived from the text | https://www.postgresql.org/docs/current/pgstatstatements.html |
| App console | `bin/rails console --sandbox`: "Any modifications you make will be rolled back on exit"; Elixir `iex --remsh` attaches a shell to a running node | https://guides.rubyonrails.org/command_line.html, https://hexdocs.pm/iex/IEx.html |
| NOTIFY | Notifications are delivered only at commit; the payload "must be shorter than 8000 bytes" by default. A new listener sees only events that commit after its LISTEN commits, so it must LISTEN first and then re-read state | https://www.postgresql.org/docs/current/sql-notify.html, https://www.postgresql.org/docs/current/sql-listen.html |
| NOTIFY in practice | Graphile Worker uses "LISTEN/NOTIFY to be informed of jobs as they're inserted". Supabase Postgres Changes uses a logical-replication publication (`supabase_realtime`), not LISTEN/NOTIFY | https://worker.graphile.org/docs, https://supabase.com/docs/guides/realtime/postgres-changes |
| Driver seam | Go `database/sql/driver`: `Driver is the interface that must be implemented by a database driver` (the split D-DB-AUTH-HOME1 cites) | https://pkg.go.dev/database/sql/driver |

Against these, the pool already has FIFO tickets, a check on checkout, a
reset on release and replacement. It falls short in three places: it opens
connections under its lock (F2), it never counts in-flight opens (F2), and
waiters poll every 1 ms instead of being woken (F3).

## Findings

**F1: An expired claim closes a healthy connection (c1 defect).**
`pool_claim` (`DB.jet:6598-6617`) closes a healthy idle driver when the
acquirer's deadline has passed (6610), instead of returning it to
`available`. The open path does the same (6633-6640, at 6638). No replacement
is counted, so the receipt understates churn. Fix: on expiry, return a
healthy driver to `available`, then fail the claim.

**F2: `opening` is a dead counter, and every open holds the pool lock
(c1).** Nothing increments `PoolState.opening`. `__driver_open` runs inside
`guard_edit()` on the claim path (6622) and on the release path in
`pool_replace_one` (6545-6561, at 6549; called under the guard at 6576). A
slow open therefore blocks every claim and release. Fix both paths the same
way: reserve (`opening += 1`) under the guard, drop the guard, open and
health-check, then re-take the guard to settle. When settling, if the pool
began draining meanwhile, close the driver and call `pool_mark_drained`. To
make the count observable without threads, split the protocol into a
reserve step and a settle step. A `#Test` can then call reserve, read
`opening == 1`, and settle. Today's `pool_test_*` hooks (6721-6748) only break
a connection or begin a transaction, so they cannot observe an open.

**F3: The tier claim is unproven, and the 1 ms poll is out of c1's scope.**
c1 says "the same on O0, O1 and O2". Health, reset, replacement and FIFO are
proven only by Core `#Test`s (`DB.jet:6750-6815`) at the default level, and
the receipt case's header says so (lines 6-9). The precedent for the fix is
`Tests/Cases/CoreMathNumeric/core_math_f32_bits_keep_a_signaling_nan_at_every_level.case`,
which runs `jet test {root}/Core/... --filter ...` at each level. The waiter
loop sleeps 1 ms per retry (6371, 6412). That bounds latency, not
correctness, so it is not a c1 defect. A wake-on-release change is a
performance change. It needs a `jet perf` measurement before it is filed as a
criterion.

**F4: A second SQL lexer, and where the one grammar lives (I8, c3).**
`NewApp.jet:203-310` splits statements and words by hand to find DROP and
RENAME. The earlier draft called `Core/DB/Syntax/SQL.jet` "the one SQL
grammar", but the tree has three SQL front ends:
- the grammar, `Core/DB/Syntax/SQL.jet` (SQLite 3.45; `sql_statement_facts` at 1069);
- the kernel, `Core/DB/SQL.jet`, which exports `sql_tokens` and `parse_sql_query` (`Compiler/Prelude/Core.rows:116`) and serves `core.db.query`;
- the engine's own `Core/DB/Engine/Tokenize.jet` and `Core/DB/Engine/Parse.jet`.

The risk preview must come from the grammar, which is what checks `SQL{...}`.
Three facts shape the fix:
- **Home.** The grammar is a source part of `core.db`
  (`Compiler/Prelude/CoreSourceParts.tsv:139`), not a module. JetCLI could
  only reach it by importing `core.db`, which pulls in the engine, `app`,
  `auth` and more (`DB.jet:12-47`) and links them into `jet`. The grammar
  imports only `core.grammar` (`Syntax/SQL.jet:2-6`). Make it its own
  `priv(toolchain)` module, which only Core and the distribution's packages
  reach (`Docs/Spec/spec.md:5093-5098`). `core.db` and JetCLI both import it.
  The alternative, running the preview in the F8 tool child, would make every
  `jet new migration --preview` compile core.db. Recommendation: the module.
  It is internal and needs no ballot.
- **Statements.** `sql_statement_facts` refuses more than one statement
  (`SQL.jet:1104-1105`), but `--up` takes a script
  (`migration_preview_names_data_risk_and_writes_nothing.case:8`). Add a
  script-level risk walk over every `Statement` node that `Script.parse_into`
  produces. Never split the text by hand.
- **Names.** The case expects quotes stripped and the schema prefix kept: it
  writes `"orders"` and expects `` `orders` ``, and it keeps
  `main.legacy_orders` (case lines 8 and 13). The risk record stores the
  unquoted name with its schema prefix, so today's bytes do not change.

Attack: "the case already passes". A passing case does not license a second
mechanism. The hand lexer handles comments and strings only because the
corpus has not yet hit its gaps.

**F5: The `jet db` registry contradicts ratified text and itself (B1).**
- `CLICommands.jet:170` registers `migrate new`, `preview`, `status`,
  `target`, `apply`, `step`, `rollback` and `resume`, with
  `--lock-policy shared|exclusive`. It has no `pull`, `diff` or `plan`
  (D-SQL-SAFETY, D-DB-SCHEMA1). Its `migrate new` duplicates the ported
  `jet new migration` (`:769`).
- D-SQL-SAFETY applies migrations with bare `jet db migrate`, but the
  registry spells apply as `migrate apply`. The ratified spelling outranks
  the registry.
- `migrate resume` is named by no criterion, and an atomic apply leaves
  nothing to resume.
- The unported `db` row (`:753`) and the `repl --console*` rows (`:789-791`)
  name #6418, which is done. E2104 therefore prints `(card #6418)`
  (`Compiler/JetCLI/Source/CLI/Front.jet:561-563`). `repl :rerun` (`:793`)
  stays on #6418 and is outside this card.

**F6: Today's migration declaration cannot be rolled back (c4).** The
`NewApp.jet:406-407` template writes `Migrations/<NNN>_<name>.jet`, whose
function calls `db.migrate(scope, name, steps)`. The version exists only in
the key `001_name`. There is no structured version and there are no down
steps. Rollback needs both. The shape is B1 question 3. The name `Migration`
is already taken by the D-MIGRATION-SHAPE1 `Migration<T>` DSL.

**F7: The ledger records a lock mode the code never takes (c4 receipt
truth).** The earlier draft said `migrate` already runs `BEGIN EXCLUSIVE`.
It does not:
- `migrate` (`DB.jet:6212-6227`) calls `db_begin(scope.state, true)`
  (`:6220`). The `true` is `immediate` (`:4616`), which selects
  `__driver_begin_immediate` (`:4623`), which runs `BEGIN IMMEDIATE`
  (`:6972-6974`).
- The ledger row still writes `lock_mode = "exclusive"` (`:6188`). The
  comment at `:6102` says "one exclusive transaction". The checksum hashes
  `"exclusive"` three times (`:6297`, `:6301`, `:6311`).
- In WAL mode the two forms behave the same. In rollback-journal mode,
  EXCLUSIVE also blocks readers (SQLite source above). So in any non-WAL
  database the receipt claims a lock that was never taken.

The fix has to be deliberate, because the lock string is hashed into the
checksum. Changing it makes `migration_apply` report "checksum changed" for
every migration already applied (`:6161-6162`). Two honest fixes:
- (a) **Record the truth.** Write `lock_mode = "immediate"`, take the lock
  word out of the checksum and step-id inputs, and widen the validator at
  `:6030` (today it accepts only `shared|exclusive`).
- (b) **Take the lock the ledger names.** Run `BEGIN EXCLUSIVE`, with a
  `#Test` that a concurrent reader is refused during apply in
  rollback-journal mode.

Either way the change is a format change. A `#Test` must show what an
existing ledger reports after it. Recommendation: (a) for direct migrations,
since it changes no behavior. The lock vocabulary for versioned migrations
goes into B1. SQLite has no "shared" write transaction, so the registry's
`--lock-policy shared` has no meaning to record.

**F8: Where `jet db` runs, and what that costs.** No compiler package imports
core.db today; `Compiler/JetDriver/Source/Driver/Pipeline.jet:10936` only
names `core.db.sql_row_loop_audit`. The earlier draft got two facts wrong.
- **Precedent.** `Compiler/test.jet` does not launch `core.db.logictest` as
  a child. It imports it (`:13`) and calls `logictest.run` in process
  (`:1527`). `test.jet` belongs to the `compiler` workspace package
  (`Compiler/package.jet`), and `jet test Compiler` runs that package's
  suite in its own child. The other precedent holds: the REPL runs each turn
  through a private child verb (`Compiler/JetCLI/Source/CLI/Repl.jet:80-82`).
- **Cost.** Linking core.db into `jet` costs compiler build time and binary
  size. It does not cost the throughput of compiling user code, so the
  30M LOC/s target is the wrong argument. The cost the draft missed is the
  child design itself: every `jet db` call would compile core.db and its
  engine. That is 74,525 lines under `Core/DB` (12,873 outside the engine
  and 61,652 in `Core/DB/Engine`).

The two designs:
- **Child.** The entry `jet db` builds must live in a named distribution
  package, because `priv(toolchain)` modules are reachable only from Core and
  distribution packages (`spec.md:5093-5098`). A generated file cannot reach
  them. Use a small package under `Compiler/` whose main imports
  `core.db.tool`.
- **Linked.** JetCLI imports `core.db.tool` directly, as `test.jet` imports
  `core.db.logictest`.

Neither is user-visible, so this is an implementation choice, not a ballot.
Decide it on numbers. Measure the cold wall time of
`jet db --query 'SELECT 1'` under the child design with `jet perf`, and
measure the `jet` build time and binary size delta under the linked design.
Record the numbers on the card before building. Either way, the ledger,
console and EXPLAIN logic stay in Core source, so they mean one thing on
every tier and the CLI holds no SQL.

**F9: c6 requires one executor, and the console as drafted had two (B5).**
c6 says "through the one SQL parser and executor", and "projection, aliases
and aggregates use the one SQL kernel". The earlier draft sent typed
CSV/JSON files to `core.db.query` on the kernel (`Core/DB/SQL.jet`) and
database files to the engine (`Core/DB/Engine/*`). That is two executors. A
worker may not narrow c6 to fit, so the choice is an owner ballot.
- **One-executor option.** Load each typed CSV/JSON source, under its
  declared schema and within the byte and row bounds, into an in-memory
  engine database. Run every statement on the engine. This is the sqlite
  `.import` and DuckDB `read_csv` pattern from the sources above.
- **Layering.** #6894 c4 (open) moves `Core/DB/SQL.jet` into the `sql`
  package. After that, a Core module such as `core.db.tool` cannot import
  the kernel at all. So any two-executor design must also move the console
  out of Core. "Whichever lands second migrates the imports" is not enough.
- **Unchanged by this card.** D-DB-SQLKERNEL1=A says the CLI uses "the same
  implementation", and that it "does not authorize a second SQL engine".
  Whether `core.db.query` itself later moves onto the engine is that
  decision's and #6894's question.

**F10: The fact stream needs a site identity that does not exist yet, and a
named runtime seam (c9).**
- **Site identity.** The earlier draft said Jet SQL values "already carry an
  audit site". That holds only for `SQL.raw`.
  - Checked SQL built by `sql_checked` has `audit: None` (`DB.jet:710-723`).
  - Only `SQL.raw` Dynamic values carry `file:line:col` (`:769`), through
    `at: SourceLocation{#caller}` (`:1302`, `:1874`).
  - Internal statements carry the literal site `"core.db"` (`:790`).
  - `#SQLRoute` is a compile-time `Marker` with no runtime site
    (`:842-850`).

  The cheapest design reuses the existing `#caller` mechanism. Add
  `*, at: SourceLocation{#caller}` to each public run method that reaches
  `scope_execute` or `scope_query` (the routes at `DB.jet:2839-3041`), and
  pass it down as the statement's site. That is public API, so it goes into
  B6. The alternative is for sema or SQL lowering to stamp the literal's own
  site into `sql_checked`. That needs no API change, but it is sema work,
  and it keys a statement by where it was written, not where it ran.
  Internal statements count under one reserved `core.db` site, which the
  codec accepts along with `file:line:col`.
- **Records.** Per site: class, calls, rows, errors, total ns and max ns,
  plus the pool receipt counters. At most 256 sites, plus an overflow
  counter. No query text, no bindings, and no hash of the text: a short
  statement's hash falls to a dictionary attack, and `pg_stat_statements`'
  `queryid` is exactly such a hash.
- **Runtime seam.** The game section is not installed by a library. The
  runtime's own `Compiler/JetRuntime/Source/Game.jet:763,804,813` calls
  `observe_game_record`. Core has no `jet.runtime.observe*` import. The seam
  that does exist is `jet.runtime.db`
  (`Compiler/JetRuntime/Source/Public/DB.jet`), a module of `#Import(c) priv`
  runtime bindings that core.db already imports (`Core/DB/Engine/OS.jet:35`).
  A section-6 writer needs:
  - a C export in `ObserveLive.jet` and a row in
    `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet` (beside the
    games row at `:1875`);
  - a `FunctionAddress` row in `Compiler/JetIR/Source/BuildLibrary.jet`
    (beside `rt_observe_raw_games_address` at `:264`);
  - an entry in the runtime-init list (`ObserveLive.jet:698`);
  - `#Import(c) priv` bindings in `Public/DB.jet`.

  core.db installs the writer on its first statement, so programs that never
  touch a database pay nothing.
- **Codec.** There is one codec, in
  `Compiler/JetFoundation/Source/Devtools/LiveSnapshot.jet`. A new
  `JetLiveSnapshot` field (built at `:500`) breaks the hand-built snapshots
  in `Compiler/JetCLI/Tests/LiveInspect.jet:157` and
  `Compiler/JetCLI/Tests/Perf.jet:182`. It also breaks the exact JSON prefix
  in `Compiler/JetDevServer/Tests/LiveInspect.jet:59` unless the field is
  emitted after that prefix. Give the field a default and emit it last, or
  list all three files in the change.
- **EXPLAIN.** Only `EXPLAIN QUERY PLAN`, on a separate connection with
  `PRAGMA query_only = 1` (the engine supports it:
  `Core/DB/Engine/Prepare.jet:1634`). It needs `DB.Read` plus an explicit
  console grant, and it returns plan rows only.

**F11: The app console (c10-c14): what actually blocks remote evaluation,
and a transport that can prove c14.**
- **The blocker is not I9.** I9 forbids an interpreter or a second code
  generator. Compiling a typed snippet through the one pipeline is neither.
  The real blockers are two:
  - Loading new code into a running O1/O2 image. The only resident-swap code
    is the dev server's `NativeSwap.jet`, whose header reads: "No method
    waits for quiescence or performs linker, socket, scheduler or OS
    operations" (`Compiler/JetDevServer/Source/NativeSwap.jet:1-3`).
    Attaching it to a production process would be new.
  - Authority. Arbitrary code inside a live app holds every authority the
    app holds.

  The proposed design is therefore a fixed command set:
  - `request` dispatches through the app's router, `HTTPHandler.handle`
    (`Core/HTTP/Server.jet:292`);
  - `sql` runs on a declared, captured `DBScope` in a sandbox transaction
    that rolls back on close;
  - `call <service>` invokes a declared service.

  At O0 under `jet dev`, the same commands run in memory. Remote evaluation
  stays a ballot option, with these costs stated.
- **Transport and c14.** The earlier draft used a mode-0600 Unix socket in
  `$XDG_RUNTIME_DIR`. A Unix socket has no notion of loopback, so c14's
  "refuses non-loopback" would be vacuous. Core does have Unix sockets with
  peer credentials (`Core/Net/Net.jet:1913`, `unix_peer` at `:2101`).
  `$XDG_RUNTIME_DIR` does not exist on Windows, a supported host
  (`CLICommands.jet:778-779`). A TCP listener on `127.0.0.1:0` or `[::1]:0`,
  with a session token and a TTL, makes c14 provable with existing Core:
  `is_loopback` and `ipv6_is_loopback` (`Core/Net/IP.jet:118`, `:311`).
  - The client refuses a non-loopback attach target before connecting. A
    case step can show that hermetically.
  - The server refuses a non-loopback peer. A Core `#Test` can feed the
    accept guard a non-loopback address at O0, O1 and O2.

  The transport is part of B4.

**F12: Postgres (c15) is a scope move.** D-DB-AUTH-HOME1=A keeps "the SQLite
driver" in core.db. A Postgres wire client needs a driver seam, SCRAM, TLS
and new public surface. c15's own text says "Needs a Postgres client in
core.db". Any option that ships the client elsewhere therefore needs the
owner to amend c15 (B2). A hermetic proof needs an in-repo wire fake, in the
style of the fake APNs server in `Core/App/Push.jet:1018-1088`. A real server
or an external tool would be a proof that skips.

## Owner ballots (raise together)

**B1 D-DB-CLI1: the `jet db` migration surface, reconciled with ratified
decisions.**
- **Q1, the creator verb.**
  - A (recommended): `jet db plan` is the one creator. It writes derived
    steps when records changed, and takes hand steps the derivation cannot
    produce (a data backfill) with `--up`/`--down`. The c3 preview is
    `jet db plan --preview`. Delete `jet new migration` and the registry's
    `migrate new`. D-DB-SCHEMA1 is the later ratification, so A asks the
    owner to retire D-SQL-SAFETY's `diff --name` spelling.
  - B: `jet db diff --name` is the one creator, with the same deletions.
    The owner retires `plan`.
  - C: keep `jet new migration` for hand steps beside `plan` or `diff` for
    derived ones. Two creators of one file format; rejected under I8 unless
    the owner rules hand and derived migrations are different meanings.
- **Q2, where steps live.** Reconcile D-DB-TABLE1's in-source
  `migrate: [steps]` (applied when the table opens) with the reviewed file
  applied by `jet db migrate`.
  - A (recommended): the file is the one source. The D-DB-TABLE1 compile
    error's fix line names the `plan` command instead of a source edit.
  - B: the in-source list is the one source, and `plan` writes into it.
  - C: keep both, each recorded in the ledger. Two mechanisms; I8 attack
    applies.
- **Q3, the declaration shape for version and down steps.**
  - A (recommended): SQL migration files, as D-DB-SCHEMA1's own example
    shows (`migrations/0004_user.sql`), with up and down steps, read through
    the one grammar. No new Jet type.
  - B: a Jet value `DBMigration{version, name, up, down, lock, risk}`. This
    is new public API, and it must show that `Migration<T>` and D-DB-TABLE1
    steps cannot carry the same facts.
  - C: add down steps to D-DB-TABLE1's list.
- **Q4, the rest of the surface.**
  - Bare `jet db migrate` applies to latest (D-SQL-SAFETY).
  - `jet db migrate status|target|step|rollback|preview`, with `--to` and
    `--step`.
  - Delete `migrate resume`.
  - The lock vocabulary is the BEGIN form actually issued (F7). Drop
    `--lock-policy shared`.
  - Console: `jet db [PATH] [--query SQL | --script PATH] [--max-rows N] [--max-bytes N]`,
    stdin, and the dot commands `.tables .schema .plan .stats .export .help .quit`.
- **Q5, criterion ownership.** #4520 c4 keeps `pull`, the creator verb and
  `jet-db.lock`. #6889 c4 builds apply and its receipts once, and #4520 c4's
  "migrate" cites it. Only the owner may move criterion text.
- **Edge cases.**
  - With no down steps, `rollback` is a registered refusal, not a no-op.
  - A checksum that changes after apply is a conflict (c5).
  - A version gap or a foreign target identity is a conflict that names the
    fix.

**B2 D-DB-POSTGRES1: where c15 lives.**
- A: a Postgres client in core.db behind a driver trait. Matches c15's text.
- **B (recommended):** core.db gets only the driver trait and a notify hook,
  and the wire client ships as a first-party `postgres` package. This is the
  Go `database/sql` split that D-DB-AUTH-HOME1 cites. **B requires the owner
  to amend c15**, whose text says "Needs a Postgres client in core.db".
- C: move c15 to its own card.
- Every option needs an in-repo wire fake, so the proof is hermetic.

**B3 D-DB-INSPECT1: the browser inspector's host (c8).**
- **A (recommended):** `jet db PATH --inspect` starts the existing
  JetDevServer `BrowserHost` on `127.0.0.1:0`, with one panel bound to the
  console session. One browser host, loopback only (Datasette's default
  above).
- B: a panel under `jet dev` only.
- C: a standalone server. Rejected: it would be a second HTTP host.

**B4 D-CONSOLE-ATTACH1: the app console (c10-c14).**
- **A (recommended):** `jet repl --console <target>`, matching the existing
  rows, with the F11 command set over the F11 TCP loopback transport. It
  starts read-only. `--sandbox` grants writes inside a transaction that
  always rolls back.
- B: a new `jet console` verb, same design.
- C: compile and run arbitrary snippets in the attached app. This does not
  violate I9 if they compile through the one pipeline. It needs hot code
  loading into a running O1/O2 image, which does not exist outside the dev
  swap protocol, and it grants the snippet all of the app's authority. Not
  recommended for those two reasons.
- Transport sub-question: TCP loopback with a token (recommended; c14
  testable on every host) or a 0600 Unix socket with `unix_peer` checks.
  The socket would need the owner to amend c14's non-loopback clause.
- Edge cases: an expired token, a release build, a non-loopback target or
  peer, and missing authority are each refused and recorded (c14).

**B5 D-DB-CONSOLE-EXEC1: the console's executor (c6).**
- **A (recommended):** one executor, the engine. Typed CSV/JSON sources load
  into an in-memory engine database under their schema and bounds. Fits c6
  as written.
- B: route by source kind, the kernel for typed files and the engine for
  databases. Needs the owner to amend c6's "one SQL parser and executor".
  It also moves the console out of Core once #6894 c4 lands.
- C: move c6 and c7 to their own card until #6894 settles the kernel's home.

**B6 D-DB-MIGRATE-API1: new public core.db names (c4, c5, c9).** Public API
is an owner gate, and none of these is balloted elsewhere:
- `migrations_status`, `migrations_plan`, `migrations_apply` and
  `migrations_rollback`;
- `DBMigrationReceipt`;
- new `DBError` cases for migration conflict and missing down steps. Today
  `DBError` is `Failed|Exists|Denied|Busy|Locked|SnapshotConflict`
  (`DB.jet:264-270`);
- `explain_plan(scope, sql) -[DB.Read]>`;
- the `at: SourceLocation{#caller}` parameter on the public run methods
  (F10), or the sema-stamped alternative.

Options:
- A (recommended): these names, shaped by B1's answer.
- B: keep migrations CLI-only behind `core.db.tool`, and expose only
  `explain_plan` and the site parameter.
- C: expose nothing new, and run everything through `core.db.tool`.

I5: each public name that lands gets a golden example on every tier. That
includes an `explain_plan` example and a fact-stream example, not only a
migration example.

## Cutover list (binding)

1. **The hand SQL lexer.** Delete `jet_cli_new_app_sql_statements`, `_sql_word`,
   `_sql_name_byte`, `_sql_risks` and `_sql_risk` (`NewApp.jet:203-310`).
   Risk lines come from the grammar's script walk (F4). The expected output
   of `migration_preview_names_data_risk_and_writes_nothing.case` stays
   byte-identical unless the grammar finds more risks. Any change is checked
   against the spec.
2. **The grammar module.** Make the grammar a `priv(toolchain)` module:
   - remove `CoreSourceParts.tsv:139`;
   - declare the module in `DB.jet` beside `priv(toolchain) logictest: module`
     (`:51`);
   - re-point `DB.jet:42`;
   - add the `toolchain_only` and `source_module` rows to
     `Compiler/Prelude/CoreUnits.rows`;
   - regenerate `Core.rows` with `jet Tools/Agent/CoreRows.jet --write`.
     Never edit `Core.rows` by hand.
3. **`core.db.tool`.** It needs the same three things:
   - a `priv(toolchain) tool: module` declaration in `DB.jet` (beside `:51`);
   - `CoreUnits.rows` rows (`toolchain_only` and `source_module`);
   - the regenerated `Core.rows`.

   It is a module, not a source part, so it needs no `CoreSourceParts.tsv`
   row. That matches `core.db.logictest`, which has none.
4. **The lock-mode fix (F7).** Update the comment at `DB.jet:6102`, the
   ledger value at `:6188`, the checksum and step-id inputs at
   `:6297-6311`, and the validator at `:6030`. A `#Test` shows what an
   existing ledger reports after the change.
5. **The registry, per B1.**
   - Remove the actions B1 deletes, including `migrate resume` and
     `migrate new`.
   - Add the actions B1 keeps.
   - Flip `db` (`CLICommands.jet:753`) to `ported: true, card: 0` when it
     ports.
   - Delete or re-template `jet new migration` (`:769`, `NewApp.jet:406-407`)
     to B1's shape.
   - Migrate every caller, example and doc.
6. **Retargeting the unported rows.** Until they are ported, `db` and
   `repl --console|--sandbox|--console-ttl` (`:753`, `:789-791`) name #6889,
   not the done #6418. That change, and porting `db`, update these tests in
   the same change:
   - `Tests/Cases/CLIPartsRuntime/help_all.txt:944` (`jet db … #6418`);
   - `Tests/Cases/CLIPartsRuntime/help_lists_commands_by_frequency_rank.case:14`
     (asserts db is absent from help);
   - `Tests/Cases/CLIPartsSurface/every_failed_json_command_prints_one_status_envelope.case:272-281`
     (expects E2104 from `jet db --json`);
   - `Tests/Cases/Repl/repl_unbuilt_forms_refuse_naming_their_card.case:14,18`
     (`(card #6418)`).
7. **The bare-migrate case.** If B1 changes the apply spelling,
   `Tests/Cases/CLIPartsSurface/every_moved_bare_action_is_e2101_in_human_and_json_modes.case:58-64`,
   which pins `jet db migrate`, changes with it.
8. **The kernel.** Whatever B5 decides, the console never imports
   `core.db.sql` from a Core module after #6894 c4 lands.

## Proof map

Every command is `jet test Compiler --profile cases --filter <f>` unless
noted. Filters for c10-c14 are quoted from the criteria. All others are
proposed by this review.

| c | Filter or proof | Tiers |
|---|---|---|
| 1 | `DB/pool_` (the existing receipt case, plus a new `pool_health_reset_replace_and_fifo_match_on_every_tier.case` that runs `jet test {root}/Core/DB/DB.jet --filter "pool "` at -O0, -O1 and -O2 with identical stdout) | O0/O1/O2 |
| 2 | `CLI/jet_db_help` | CLI |
| 3 | `DB/migration_preview` (re-run after cutovers 1-2) | CLI |
| 4 | `DB/migration_apply_receipts` (a failed step leaves `PRAGMA table_info` unchanged and writes no ledger row; each receipt's `lock_mode` equals the BEGIN form issued) | O0 runner |
| 5 | `DB/migration_conflicts`, plus a `--profile ui` snapshot for each new code (never reuse E2105) | human and `--json` |
| 6, 7 | `SQL/console_sources`, `SQL/console_inspect` | O0 runner |
| 8 | `SQL/inspector_loopback` | after B3 |
| 9 | `DB/explain_facts` (asserts no template, binding or credential bytes in the snapshot), plus golden examples for `explain_plan` and the fact stream | O0/O1/O2 |
| 10-14 | `Console/attach_`, `Console/services_and_resources`, `Console/router_dispatch`, `Console/sandbox_transaction_rollback`, `Console/guards_`; ui `console_attach_failure`, `console_guard_`. c14 includes a non-loopback target refused by the client and a Core `#Test` of the server's peer guard | after B4 |
| 15 | `WebApp/live_query_invalidation_through_postgres_notify`, with an in-repo wire fake | after B2 |

The close gate for each batch is the feature proofs above, a repo-wide
`jet check --keep-going`, and `jet test Tests/Guards`, all on the
batch compiler with zero new failures.

## Work units and the files each must touch

These are the design's file footprints. They are not a schedule. Two units
that both edit `Core/DB/DB.jet` cannot run at once.

- **Pool (c1).** `Core/DB/DB.jet:6324-6815`; the new tier case;
  `Examples/Data/Database/DBPool.{jet,out}` only if its output changes. Fixes
  F1 and F2 on both the claim path and `pool_replace_one`. The reserve and
  settle split from F2 is the test hook. The 1 ms poll is out of scope (F3).
- **Grammar risk facts (c3).** `Core/DB/Syntax/SQL.jet`; `DB.jet:42` and the
  module declaration near `:51`; `CoreSourceParts.tsv:139`; `CoreUnits.rows`
  and the regenerated `Core.rows`; `NewApp.jet:192-310` and its `use` block;
  the preview case only if the grammar finds more risks. Covers cutovers 1
  and 2.
- **Fact transport (c9, part 1).** `Compiler/JetRuntime/Source/ObserveLive.jet`
  (writer, install word, runtime-init list at `:698`);
  `Compiler/JetRuntime/Source/Public/DB.jet`; `RuntimeCExports.jet` (near
  `:1875`); `BuildLibrary.jet` (near `:264`); `LiveSnapshot.jet`;
  `Compiler/JetDevServer/Source/LiveInspect.jet`. If the new field is not
  defaulted and emitted last, also `Compiler/JetCLI/Tests/LiveInspect.jet`,
  `Compiler/JetCLI/Tests/Perf.jet` and `Compiler/JetDevServer/Tests/LiveInspect.jet`.
  The codec accepts `file:line:col` or the reserved `core.db` site.
- **core.db migrations and the fact producer (c4, c5, c9 part 2; after B1 and
  B6).** `DB.jet:5974-6322` (ledger and migrations, including the F7 fix);
  `scope_execute` and `scope_query` (`:5431`, `:5485`); the public run
  methods at `:2839-3041` for the site parameter; the `DBError` enum
  (`:264-339`); and golden examples for migrations, `explain_plan` and the
  fact stream.
- **`core.db.tool` (c6, c7; after B1 and B5).** New `Core/DB/Tool.jet`; the
  `priv(toolchain) tool: module` declaration in `DB.jet` near `:51`;
  `CoreUnits.rows` and the regenerated `Core.rows`;
  `Tests/Cases/SQL/console_sources*` and `console_inspect*` with their
  fixtures. Parses SQL only through the grammar and executes only as B5
  decides.
- **The `jet db` front (c2, c4, c5; after the two units above).**
  - New `Compiler/JetCLI/Source/CLI/DB.jet`, plus one `"db" ->` arm in
    `Compiler/JetCLI/Source/CLI/Front.jet` (near `:3735`).
  - `Compiler/JetFoundation/Source/Registry/CLICommands.jet:164-172`, `:753`
    and `:789-791` (not `:792-793`). This is a JetFoundation edit, not a
    JetCLI one.
  - The F8 host package, if the child design wins.
  - New codes in `Compiler/Prelude/Diagnostics.jet`, with their `Tests/UI/`
    snapshots.
  - `Tests/Cases/CLI/jet_db_help*`, `Tests/Cases/DB/migration_apply_receipts*`
    and `migration_conflicts*`.
  - Every test in cutovers 6 and 7.
  - Receipts go to `.jet/db/<target>/<sequence>.receipt`.
- **Inspector (c8; after B3).** New
  `Compiler/JetDevServer/Source/Canvas/DBPanel.jet` and the `BrowserHost`
  route row.
- **App console (c10-c14; after B4).** The F11 command set in Core, the
  transport, and `jet repl --console`.
- **Postgres (c15; after B2).** Follows B2, with an in-repo wire fake in the
  case fixture.

## Corrections to the earlier draft

- It said `migrate` runs `BEGIN EXCLUSIVE`. It runs `BEGIN IMMEDIATE`, and
  the ledger misrecords the lock (F7).
- It said Jet SQL values carry an audit site. Only `SQL.raw` values do (F10).
- It said core.db installs section 6 "the same way game records install
  section 5". The runtime itself writes game records, and the Core seam is
  `jet.runtime.db` (F10). Its transport footprint also missed four runtime and
  registry files and three test files.
- It called `Syntax/SQL.jet` "the one SQL grammar"; there are three SQL front
  ends (F4). It sent c6 to two executors (F9).
- It had JetCLI `use` a `core.db` source part. That would link core.db into
  `jet`, which its own argument for keeping core.db out of `jet` ruled out.
  Its preview design would also have broken multi-statement input and
  today's bytes (F4).
- It said `Compiler/test.jet` launches `core.db.logictest` as a child. It
  imports it in process (F8).
- It cited the 30M LOC/s compile target against linking core.db into `jet`.
  Linking costs build time and binary size, not user compile throughput (F8).
- It called the engine "~75k lines". The engine is 61,652 lines; 74,525 is
  all of `Core/DB` (F8).
- It ignored D-DB-SCHEMA1, D-DB-TABLE1 and #4520 c4, and balloted a
  `DBMigration` type against them (ratified-decisions section, B1).
- It added `explain_plan`, the `migrations_*` functions,
  `DBMigrationReceipt` and new `DBError` cases without a ballot (B6).
- It rejected remote evaluation as an I9 violation; the real blockers are hot
  loading and authority (F11).
- Its Unix-socket transport made c14's loopback clause vacuous and did not
  work on Windows (F11).
- Its B2-B put the Postgres client outside core.db without saying c15 must be
  amended (F12, B2).
- It said "no version" where the template encodes one in the key (F6).
- It called the ledger "schema only" when `ledger_drift` already handles
  versioned rows (verdict table).
- It cited the console rows as `789-793`, which includes the unrelated
  `repl :rerun` row (F5).
- It named prior-art systems without sources.
