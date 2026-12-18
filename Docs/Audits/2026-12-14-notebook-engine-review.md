# Notebook as a local app (#6922): pre-build design review (2026-12-14)

- **Card:** #6922, Epoch G2. Title: "A notebook becomes a local app: `jet notebook --app` serves cells and controls from the running kernel, with isolated tabs and live edits". Phase planning, P3, `blockedBy` empty, no decisions attached, 14 open criteria. c5–c13 moved here from closed #6619 c1–c9.
- **Tree:** `dev` at `743ace5c7a0` (Batch-21). Every file:line below was read at that commit.
- **Method:** read-only. I read the card, #5931, the binding rulings, the source, the registry, the cases and `Tests/known-failing.tsv`, plus the marimo and Streamlit docs named in §2. I built nothing, ran no test or case, and wrote nothing to git or Tower.
- **Guard command:** every guard step below is `jet test Tests/Guards`. AGENTS.md's close gate names a `guards` profile of `jet test Compiler`, but the test profiles in `Compiler/package.jet:108-162` include no `guards` profile, and `Tools/Agent/Land.jet:57` runs `jet test Tests/Guards`.

## 0. Verdict

**Build, but not as the card spells it, and not in the card's order.**

1. **The command conflicts with two ratified rulings.**
   - c1 and c4 say `jet notebook --app`. D-DX-APPFROMSCRIPT1=A ("`jet dev` serves the app") puts an app selection in the existing development host: `jet dev report.jetnb --app totals`, with `--share lan` for other binds. It rejected a separate app command because that command duplicates the browser lifecycle and the reload owner.
   - The registry already has unported `dev --app` and `dev --share` rows, owned by #5931 (`Compiler/JetFoundation/Source/Registry/CLICommands.jet:842-843`).
   - D-NOTEBOOK-SURFACE1=D fixes the editor surface:
     - plain `jet notebook PATH` serves the browser client on loopback;
     - the bearer token travels in the URL fragment;
     - a non-loopback bind needs `--bind` plus `--auth-file`.
   - The registry instead ships a `--token` flag (`CLICommands.jet:1174`, help "With notebook/dev"), shared by the unported `notebook --token` form (`:759`, card 6922) and the unported `dev --token` form (`:860`, card 5931). The browser cases pass the secret on argv, where any local user can read it from the process list.
   - Rulings outrank card text, so no new ballot is needed. Only the owner can amend the c1–c4 wording; neither the orchestrator nor a worker rewords a criterion.
2. **The app host does not exist yet.**
   - `web_host_new` (`Compiler/JetDevServer/Source/WebHost02.jet:21`) has no caller in the tree.
   - `jet dev` refuses `--app` and `--share` (`Compiler/JetCLI/Source/CLI/Front.jet:3683-3684`).
   - So c1–c4 depend on #5931 c3, c4, c6 and c11, and #5931 c11 restates the same ruling. The card records no blocker.
3. **The kernel breaks per-tab isolation before any server exists.** Fix these first. Each is a defect against a ratified rule or invariant:
   - **K1 – shared outputs.** Outputs and the output cache live in the shared document. They are keyed by a closure key that does not include control values (`Notebook.jet:84,102,1176-1188,1253-1263`). Two tabs with different slider values would read each other's output: a c2 failure.
   - **K2 – effect guessing before the first run (I3).** Before a cell has run, the reactive hold decides whether it is effectful purely by matching source substrings: `jet_cli_notebook_may_effect` (`Notebook.jet:922-927`) over `JET_CLI_NOTEBOOK_EFFECT_MARKERS` (`:43`), called from the hold at `:902`. After a run, `jet_cli_repl_has_effect` (`Repl.jet:1490-1493`) already ORs in the sema-derived `non_io_effects` (from `entry_effects`, `Repl.jet:727-730`) and any stdout/stderr, and adds a textual check only on top. So an imported effectful helper escapes only the first-run hold; it is not treated as pure forever. The I3 defect is the pre-run classification: sema already has the facts before the run.
   - **K3 – effects replay (by reading).** Every turn recompiles and re-executes all accepted statements (`Repl.jet:571-606`, push at `:1831`). An earlier `write`, `print` or network call therefore runs again on every later turn. That contradicts D-FE-REPL-RERUN1=A: effectful turns pause for confirmation. With N tabs the effects run N times.
   - **K4 – sniffed HTML.** The output type is guessed from the printed text: anything that starts with `<div` becomes `text/html` (`Notebook.jet:1121-1136`). Printed user data turns into live markup the moment a browser renders it.
   - **K5 – fake identity, reused code (I4).** Reconnect authority is the constant `sha256_hex("headless")` (`Notebook.jet:829`). A mismatch reports E2104, which is the generic "command input" code, also reused for "no such cell" and "nothing pending" (`Notebook.jet:842`).
4. **Order.**
   - **Stage 1:** kernel split and fixes K1–K5, plus stdin delivery (the `first_hour` row).
   - **Stage 2:** the browser editor server on the dev server's existing auth code. This closes the two browser-matrix rows and c8.
   - **Stage 3:** app mode inside `jet dev`. It starts after #5931's host is wired and the criteria are amended.
   - **Last:** the Jupyter adapter (c11) and the marimo measurement (c13).
5. **c13 is at risk.**
   - Each edit costs a check, a native link, a process spawn and a replay of the whole history: O(history) per turn.
   - marimo reruns only the affected cells, in a process that is already running.
   - Measure with `jet perf` before anyone promises the win. Record the numbers; under G7 policy they do not gate.

## 1. Grounded current state

### 1.1 Criteria against the tree

|#|Criterion (short)|Proof named on card|State at `743ace5c7a0`|
|---|---|---|---|
|c1|`jet notebook --app` loopback server renders outputs, layouts and controls from the running kernel; no second evaluator|`notebook_app_serves_cells`|No case. No HTTP server: `--bind` refused at `Notebook.jet:222`. Spelling conflicts with D-DX-APPFROMSCRIPT1.|
|c2|Two tabs: separate typed state, callbacks in fixed order, independent reset and reconnect|`notebook_app_tabs_are_isolated`|No case. One kernel holds one `JetCLIReplSession` (`Notebook.jet:194-214`). Outputs are shared (K1).|
|c3|`jet dev` edits update the app, keep same-type state, name the reason for a reset or stale output|`notebook_app_dev_keeps_state`|No case. `jet dev x.jetnb` is not routed (`Front.jet:1098-1116` knows `.jetnb` only after `run` and `build`). The dev host already has `LiveValueFact{value_id,type_identity,disposition,reason}` (`Compiler/JetDevServer/Source/Session.jet:44-49`).|
|c4|Loopback unless sharing is asked; machine-readable receipt (bind, sharing, data reads, trust grants)|`notebook_app_receipt`|No case. The dev host binds `127.0.0.1` (`WebHost.jet:35`). No `Net.Listen` leaf exists (`Core/Effects/Providers.jet:67-83` has Net with Read, Add and Replace).|
|c5|Pure dependents rerun; effectful ones held|`Notebook/shared_session_identical_stale_rules_across_clients`|Built. The pre-run hold uses text markers (K2); dependency edges use lexer tokens (`Notebook.jet:1266-1309`). Case exists; not run here.|
|c6|Typed-argument control|`Notebook/notebook_typed_argument_control`|Built for Int, Float, Bool and String (`Notebook.jet:46,647-674`). Case exists; not run.|
|c7|Delete scrubs bindings|`Notebook/notebook_declarations_are_file_wide_but_state_cells_stay_ordered`|Built: delete resets the session. Case exists; not run.|
|c8|Reconnect needs identity plus authority; registered error|`Notebook/headless_protocol_interrupt_stdin_debug_perf_and_clients`|Authority is a constant; the error is generic E2104 (K5).|
|c9|MIME attached, imports quarantined, export loss reported|`Notebook/jetnb_cache_merge_ipynb_and_jet_export_never_hide_loss`|Quarantine and loss reporting are built. MIME is sniffed (K4). `grant` is refused (`Notebook.jet:437`), so D-NOTEBOOK-TRUST1 grants have no path.|
|c10|`.jetnb` holds source only|filter `jetnb`|Built per the cases; not run.|
|c11|Jupyter kernel runs 3 cells under `jupyter nbconvert --execute`, else SKIP-HOST|`Notebook/jupyter_kernel_runs_three_cells`|No case. No `notebook kernel` or `install-jupyter` row in the registry. No ZMQ/ZMTP code anywhere; the only Jupyter text is ipynb export metadata (`Notebook.jet:1843`).|
|c12|Run and build match cell order; 20/20 corpus reruns|`Notebook/run_and_build_match_cell_order`, `notebook/corpus_reruns_identically`|`jet_cli_notebook_program` (`Notebook.jet:1868-1886`). Cases exist; not run.|
|c13|Committed `Docs/Audits` measurement: Jet beats marimo on a 10-cell edit|measurement|None.|
|c14|4 known-failing rows pass|rows|The tsv has 3 rows for this card: 131 chromium, 132 firefox (`--bind` not built), 133 `first_hour` (stdin queued, never delivered). `notebook_cli_headless_journey_uses_production_session` has no row. Its pass state was not verified.|

### 1.2 Rulings that bind the design

Several of these are archived on Tower (`retiredAt` set) with `supersededBy: null`. An archived ruling that nothing supersedes still binds.

- **D-DX-APPFROMSCRIPT1=A (ratified 2026-09-04; archived, still binding).**
  - One live source session in the existing dev host, with shared reload and reconnect.
  - The host calls the existing notebook kernel or a checked function. Each client gets its own inputs and state.
  - Loopback needs no sharing authority. Any other bind needs an explicit capability plus a receipt.
  - Example output: `local: http://127.0.0.1:4040`, `client a: session 1`, `client b: session 2`; with `--share lan`, `authority: Network.Listen approved`.
- **D-NOTEBOOK-SURFACE1=D (ratified 2026-07-10; archived, still binding).**
  - `jet notebook PATH` serves on loopback, with the bearer token in the URL fragment. A non-loopback bind needs `--bind` plus `--auth-file`.
  - The first-party client is assembled from shared Canvas and Studio protocol components: one renderer and one trust engine.
  - `jet canvas PATH --view=notebook` is a lens on the same session.
  - The kernelspec `jet notebook kernel --connection {connection_file}` is an enforcing projection: in foreign clients stale turns are recomputed and effects are confirmed through `stdin_request`.
- **D-NOTEBOOK-TRUST1=D (ratified 2026-07-10; archived, still binding).**
  - Passive content is sanitized. Active content runs in an opaque-origin sandbox with no capabilities; widgets that ask for nothing render without a prompt.
  - Grants that do ask for capabilities live in the `jet trust` graph, keyed by hashes, and any edit revokes them.
- **D-DX-CELLS1=A (ratified 2026-09-04; archived, still binding).**
  - The closure graph owns dependencies. Pure descendants rerun; effectful cells need confirmation or stay stale.
  - Deleting a cell removes its bindings first. Reconnect needs matching source, build and authority identity.
  - Stated cost: "a live kernel keeps bounded state".
- **D-FE-REPL-RERUN1=A (ratified 2026-07-08; archived, still binding).** A rerun rebuilds state from the chosen turn forward. Pure turns replay on their own; effectful turns pause with a replay plan.
- **D-REPL-FAIL1=A (ratified 2026-10-07).** Earlier bindings survive a failed step, and a fatal stop says which bindings were lost. Its technical text describes published session slots, not a replay.
- **Dev server.** The owner's 2026-11-09 ruling, recorded in #5931's body, overrides D-DEVSERVER1=A: finish the JetDevServer port (#5931).

### 1.3 Kernel anatomy

- **CLI front.** `jet_cli_notebook_plan` (`Notebook.jet:220-235`) refuses `--bind` and `--token`. Every other spelling runs `jet_cli_notebook_run` (`:239-284`), a JSONL loop on stdin over one `JetCLINotebookKernel`. So plain `jet notebook PATH` is headless today, against D-NOTEBOOK-SURFACE1.
- **Protocol.** Commands go through `jet_cli_notebook_handle` (`:299-441`). `grant` and `rerun` return "not built … (card #6922)" (`:437`). The client names first-party, canvas, lens and jupyter are labels only (`:445-451`).
- **State.**
  - `JetCLINotebookDoc` holds the cells, each with its `output` (`:84`), plus a shared `cache` (`:102`).
  - The closure key (`:1253-1263`) hashes policy, environment and the ordered closure sources. It does not include control values or the session.
  - `jet_cli_notebook_store` and `jet_cli_notebook_visible` (`:1153-1188`) trust that key alone.
- **Effects.**
  - Before a cell has run, the hold (`:902`) calls `jet_cli_notebook_may_effect` (`:922-927`), which searches the cell text for `print(`, `io.`, `fs.`, `net.`, `write(`, `random(`, `clock(` and similar. A user function named `save_total` is held as effectful; `Files.write` reached through an imported helper is not held on its first run.
  - After a cell has run, `jet_cli_repl_has_effect(source, stdout, stderr, k.session.last_turn_effects)` (`:1063`) marks it effectful when sema's non-IO `entry_effects` were present or the run printed anything, plus a textual check. From then on the imported helper is caught.
- **Engine.** `Compiler/JetCLI/Source/CLI/Repl.jet`.
  - Each turn emits one program that replays every accepted statement (`:571-606`).
  - The program is built as an `X64Executable` (`:678-760`) and run in a child (`jet_cli_repl_run_child`, `:1227`).
  - The child's stdin carries only the binary path, so protocol `stdin` lines never reach the cell program (row 133).
- **Run and build.** `jet_cli_notebook_program` compiles the notebook as one program. That function is the right base for app mode, because it is already the one meaning `jet run` and `jet build` use.

### 1.4 Dev host anatomy

- **Package direction.** `Compiler/JetDevServer` is a dependency of JetCLI (`Compiler/JetCLI/package.jet:29`). The reverse is impossible, so the dev host cannot import the notebook kernel.
- **WebHost.**
  - `web_host_bind` (`WebHost02.jet:63`) uses the application port range and serves on `core.http.server`.
  - `web_host_authorized` (`WebHost03.jet:298-337`) accepts GET and POST only. It checks Host and Origin against an allowlist, checks `sec-fetch-site`, and compares a Bearer or `session` secret in constant time.
  - This is the code to reuse against DNS rebinding and cross-site requests.
  - The listener's routes are a `core.web` App today (`WebHost03.jet:4-32`, `web_host_app`). The web-layer move rewrites them onto `core.http.server` (§5.7).
- **Resident session.** `ResidentDevSession` (`Session.jet:284+`) is shared by the canvas, app, terminal, editor and native hosts. It carries:
  - `clients: [String:Int]`, a presence map: `SESSION_MAX_CLIENTS` is 256 (`Session.jet:19`) and `SESSION_CLIENT_TTL_MS` is **160** (`:21`). `expire_clients` (`:389-396`) drops any client not seen in the last 160 ms, so the map counts clients that are polling right now. It is not a session lifetime;
  - `LiveLineage{protocol,session_id,source_id,build_id,revision,world_id}`;
  - `live_values: [LiveValueFact]`, rendered by `Compiler/JetCLI/Source/CLI/LiveReport.jet:30,64`;
  - `Receipt{kind,status,before,after,client,output,live}`.

### 1.5 Surface and tests

- **Registry.**
  - Usage line: `notebook [<file.jetnb>] [--protocol]` (`CLICommands.jet:437-443`).
  - Unported forms: `notebook --bind` and `notebook --token` (`:758-759`, card 6922); `dev --app` and `dev --share` (`:842-843`, card 5931); `dev --token` (`:860`, card 5931).
  - Flags: `--bind` (`:1173`), `--token` typed authority, help "With notebook/dev" (`:1174`), `--app` (`:1157`), `--share` (`:1158`).
  - `Compiler/JetCLI/Tests/CommandSettings.jet:182` lists `"--token"` among the flags that grant permissions.
  - There is no `--auth-file`, no `notebook kernel` and no `install-jupyter`.
- **Help snapshot.** `Tests/Cases/CLIPartsRuntime/help_all.txt` prints the registry: the usage line at `:65` and the unported `notebook --bind` and `notebook --token` rows at `:948-949`.
- **Browser cases.**
  - They start `jet notebook … --bind 127.0.0.1:{free-port} --token notebook-browser-test-token`, poll `/health`, then drive `Tools/WebTest/Notebook/Acceptance.jet` over BiDi.
  - The page contract is the title "Jet notebook" plus fixed element ids (`#cells`, `#stdin`, `#interrupt`, `#save`, `#merge`, `#export-ipynb`, …) and status strings.
  - That contract binds the Stage 2 client.
- **Headless cases.** Every headless `Notebook/` case already passes `--protocol`.
- **`first_hour`.** It expects stdin `Ada` to reach the cell and `notes.txt = "Ada"`.

## 2. Strongest existing solutions

|System|Mechanism|Take|Reject|
|---|---|---|---|
|marimo `run` (docs.marimo.io/guides/apps, /cli, read this session)|Read-only app from a notebook. Outputs stacked vertically with code hidden by default; `--include-code`. Layout metadata lives in a separate `layouts` folder. `--token`, `--token-password-file`, `--session-ttl`, `--watch`.|Default layout is document order with code hidden. Secret read from a file. Idle TTL per session. Watch reloads.|A layout side file: it breaks c10 (source only) and adds a format, so it would need a ballot.|
|Streamlit (docs.streamlit.io config.toml, read)|Reruns the whole script per interaction; per-session `session_state`. `server.address` unset by default, which per the docs listens on all interfaces. `runOnSave` off by default; XSRF protection on.|XSRF and Origin checks as the default.|Rerunning everything per click. Binding beyond loopback by default.|
|Voilà, Shiny for Python, PlutoSliderServer|Commonly one kernel or reactive session per connection; Pluto forks state per bond. *Not re-read this session.*|Per-connection session as the unit of isolation.|A second kernel implementation for app mode.|
|Jupyter messaging protocol|ZMQ sockets and HMAC-SHA256 signed frames from a connection file. *Not re-read this session.*|The c11 adapter speaks it as a projection.|Linking libzmq: I6 forbids an external dependency without an owner ruling.|
|Jet's own dev host (`Compiler/JetDevServer`)|Loopback WebHost, constant-time secret, Host/Origin allowlist, client presence map with TTL, `LiveValueFact` dispositions, receipts.|All of it (I8: one host, one auth, one receipt shape).|Building a second HTTP server in JetCLI that has its own auth.|

## 3. Unified architecture

### 3.1 One kernel, two views, one host

- **One engine.** `JetCLINotebookKernel` is the only evaluator. Both views drive it through the existing protocol reply function: the HTTP handler carries one protocol line per POST. That satisfies c1's "no second evaluator" and I9.
- **Editor view** (D-NOTEBOOK-SURFACE1):
  - `jet notebook PATH` serves the first-party client on loopback.
  - `--protocol` keeps the headless JSONL loop.
  - `--bind ADDR --auth-file FILE` is the only route off loopback.
- **App view** (D-DX-APPFROMSCRIPT1):
  - `jet dev PATH.jetnb --app FN [--share lan]` adds an app selection to the WebHost from #5931.
  - The dependency direction stays JetCLI → JetDevServer. JetDevServer declares a small kernel trait (open, client session, control, command, edit, receipt facts). JetCLI implements it with the notebook kernel and hands it in.
  - The other option is moving the REPL engine and kernel into a package under both (`Compiler/JetRepl` holds only input code today). It is cleaner but means moving about 4,800 lines of `jet_cli_*` code. Defer it.
- **Auth.** Both views use `web_host_authorized`. The secret comes from a random value delivered only in the URL fragment (loopback) or from `--auth-file`, never from argv or logs.
- **Serving.** The editor server answers through `core.http.server` directly, never through a `core.web` App. That keeps it off the caller list of the web-layer move (§5.7).

### 3.2 Split shared document from per-client session (fixes K1, serves c2)

- **Shared:** `NotebookDoc` holds cell sources, stable IDs, the dependency graph, control specs and conflicts.
- **Per client:** `NotebookClientSession` holds client ID, control values, REPL session (statements and bindings), executed set, pending set, stdin queue, outputs and a sequence counter.
- **Cache key:** closure key + digest of the client's control values + digests of upstream outputs. This key replaces the bare closure key in `store` and `visible`, so stale and live are computed per client.
- **Shared cache entries** are allowed only when the full key matches. Two tabs with equal inputs may then share a pure output, and tabs with unequal inputs never can.
- **Bounds:**
  - Client count: at most `SESSION_MAX_CLIENTS` (256) notebook client sessions; client 257 is refused with a registered code.
  - Idle lifetime: a separate notebook bound, **not** the dev host's 160 ms presence TTL, which would reset a tab after 160 ms without a poll. Each client session holds a lease renewed by every request from that client, and the page sends a heartbeat every 30 s while it is open. The lease expires after **10 minutes** without a request (`NOTEBOOK_CLIENT_IDLE_MS`, a private constant in the session registry). Ten minutes is far above the heartbeat period, including the once-a-minute timer throttling browsers apply to hidden tabs, so an open tab is never evicted. A closed or crashed tab frees its REPL history and outputs within a bounded time. The worker may tune the value, and the receipt records it.
  - Reset reason: an expired session is dropped. The client's next request gets a fresh session and a `LiveValueFact` with disposition `reset` and reason "client idle for more than 10 minutes; session state was released". A reset is never silent.
  - Size: a per-session output cap, and a byte cap on stdin and output.
- **Callbacks:** a per-client FIFO with a sequence number each. The server applies requests in strict sequence order and rejects duplicates, with one turn in flight per client. A global worker budget bounds parallel compiles. Reset drops the session; reconnect re-checks identity for that client only.

### 3.3 Effects come from sema (fixes K2, I3)

- Before a cell runs, the kernel checks it (the REPL already reads `result.entry_effects`). A cell is effectful when its checked entry effects contain any leaf other than allowed pure ones. This replaces the textual pre-run hold at `Notebook.jet:902`.
- Delete `JET_CLI_NOTEBOOK_EFFECT_MARKERS`, `jet_cli_notebook_may_effect` and the text half of `jet_cli_repl_has_effect` in the same change (greenfield). `jet_cli_repl_has_effect` keeps its sema and output inputs, so its callers change with it: `Repl.jet:2136`, `Repl.jet:2503`, `Notebook.jet:1063`, and the test `Compiler/JetCLI/Tests/ReplRecoveryAndTurns.jet` (import at `:29`, assertions at `:268-271`).
- Dependency edges should also come from resolved names in sema, not lexer identifiers. Name this as a follow-up criterion; c5 does not require it.

### 3.4 Effects never replay implicitly (fixes K3)

- **Rule:** a statement whose cell is effectful runs once, when confirmed, and is never re-executed by a later turn's replay. This is D-FE-REPL-RERUN1 as written.
- **Design, inside existing rulings:**
  - A resident child per session that keeps published slots across turns, which is the model D-REPL-FAIL1 describes.
  - Until that exists, a replayed program must skip the effect statements and rebind their results from the values recorded when they ran. That shortcut works only for `#Codable` results. Any other effectful binding is marked "held: rerun to rebuild", never silently re-executed.
- **Probe P1 first.** In `jet repl`, run `Files.write("p1.txt", "x")`, then `1 + 1`, and check whether the file is written twice. Card the result on the REPL's owning card. It affects `jet repl` as much as notebooks.
- **App mode:**
  - Effectful cells run once in the owner's session (the editor or the console that started `jet dev`) and publish values that clients can read.
  - An app function whose closure contains effects shows a per-client "confirm" control, and that confirm is never replayed.

### 3.5 Live edits (c3)

1. The dev watcher sees the `.jetnb` change.
2. `NotebookDoc` diffs the cells by stable ID.
3. For each client session:
   - Controls keep their value when the same function and argument exist with the same checked type.
   - Replay prefixes keep running when their cells did not change and the binding types after the recheck are identical (`JetCLIReplBinding.ty`).
   - Everything else resets or goes stale.
4. Each decision is reported as a `LiveValueFact`:
   - `value_id` is `cell/binding`;
   - `disposition` is `kept`, `reset` or `stale`;
   - `reason` is, for example, "type of `rate` changed from Int to Float" or "effectful cell held; confirm to run".
5. The rows use the dev host's existing value-fact JSON and `LiveReport.jet`.

This needs no native hot swap (#6625), so it means the same thing on every tier where the kernel runs.

### 3.6 Layout, rendering and trust (c1, c9; fixes K4)

- **Layout:**
  - The default is document order with code hidden and markdown rendered (marimo's default).
  - For a programmatic layout, the app function returns a `UINode` and the server renders it with `html.node` / `UIPreviewRegistry.render_html` (`Core/UI/UI.jet:143-145,245`).
  - No layout file and no new markers. Either would need a ballot.
- **MIME from the value type:**
  - `String` → `text/plain`, always;
  - `UINode` → `text/html` produced by escaping `html.node`;
  - SVG and table values come from their typed renderers.
  - Delete the prefix sniffing in `jet_cli_notebook_bundle_for`.
- **Active content** renders only in the D-NOTEBOOK-TRUST1 opaque-origin sandbox under a strict CSP.
- **`grant`** writes through `jet trust`, the existing graph, and an edit revokes it. Quarantined imports stay plain text.

### 3.7 Receipt and sharing (c4)

- **Format.** One JSON object, printed on start with `--json` and in human form otherwise. It reuses the dev host's `Receipt` and `LiveLineage` shapes, and its schema goes in `Docs/Spec/Reference/cli.md`.
- **Fields:**
  - `bind`, `port`, `share` (`loopback` or `lan`), the Host and Origin allowlist;
  - `source_id`, `build_id`;
  - `authority`: the invocation grant used, or `none` on loopback;
  - `data_reads`;
  - `trust_grants`: rows from the `jet trust` graph for this notebook;
  - `client_idle_ms`: the notebook idle bound (§3.2).
- **Data reads.**
  - The floor is static: the union of each cell's checked read leaves (Files.Read, Net.Read, …).
  - Paths are added when the effect-provider seam can record them in the child. That capability is **not verified**, so the c4 proof must say which of the two it shows.
- **Sharing.**
  - `--share lan` requires an invocation grant on the existing `Net` root, a mandatory secret, and an allowlist widened to the bound address.
  - The ruling's "Network.Listen" names an effect that does not exist. Mapping it to `Net` adds no concept; a Listen leaf would need a ballot (B2).

### 3.8 Tiers

- **Kernel turns.** They compile through the stock O0 path; `jet run` and `jet build` of the notebook use `jet_cli_notebook_program`. c12 is already the equality proof between them.
- **Browser client.** It only renders and sends protocol lines, with no evaluation in JS. It is a host-language asset like the editor extensions.
- **Web tier.** It does not apply to a server-side kernel; record that as "not applicable" in each proof.

## 4. Attack matrix

|#|Claim|Attack|Evidence|Mitigation|Proof|
|---|---|---|---|---|---|
|A1|Tabs are isolated|Tab B sees tab A's output after A moves a slider|Cache key without inputs (`Notebook.jet:1253-1263,1176-1188`); output stored on shared doc cell (`:84`)|§3.2 per-client session and input-keyed cache|`notebook_app_tabs_are_isolated`: two clients, different control values, outputs differ, state JSON differs|
|A2|Isolation|Tabs share the world: one tab's file write is read by another|Isolation covers session state only|The receipt and docs say "state isolation, shared world". Effects confirmed per client.|Case asserts the confirm prompt on tab B for an effectful cell confirmed on A|
|A3|The pre-run hold is sound|Before its first run, `save_total(x)` is held as effectful, and `helpers.dump()` reaching `Files.write` runs unheld. After that run, `non_io_effects` catches the helper.|Pre-run text markers `Notebook.jet:43,902,922-927`; post-run `Repl.jet:1490-1493` already ORs `non_io_effects`|§3.3 sema `entry_effects` before the run|Case pair: an effect-named pure fn reruns; an imported effectful helper is held on its first run|
|A4|Reruns are safe|Each later turn rewrites the file again|Replay `Repl.jet:571-606` (by reading)|§3.4; probe P1 first|P1 plus a case counting appends to a file across 3 turns = 1|
|A5|Loopback is private|DNS rebinding or a cross-site POST from a web page drives the kernel|A loopback port is reachable from browser pages|`web_host_authorized` Host/Origin/`sec-fetch-site` checks plus a secret|Case: wrong Host → 403; foreign Origin → 403; missing secret → 401|
|A6|The secret stays secret|Token on argv (`--token`) is visible in the process list; token in a query string lands in logs|Registry `:1174`; browser case argv|Fragment token (D-NOTEBOOK-SURFACE1); `--auth-file` for binds; never log the request target|Guard on the log: no secret bytes. Process argv has no secret.|
|A7|LAN sharing needs authority|`--share lan` without a grant|No Listen leaf; `--share` unported|Refuse without a `Net` invocation grant; new registered diagnostic|UI snapshot for the refusal; receipt shows `authority`|
|A8|Reconnect needs identity and authority|Any client reconnects with copied identity JSON|Constant authority `Notebook.jet:829`|Authority = hash of the client's grant plus secret epoch; new diagnostic code (I4)|c8 case uses the new code; E2104 no longer appears|
|A9|One code, one meaning (I4)|E2104 covers bad input, missing cell, nothing pending and identity mismatch|`Notebook.jet:842`; `Diagnostics.jet:18322-18343`|One registered code per meaning, with what/why/fix and a snapshot|`Tests/Guards/diagnostics_coverage.jet`|
|A10|Outputs are passive|Printed data `<div onmouseover=…>` renders as HTML|Prefix sniffing `Notebook.jet:1121-1136`|Typed MIME (§3.6); sandbox; CSP|Case: printed markup shows as text in the DOM|
|A11|Memory is bounded|256 tabs × full REPL history × outputs; or, with the dev host's 160 ms TTL reused, a tab reset after 160 ms idle|`SESSION_MAX_CLIENTS` 256 and `SESSION_CLIENT_TTL_MS` 160 (`Session.jet:19,21`); no per-session cap|Per-session caps; a separate 10-minute notebook idle lease with a heartbeat; eviction with a named reason (§3.2)|Case: client 257 is refused with a code; an open tab with heartbeats keeps its state past 160 ms; an idle client past the bound is evicted with its reason (driven by an injected clock)|
|A12|No second evaluator|App mode grows its own run loop|Temptation: `jet_cli_notebook_program` used as a one-shot|Both views call the kernel's protocol reply|Code review: one call path; c1 case drives both views on one notebook|
|A13|Live edits keep state|A type changes while the value is kept, so the new code reads a stale layout|`JetCLIReplBinding.ty` exists; no comparison yet|Keep only on an identical checked type; else reset with a reason|`notebook_app_dev_keeps_state`: Int→Int kept, Int→Float reset with its reason|
|A14|Beat marimo (c13)|O(history) compile, link and spawn per edit loses to in-process rerun|`Repl.jet:678-760`|Measure first; the resident child (§3.4) is the real fix|Committed `Docs/Audits` measurement with `jet perf` profiles|
|A15|Jupyter adapter without new deps|No ZMQ in Jet; libzmq breaks I6|Grep: only export metadata|ZMTP 3 and HMAC framing written in Jet, private to JetCLI; or an owner ruling|`jupyter_kernel_runs_three_cells`, SKIP-HOST honest only when Jupyter is truly absent|
|A16|c14 closes on 4 rows|The tsv holds 3; the headless journey's status is unknown|`Tests/known-failing.tsv:131-133`|The orchestrator confirms the 4th row's fate on the card|A real passing run of all 4 cases|
|A17|Removing `--token` is local to this card|The flag also serves `dev --token` (#5931): deleting it breaks that row and `CommandSettings.jet:182`|`CLICommands.jet:860,1174`; `CommandSettings.jet:182`|Delete only the `notebook --token` form and the notebook half of the help (§5.2)|`dev --token` row unchanged; `CommandSettings` test passes; `help_all.txt` regenerated|

## 5. Verdict, cutover, proofs, ballots

### 5.1 Verdict

- **Do not build c1–c4 as worded.** The owner amends them to the ratified spellings (`jet dev PATH --app FN [--share lan]`; `jet notebook PATH` with a fragment token and `--bind`/`--auth-file`); the orchestrator records #5931 in `blockedBy`.
- **Stages 1 and 2 are ballot-free** and should start now.

### 5.2 Cutover (same change, old forms deleted)

`--token` decision: delete only the `notebook --token` form. The `--token` flag stays for `dev`, which #5931 owns. Its help changes from "With notebook/dev" to "With dev", and `CommandSettings.jet:182` keeps listing it. Making `--auth-file` replace `dev --token` too is the alternative; it needs #5931's owner to agree and moves that card's row and test in the same change. This review does not take it. The argv exposure in A6 applies to `dev --token` as well; record it on #5931, not here.

|Stage|Path|Change|
|---|---|---|
|1|`Compiler/JetCLI/Source/CLI/Notebook.jet`|Split doc and session. Input-keyed cache. Delete `JET_CLI_NOTEBOOK_EFFECT_MARKERS`, `jet_cli_notebook_may_effect` and prefix MIME sniffing; the hold at `:902` uses sema effects. Update the `jet_cli_repl_has_effect` call at `:1063`. Real authority identity. New codes in place of E2104. Build `grant` on `jet trust`.|
|1|`Compiler/JetCLI/Source/CLI/Repl.jet`|Pre-run effects from `entry_effects` only; delete the text half of `jet_cli_repl_has_effect` (`:1490-1493`) and update its callers at `:2136` and `:2503`. Deliver stdin to the child. Stop replaying effectful statements (after P1).|
|1|`Compiler/JetCLI/Tests/ReplRecoveryAndTurns.jet`|The import at `:29` and the assertions at `:268-271` follow the new `jet_cli_repl_has_effect` signature; the textual cases are replaced by sema-effect cases.|
|1|`Compiler/Prelude/Diagnostics.jet` + UI snapshots|New codes: reconnect identity mismatch, unknown cell, nothing pending, client limit, share without authority.|
|2|`Compiler/JetCLI/Source/CLI/NotebookServe.jet` (new) + client asset|HTTP editor server on WebHost auth, served through `core.http.server`; page contract from `Tools/WebTest/Notebook/Acceptance.jet`.|
|2|`Compiler/JetFoundation/Source/Registry/CLICommands.jet`|Delete the `notebook --token` form row (`:759`); keep the `--token` flag (`:1174`) for `dev` with help "With dev"; add `--auth-file`; port `notebook --bind` (`:758`); usage `notebook [<file.jetnb>] [--protocol] [--bind ADDR --auth-file FILE]` (`:437-443`). The `dev --token` row (`:860`) does not change.|
|2|`Tests/Cases/CLIPartsRuntime/help_all.txt`|Regenerated from the run on the batch compiler, never by hand: the usage line (`:65`) and the removed unported `notebook --bind`/`--token` rows (`:948-949`).|
|2|`Tests/Cases/Notebook/*browser_matrix*`, `Tools/WebTest/Notebook/Acceptance.jet`|Secret from an auth file or the fragment; no argv token.|
|2|`Docs/Spec/Reference/cli.md`|Notebook surface and receipt schema.|
|3|`Compiler/JetDevServer/Source/NotebookApp.jet` (new), `Compiler/JetCLI/Source/CLI/NotebookApp.jet` (new), `Front.jet:3683-3684`, `Front.jet:1098-1116`|Kernel trait and implementation. `jet dev PATH.jetnb --app FN [--share lan]`. Port the registry rows at `:842-843` (with #5931).|
|4|`Compiler/JetCLI/Source/CLI/NotebookJupyter.jet` (new), registry|`notebook kernel --connection`, `notebook install-jupyter`.|

### 5.3 Acceptance proofs

- **Stage 1.** Every existing `Notebook/` case listed for c5–c10 and c12 passes, and so do the REPL cases and `Compiler/JetCLI/Tests/ReplRecoveryAndTurns.jet`, because `has_effect` and stdin changes reach `jet repl`. New cases for A1, A3, A4 and A10 pass at kernel level. `first_hour` passes and its tsv row is removed.
- **Stage 2.** Both browser-matrix cases print `PASS notebook browser matrix (<browser>)`, and their tsv rows are removed. The c8 case passes with the new code. The A5, A6 and A17 checks pass, and `help_all.txt` matches its regenerated form.
- **Stage 3.** The c1–c4 cases pass under their amended names, plus the A7, A11 and A13 cases.
- **Every batch.** Repo-wide `jet check --keep-going` and `jet test Tests/Guards`, run on the batch compiler. Record the command, the compiler identity and the result.

### 5.4 Owner and orchestrator items

|#|Item|Options|Recommendation|
|---|---|---|---|
|M1|The owner amends c1–c4 to the ratified spellings; the orchestrator adds `blockedBy` #5931 and raises the overlap with #5931 c11|Amend / keep as is|Amend. The card text conflicts with rulings that outrank it.|
|M2|c14 names 4 rows; the tsv has 3|Confirm `notebook_cli_headless_journey_uses_production_session` status|The orchestrator runs it once and records the result.|
|M3|`--token` is shared with #5931 (`dev --token`)|(a) delete only `notebook --token`; (b) `--auth-file` for `dev` too, with #5931's owner|(a), as §5.2 does. The orchestrator records the argv exposure on #5931.|
|B1|Jupyter transport|(a) ZMTP written in Jet, private to JetCLI; (b) libzmq as a new external dependency; (c) drop c11|(a). It keeps I6 and adds no public API.|
|B2|`--share lan` authority|(a) existing `Net` root grant; (b) new `Net.Listen` leaf|(a). A leaf adds a concept (I8) and the ruling's example name does not exist.|
|B3|App layout beyond document order|(a) `UINode` from the app function; (b) a layout side file|(a). A side file breaks c10.|

### 5.5 New criteria proposed (the orchestrator files them; workers do not)

1. The notebook's pre-run effect hold and the REPL's effect classification come only from checked effects; text markers are deleted.
2. No implicit replay ever re-executes an effectful statement (needs P1).
3. Output cache and staleness keys include each client's inputs.
4. Output MIME comes from the value type; printed text is never markup.
5. Reconnect authority comes from the client's real grant; each failure meaning has its own registered code.
6. Per-client resource bounds, with a notebook idle lease separate from the dev host's presence TTL and named eviction reasons.
7. Dependency edges come from resolved names, not lexer identifiers.

### 5.6 Worker briefs (at most 3 at once, disjoint paths, no per-worker compiler builds)

- **W1: kernel correctness (Stage 1).**
  - Owns `Notebook.jet`; the effect, stdin and replay functions in `Repl.jet`, including the `jet_cli_repl_has_effect` callers at `:2136` and `:2503`; `Compiler/JetCLI/Tests/ReplRecoveryAndTurns.jet` (`:29`, `:268-271`); the new codes in `Diagnostics.jet` with snapshots; and new kernel-level cases in `Tests/Cases/Notebook/`.
  - Runs probe P1 before changing replay.
  - Check: `jet check` on the touched files. The orchestrator runs the one batch build and the filtered `Notebook/` and REPL cases.
- **W2: editor server (Stage 2).**
  - Owns the new `NotebookServe.jet` and client asset, the `CLICommands.jet` notebook rows and the `--token` help text (not the `dev` rows), `Tests/Cases/CLIPartsRuntime/help_all.txt` (regenerated from the run), the browser cases, `Acceptance.jet` and `cli.md`.
  - Reads WebHost auth but does not edit JetDevServer. Serves through `core.http.server`, never a `core.web` App.
  - Touches `Notebook.jet` only after W1's batch lands; the 2-line plan routing at `:222-223` passes to W2 then.
- **W3: app host prep (Stage 3, library-only until #5931 c3/c11 land and M1 is settled).**
  - Owns the new `Compiler/JetDevServer/Source/NotebookApp.jet`: the kernel trait, the per-client session registry with sequence numbers and the 10-minute idle lease (§3.2, separate from `SESSION_CLIENT_TTL_MS`), and the receipt struct, with unit tests driven by an injected clock.
  - Does not touch `Front.jet`, `Session.jet` or JetCLI until unblocked.
- **Later, after a slot frees:** W4 the Jupyter adapter (after B1); W5 the c13 harness under `Tools/Perf/` and the `Docs/Audits` measurement.

### 5.7 Sequencing against other cards (file collisions)

- **#5931 (`dev --token`).** Covered by §5.2: W2 changes only the notebook half of the shared `--token` flag, so #5931's row at `CLICommands.jet:860` and `CommandSettings.jet:182` stay as they are. If #5931 lands a `dev` auth change first, W2 rebases its help-text edit onto it. Stage 3 also edits #5931's rows (`:842-843`) and `Front.jet:3683-3684`; it runs only after #5931 c3/c11 land, never alongside a #5931 worker.
- **The web-layer move (`Docs/Audits/2026-12-14-web-leaves-core-review.md`, #6445).** Its Phase 0 worker W1 rewrites `Compiler/JetDevServer/Source/WebHost03.jet:4-32` (the `core.web` App behind `web_host_app`) onto `server.listen`. Stage 2 here reuses `web_host_authorized` from the same file (`:298-337`) but does not edit it. So:
  - W2 and W3 here never edit `WebHost03.jet`; that file belongs to the move's W1 while it runs.
  - Stage 2 serves through `core.http.server` and adds no `core.web` caller, so the move's c2 grep (`git grep -n "core.web" -- Core Compiler Examples`) gains no new hit from this card.
  - If the move's W1 lands first, W2 builds on the rewritten listener. If W2 lands first, the move's W1 keeps `web_host_authorized` callable as it is.

### 5.8 Not verified in this session

- Whether any `Notebook/` case currently passes: none were run.
- K3, effects re-executing on replay: inferred from reading `Repl.jet:571-606,1831`, not observed.
- Whether JetDevServer's auth helpers are callable from JetCLI as written (visibility not checked).
- Whether effect providers can record concrete read paths inside the REPL child.
- The Canvas notebook lens (`jet canvas PATH --view=notebook`) and the `Core/UI` click-slot callback path.
- The `notebook_cli_headless_journey_uses_production_session` pass state, and the Voilà, Shiny, Pluto and Jupyter claims in §2.
- The browser timer-throttling figure behind the 10-minute idle bound (§3.2) is from general browser behavior, not re-read this session; the bound only needs to exceed the heartbeat period by a wide margin.
