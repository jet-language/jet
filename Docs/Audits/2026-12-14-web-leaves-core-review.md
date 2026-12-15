# Design review: the web app layer moves from Core into the first-party `web` battery

- Date: 2026-12-14
- Card: #6445 (G3, planning, P2). Pages, forms, router, store, tables, live queries and browser storage move out of Core into a first-party `web` package.
- Base: the review worktree at `743ace5c7a0` ("dev: Batch-21 …"), clean. Nothing was built or edited for this review.
- Guard command: every guard step below is `jet test Tests/Guards`. AGENTS.md's close gate names a `guards` profile of `jet test Compiler`, but the test profiles in `Compiler/package.jet:108-162` include no `guards` profile, and `Tools/Agent/Land.jet:57` runs `jet test Tests/Guards`. That mismatch is recorded as A19 of `Docs/Audits/2026-12-14-corelib-peer-gaps-review.md` and routed there to an owner card.
- Method:
  - Read the card, the four ratified inputs it cites and the card log.
  - Read every source file named below at the cited lines.
  - Counted with `git grep` on the base commit.
  - Searched Tower for overlapping owners.
- Limits: every count below comes from a read-only command run in this session. No compiler was built, so no claim here rests on a test run.

---

## 1. Verdict

**Conditional GO, in four phases. The card cannot close as one "move the files" batch.**

The ratified direction is sound: HTTP stays in Core, the app layer moves to a package, Core serves one handler, and compiler checks key on markers. It matches the strongest prior art (section 3).

The ratified ballot texts, however, under-count what the move must cut:

- **Private-call debt.** D-HTTP-HANDLER-ENTRY1=A counted "15 private core.http.server names, 36 times". On the base commit, `Core/Web/Web.jet` reaches:
  - **32 Core-private names in `core.http.server`, about 130 call sites;**
  - 3 private names in `core.http` (28 sites);
  - at least 7 private functions and types of `app`, plus 14 `__` members on app values (about 45 sites);
  - four `jet.runtime.*` bindings: `time`, `rt`, `sys`, `log`;
  - the Core-private modules `__core_app_push` (imported once, as `push_wire: __core_app_push` at `Web.jet:35`, then used 12 times through the `push_wire` alias) and `jet_builtins`; `Router.jet` also uses `__core_encoding_stream`;
  - three `#Builtin.Role` functions.

  The lexer refuses every `__` name in package source (E0067, `Compiler/JetLexer/Source/Lexer/Payload.jet:1422`; only `CoreUnits.jet:59` turns reserved names on). So no part of this can be carried over "as is".
- **Uncovered host powers.** Five of them have no public Core home under any ratified decision:
  - the `JET_APP_PORT`, `JET_DEV` and `OTEL_*` reads, which are builtin roles;
  - the E2416 and E2809 coded stops, which exit 78 and are pinned by at least 7 cases;
  - the OTLP trace exporter, which uses `jet.runtime.log`.

  Moving them as written would either break I1/I9-adjacent behavior (authority budgets, exit codes) or bring back the second trust tier that D-WEB-RUNTIME-API1=A rejected. **This needs one owner ballot (B-1) before Phase 2.**
- **Second route table.** `core.http.router()` / `HTTPRouter` (`Core/HTTP/HTTP.jet:1720,2166`) wraps an `HTTPMux`. It survives D-ROUTE-ONE1=A even though that decision says `web.app()` owns the one table. Sema keys two rules on its type name (`HTTPMount.jet:2661`, `MethodRoutes.jet:261`). When HTTPMux leaves Core it has nothing to stand on. It must be cut in this card's batch, and the orchestrator should card the conflict.
- **`web.form(Model, action:)` has no declaration.** It is a compiler intrinsic row, `Compiler/Prelude/Intrinsics.rows:153 module core.web exports { form }`. A package cannot export an intrinsic. The rule can stay compiler code keyed on the `#Form` marker, as the ratified text allows, but name lookup has to be routed through the marker. That is new sema work the earlier briefs left out.
- **Live decisions disagree on the name `app`.** D-ONEAPP-MODEL1=A says "the first-party web package becomes app". D-WEB-RUNTIME-API1=A (later, specific to this card) puts `Live` in "Core's app module", which is `Core/App/App.jet`, 10,665 lines. This review follows the later decision: the package is `web` and Core keeps `app`. The owner must confirm (Q-1).

If the gaps in section 7 become criteria or ballots, Phases 0–2 in sections 8–9 can deliver **c1, c2 and c20, plus the move half of c10**. That is one Phase 0 landing and one Phase 1+2 landing, one orchestrator dev build each ("Landing size, builds and rollback" in section 9). Phase 3 workers then take c4, c9, c10's case, c16 and c17. **c11 stays open** on Q-1/B-1, because its "`app` package" and "`auth` package" are not settled by the move. c6, c7 and c12–c15 are not delivered by this plan, and c18 is only re-run (section 2). Without B-1 the move stops at Phase 1.

---

## 2. Live card state

Criteria as read from the card JSON on 2026-12-14 (20 rows: 4 met, 16 open). "Met" means the card already marks it met with evidence. This review re-proved none of them and ran no test.

|#|Criterion (short)|State|What this plan does|
|---|---|---|---|
|c1|core.web is gone from Core; callers import the `web` package; `use core.web` is the ordinary unknown module; proof `--filter web` golden on O0/O1/O2 and `git ls-files Core/Web` prints nothing|open|Phases 0–2; proven in the batch close gate|
|c2|D-WEB-RUNTIME-API1=A built: browser modules move (already on dev), Live and friends in Core `app`, `web.openapi` returns `String OpenAPIError!` with no E2805, compiler rules key on the four battery markers; proof `--filter Browser` golden on O0/O1/O2 plus `git grep -n "core.web" -- Core Compiler Examples` prints nothing|open (browser half and openapi signature already on dev, `Web.jet:4235`)|Phases 0–2; the grep's hits outside `Core/Web` and `Examples` are each owned in section 8|
|c3|Remote reaches only marked methods|met|untouched; re-run in the close gate|
|c4|`app.caller()` only on paths from `#App.SignedIn` or `app.as_caller`; other paths are a compile error; `app.maybe_caller()` is the Public form|open. `Tests/Cases/WebApp/caller_needs_a_signed_in_path.case` and `Tests/UI/web_app_caller_without_signed_in_path.{jet,stderr}` exist, but E2815 does not fire (`Tests/known-failing.tsv:331-332`); the check is `sema_app_caller_diagnostics` (`Compiler/JetSema/Source/Sema/Calls/AppCaller.jet:88`)|Phase 3, worker F4 (sema only; independent of the move)|
|c5|serializable write transaction|met|untouched|
|c6|only the graph-building package calls `.screen`; push `open:`, mail `link:` and app links resolve through the one route set|open. `Tests/Cases/WebApp/entry_package_cannot_add_a_screen.case` exists for the first half; the route-set half is not verified here. Mail `link:` sits under the owner's 2026-10-30 email retirement (`Docs/Audits/2026-12-14-corelib-peer-gaps-review.md` §1.3), so that clause is an owner question|not planned by this review|
|c7|`fn() app.Notice!` handler type for kit.button, icon_button, swipe_action, file_button, native.item, ui.drop_zone, tray/menu bar, native.background run, lifecycle on_resume and drop_files on_drop, with the notice shown at the destination|open (`Notice` exists, `Core/App/App.jet:625-630`; the per-control typing is not verified here)|not planned by this review; a UI/App feature card, not part of the move|
|c8|app.live takes one remote call|met|untouched|
|c9|Remote on the web tier through the suspension mechanism (fetch leg); same result and `app.CallError` on web and native|open (web ends in `CallError.Unreachable`)|Phase 3, worker F3|
|c10|the web store is one generic impl in the `web` package|open (`WebStore: struct<T>` already at `Store.jet:46`; no case)|Phase 1 move (W5), then the F1 case|
|c11|exactly one module exports live, subscribe, invalidate **and sync** (the `app` package of D-WEBAPP-SHAPE1=A) and one exports auth (the `auth` package); proof grep plus `--filter WebApp/`|open. The grep `^(live\|subscribe\|invalidate): fn` over Core already prints nothing, but today these live in Core's `module app` (`Compiler/Prelude/Core.rows:32`; `sync` at `Core/App/App.jet:10425`) and auth in `core.auth` (`Core.rows:50`), not in packages|stays open: whether Core `app` and `core.auth` are "the `app` package" and "the `auth` package" is Q-1, and the move does not settle it|
|c12|a dated parity audit listing every element of the reference frameworks, the best framework per element, Jet's state by code path and example, the gap and each downside|open. `Docs/Audits/2026-12-05-web-framework-parity.md` exists, so the proof's `git ls-files` prints a name, but the criterion's full text (every element, every downside) was not checked here|orchestrator verifies the full text; not a code worker|
|c13|every owner choice from the audit on a ballot, every ratified choice a child card|open|orchestrator and owner|
|c14|every at-parity element has a golden on every applicable tier, cited by its audit row|open|orchestrator, after c12|
|c15|every better-than claim backed by a passing adversarial review|open|orchestrator and owner|
|c16|routes, queries, forms, tables and stores on one runtime: one app uses all five; proof `--filter Web/AppSuite` on O0, O1, O2 and web|open (no AppSuite example exists)|Phase 3, worker F2|
|c17|one app package serves web and desktop: one source builds for web and Linux; proof `--filter WebApp/one_source_web_and_linux`|open (the case does not exist)|Phase 3, worker F2|
|c18|a screen calls a marked server method like a function, with typed errors; proof `--filter WebApp/remote_call_typed_errors`|open (`Tests/Cases/WebApp/remote_call_typed_errors.case` exists; not run here)|re-run in the close gate; F3 runs it on the web tier|
|c19|app graph builds screens and api|met|re-run|
|c20|the two `WebBrowser/` rows (browser submit reaches the typed action; browser reference loop) pass|open (rows no longer in `known-failing.tsv`; no passing run recorded)|re-prove in the close gate|

`Tests/known-failing.tsv` rows that name this card: lines 64 and 65 (`BrowserBidi/`), 188 (`AgentWorkloads/`), 331 and 332 (c4's E2815). A row comes out only after a real passing run. Rows 64, 65 and 188 are browser-automation runtime gaps that this plan does not fix.

---

## 3. Strongest existing solutions, and what Jet takes from each

|System|Layering|Source|Jet takes|
|---|---|---|---|
|Go|`net/http` serves one `Handler`; `http.FileServer(http.Dir(...))` is a handler; routing frameworks (chi, echo) are modules. Since 1.22 the stdlib `ServeMux` matches methods and wildcards, and `Request.SetPathValue` lets an outside router tag path values.|https://pkg.go.dev/net/http (ListenAndServe, FileServer, ServeMux, Request.SetPathValue); https://go.dev/blog/routing-enhancements|A single-handler door plus a file handler. **Counter-lesson:** Go puts a router back into the stdlib for discoverability. Jet's beginner path is `web.app()` from a battery, which is available offline, so the cost is one pinned `use`, not a download.|
|Deno|`Deno.serve(handler)`; `serveDir` comes from `@std/http`, a versioned first-party package, not the runtime. Fresh and Hono are packages.|https://docs.deno.com/api/deno/~/Deno.serve; https://jsr.io/@std/http/doc/file-server|This is the closest twin: a runtime-level server plus a **versioned first-party package** for everything above it. Jet differs by keeping `static_dir` in Core so a folder needs no package, as ratified.|
|Bun|`Bun.serve({fetch, routes})`. Bun ships routes in the runtime.|https://bun.sh/docs/api/http|A counterexample: routing in the runtime trades package churn for a bigger core. Rejected for Jet by D-WEB-HOME1=A.|
|Node|`http.createServer(handler)`; Express, Fastify and Next are npm packages.|https://nodejs.org/api/http.html|One handler. **Counter-lesson:** an unversioned ecosystem split. Jet avoids it with one first-party battery.|
|Python|`socketserver.BaseServer.handle_request()` answers one request (the `serve_once` shape). `http.server` is a toy; Django and Flask are packages.|https://docs.python.org/3/library/socketserver.html|`serve_once` as a method on the bound server.|
|Rust|`hyper` is the HTTP engine; `axum` is a router crate on top; `tower-http`'s `ServeDir` is a service.|https://docs.rs/axum; https://docs.rs/tower-http/latest/tower_http/services/struct.ServeDir.html|The cleanest proof that a typed router, typed extractors and middleware can live outside the engine on public traits alone. That is the bar for "no private Core call".|
|Phoenix / Elixir|Phoenix is a hex package on Plug, and Plug is a spec plus a package. Compile-time route checks come from macros the package owns.|https://hexdocs.pm/phoenix/routing.html; https://hexdocs.pm/plug|Package-owned compile-time checks. Jet has no user macros for this, so the checks stay compiler code keyed on markers. This is the honest cost of I3.|
|Rails / Django|Frameworks with versioned releases, independent of the language runtime.|https://rubyonrails.org; https://www.djangoproject.com|Version policy matters: a framework release cadence separate from the toolchain (Q-4).|
|Next.js / TanStack Router|Typed route trees, loaders and forms in packages; type checking via TS generics and codegen.|https://tanstack.com/router/latest/docs/framework/react/guide/type-safety; https://nextjs.org/docs/app/building-your-application/routing|Typed forms and routes can be library code **when the type system can reflect fields**. Jet's library code cannot (Core has no comptime field reflection: `Core/Reflect/Reflect.jet` exposes only `inspect`). That is why `web.form` keeps a compiler rule.|

**What the comparison settles.**

- Every mature system keeps the *connection* in the platform and the *route table* in a package.
- Systems that put typed checks into the package do it through macros (Elixir) or type-level reflection (TS, Rust traits). Jet has neither at the library level today, so marker-keyed compiler checks are the correct I3-compliant substitute.
- The substitute only holds up if the marker identity is unforgeable (attack A5).

---

## 4. Current-tree inventory (the real seam)

### 4.1 Sizes

|File|Lines|Destination|
|---|---|---|
|`Core/Web/Web.jet`|5327|battery `web.jet` (plus Core homes per B-1)|
|`Core/Web/Forms.jet`|2446|battery `forms.jet`|
|`Core/Web/Store.jet`|864|battery `store.jet`|
|`Core/Web/Router.jet`|785|battery `router.jet`|
|`Core/Web/Table.jet`|774|battery `table.jet`|
|`Core/Web/Query.jet`|685|battery `query.jet`|
|`Core/Web/Virtual.jet`|517|battery `virtual.jet`|
|`Core/Web/DevServer.jet`|43|battery `devserver.jet`, or deleted (Q-3)|
|`Core/HTTP/Server.jet`|3545|keeps the server; its mux, layer, CORS and request-id code moves to the battery|
|`Jetpack/Provider/Batteries/web/web.jet`|247|demo order helpers move to the fixture; the file is replaced|

That is about 11,440 lines moving, plus the router half of `Server.jet`.

Already on dev (not new work):

- `core.browser`, `core.browser.host` and `core.browser.storage` (`Compiler/Prelude/Core.rows:318-326`; `Core/Browser/*.jet`).
- `Live` at `Core/App/App.jet:1612`, `state` at :1679, `live_stats` at :1734.
- The `app` intrinsic exports at `Intrinsics.rows:126`.
- `openapi` returning `String OpenAPIError!` at `Web.jet:4235`.

### 4.2 Private reach from `Core/Web/Web.jet` (counted on the base commit)

**Into `core.http.server` (`Core/HTTP/Server.jet`): 32 names.**

|Use|Names (call sites)|Under D-HTTP-HANDLER-ENTRY1=A|
|---|---|---|
|Building the table|`route_add` (24), `route_add_dynamic` (2), `route_add_custom` (2), `route_add_websocket` (1), `__route_add_admitted` (1), `mux_new` (1), `mux_routes` (11), `mux_pick` (1), `mux_layers` (2), `layer_add` (5), `layer_add_outermost` (1), `route_matches` (1), `route_parse` (1), `path_segments` (1), `HTTPSegment` (1), `__route_handler_contract` (3)|Moves into the battery, with `RoutePattern` as the only Core matcher. The `route_stop` E2804/E2805/E2808 stops become package panics (E3001), as ratified.|
|OpenAPI|`route_openapi_path` (1)|Moves|
|Middleware and options|`cors_handler` (1), `request_id_handler` (1), `http_error_status` (1)|Moves|
|Static files|`mount_static_files` (2), `static_hash` (1), `static_hashed` (4), `etag_matches` (1)|`static_dir` in Core. **Gap:** hashed asset URLs (`static_hashed`) are not in the ratified `static_dir` signature; see G-7.|
|Serving|`server_bind` (2), `server_on` (1), `server_serve_once` (1)|`listen(on: String \| TCPListener, …)` and `HTTPServer.serve_once`|
|Handler plumbing|`__handler` (32), `__dispatch` (21)|`__handler` becomes the ordinary function-to-`HTTPHandler` value. **Gap:** `__dispatch` runs the table's own mux. It disappears once the table is in the battery, but every call site needs rewriting.|
|Lifecycle hooks|`__on_serve` (2), `__on_stop` (2), `__on_upgraded` (1)|**Gap G-6:** not in the ratified door. `__on_upgraded` tells the live hub when a WebSocket handler's connection closed.|

**Into `core.http` (`Core/HTTP/HTTP.jet`):**

- `server_request` (23): it builds `HTTPRequest` values for the in-process test client.
- `__request` (4) and `router_mux` (1).
- Request members: `__received` (9), `__params`, `__peer`, `__spooled`, `__route_input`, `__with_header` (about 12).
- Declared at `HTTP.jet:720, 739, 742, 746, 817, 845/1140, 1599`.

**Into `app` (`Core/App/App.jet`):**

- Priv types `CallDelivery`, `CallRequest`, `FileJob`, `PushDevice`, `PushDevices`.
- Functions `__api_max_upload` (:4481) and `__live_left_settle` (:1998).
- Members `__graph` (:3398), `__sitemap` (:2871), `__address_json` (:3338), `__address_state` (:3351), `__view_node` (:3365), `__screens` (:3402), `__head` (:3438), `__url_of` (:3457), `__address_text` (:3490), `__notify` (:3523), `__take` (:9085) and `__reply_value` (:9095).
- `shown.__html` (`Core/UI/UI.jet:245`).

**Runtime bindings and Core-private modules (the `use` block at `Web.jet:12-44`):**

- `jet.runtime.time`: `clock_mono_ns` ×8. Public `time.instant()` exists (`Core/Time/Time.jet:4950`).
- `jet.runtime.rt`: `coded_stop` ×2.
- `jet.runtime.sys`: `env_value` ×3.
- `jet.runtime.log`: `metric_publish` ×2.
- `__core_app_push`: one import (`push_wire: __core_app_push`, `Web.jet:35`) and 12 uses through the alias `push_wire`, so the cutover sweep must grep `push_wire` as well as `__core_app_push`. `jet_builtins`: `FileDone` ×2.

**Builtin roles:**

- `#Builtin.Role(.AppPortEnv) __app_port` at `Web.jet:1310`.
- `#Builtin.Role(.AppDevEnv) __app_dev` at `:1325`.
- `#Builtin.Role(.AppTraceEnv) __app_trace_env` at `:3774`.
- Consumed by `jet_driver_toolchain_env_read` at `Compiler/JetDriver/Source/Driver/Pipeline.jet:9807-9817`; documented at `Core/Builtins/Builtins.jet:83`.

**Coded stops raised by Web.jet itself:**

- `app_stop("E2416", …)` for settings that fail to decode (`Web.jet:1191`, exit 78).
- `E2416` on a refused push start (`:1599`).
- `E2809` ×3 for a bad `JET_APP_PORT`.

These cases pin exit 78 or the code:

- `Examples/Apps/Web/AppConfigReadiness.case`
- `Tests/Cases/WebApp/typed_settings_decode_before_serve_and_bind.case`
- `Tests/Cases/WebApp/push_config_missing_variable_refuses_start.case`
- `Tests/Cases/WebApp/push_config_names_the_unset_apns_variable.case`
- `Tests/Cases/RuntimeStops/web_stops_name_their_call_on_every_tier.case`
- `Tests/Cases/BackendStarter/deployment_runs_the_built_service_reports_readiness_and_drains.case`
- `Tests/Cases/ReleaseGates/ci_gate_evidence_preserves_success_and_failure_receipts.case`

**OTLP trace exporter:** `Web.jet:3688-4070`, about 380 lines (`AppTrace*`, `app_trace_*`). It uses `jet.runtime.log` and the AppTraceEnv role.

### 4.3 Compiler keys on the module name or on Web type names

|File:line|Key|Fate|
|---|---|---|
|`Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet:595-630`|`SEMA_WEB_MARKER_MODULE: "core.web"` (:599), `sema_web_marker_is` (:609), `sema_web_param_marker` (:623)|Re-key on marker identity (attack A5)|
|`…/Calls/AppRoutes.jet:1200-1421`|`web.form` by module name and member; lowering into `core.web.forms.input` / `__input_with_rule` / `typed<Model>`; `sema_core_source_type_name(program,"core.web.forms","WebFormTyped")`; E2474 at :1327|Resolve from the `#Form` marker's module; rename `__input_with_rule`|
|`…/Calls/Methods.jet:1563-1725`|The generated adapter `fn(__AppCall) -> __AppReply` calls `__input`, `__body`, `__data`, `__path`, `__page`, `__json`, `__done`, `__rejected`, `__failed`|Renamed protocol; generated nodes checked with marker-module visibility (A6)|
|`…/Calls/Methods.jet:1922`|`#RouteTable` check|Marker identity|
|`…/Calls/Core.jet:1545`, `…/Calls/Direct.jet:2594`|`#ColumnOf`, E2475|Marker identity; fix the known parameter-marker ICE (A7)|
|`…/Calls/HTTPMount.jet:2652-2815`, `…/Expressions/MethodRoutes.jet:261`, `…/Calls/Checking.jet:2079`, `…/Effects/Checks.jet:6287`|Type-name `"HTTPRouter"` rules|Delete with `HTTPRouter` (G-3)|
|`…/Effects/Checks.jet:762, 9810-9812`|core.web effect couplings|Re-key or delete|
|`…/Sema/TypeRelations.jet:1274, 1332`|Comments and logic for `use web: core.web`|Rewrite|
|`…/Sema/CoreHeads.jet:61-62`|`WebFormFieldSpec`, `WebFormInput` Core type heads|Resolve from the marker module, not Core heads|
|`Compiler/JetDriver/Source/Driver/CoreReach.jet:551-552, 779`|`"core.web.forms.input"`, `"core.web.forms.typed"` reach roots|Delete; the battery is ordinary reachable source|
|`Compiler/JetIR/Source/CompilerOwned.jet:85-86`|`WebTableState`, `WebTablePage`|Delete rows or key them by marker|
|`Compiler/JetBackend/Source/CoreLayoutABI.jet:331-349`, `Compiler/JetRuntime/Tests/JetCoreLayout.h:217-229`|`WebFormLifecycle`, `WebTableFilter`, `WebTableSort` Core layouts|Delete (package types have no Core ABI)|
|`Compiler/JetFoundation/Source/ClosedListViews.jet:34-39, 75`|`embed_file("toolchain:Core/Web/*.jet")` counts|Re-point at the battery files or delete the views|
|`Compiler/JetFoundation/Source/Registry/CoreRecordRows.jet:1012-1059+`|Web record rows|Delete|
|`Compiler/JetFoundation/Source/Rings/RingLayer.jet:122-129`|Eight core.web ring rows|Delete|
|`Compiler/JetFoundation/Source/Registry/EnvironmentVariables.jet:113`|`JET_APP_PORT` reader `Core/Web/Web.jet`|Re-point to the B-1 home|
|`Compiler/Prelude/Core.rows:316-341`, `Compiler/Prelude/CoreUnits.rows:168-180`|core.web module rows|Delete|
|`Compiler/Prelude/Intrinsics.rows:103, 153`|`HTTPMux` bare name; `module core.web exports { form }`|Drop `HTTPMux`; delete the `form` row (A4)|
|`Core/package.jet:8`|`services` lists `"core.web"`|Drop|
|`Compiler/JetCLI/Source/CLI/WebGraph.jet:640-697, 788, 1383, 1393, 1419-1427, 1586, 1610`; `Entry.jet:1124-1139`|Purely syntactic `web.app(` / `"core.web"` name walks|Consume sema's `#WebApp` fact (A8)|
|`Compiler/JetCLI/Source/CLI/Host.jet:4368, 6772`; `NewApp.jet:401`|Scaffold text `use web: core.web`|Rewrite to the battery `use`|
|`Tools/Hardening/special-routes.tsv:21`|`module:core.web.form` row. Its path column names `Compiler/JetSema/Source/Sema/Calls/HTTP.jet`, which does not exist; the arm is `sema_call_try_web_form` at `Compiler/JetSema/Source/Sema/Calls/AppRoutes.jet:1204`, and its needle quotes `SEMA_WEB_MARKER_MODULE`|W2 corrects the path and needle when it re-keys the arm (Phase 0); W9 deletes the row when the `core.web` `form` intrinsic goes (Phase 2)|

### 4.4 Compiler packages that use `core.web.App` today

- `Compiler/JetDevServer/Source/WebHost03.jet:4-32`: catch-all get/post `/*rest`.
- `Compiler/JetCanvas/Source/Host/CanvasHost.jet:16-17, 209-220`: the same catch-all.
- `Compiler/JetCLI/Source/CLI/BuildWeb.jet:11, 223-231`: `cli_web.app().static_files("", build_dir)`.

All three become `server.listen(…)`, with a handler or `server.static_dir(…)`. Compiler packages must never depend on the battery (I6: path dependencies only; the toolchain cannot build itself against a package resolved at run time).

### 4.5 Callers

591 tracked files mention `core.web`:

- Core 13, Compiler 24, Examples 38, Jetpack 7, Tools 18, Docs 30 (dated Audits and Research stay as they are).
- Tests 461:
  - `Tests/Conformance/Corpus/Core/Web`: 188 files.
  - `Tests/Cases/WebApp` 58, `HTTPServerLifecycle` 18, `WebDev` 13, `WebAppGraph` 12, `HTTP` 12, `CoreLib` 11, and smaller trees.
- `HTTPRouter` adds 12 more files in Examples, Tests and Docs/Spec.

Battery facts:

- `Jetpack/Provider/Batteries/web/package.jet`: version `0.1.0`, `authority allow [Browser, DB, FS, IO, Net, Time]`. **Env is not in the list.**
- `Jetpack/Provider/Batteries/BatteryCatalog.jet:69-71, 136-142` embeds each battery file by name.
- `Jetpack/Provider/Batteries/backend/backend.jet:10-11, 381` imports core.web and `HTTPRouter`.
- `Docs/Spec/Reference/packages-and-builds.md:1171` already states that a loose file uses the battery with `use web#0.1.0`.
- `Tests/Cases/InlineDeps/script_inline_dep_resolves_a_battery.case` proves offline, lock-free resolution of a **single-module** battery.

---

## 5. Adversarial review of each claim

**A1. "HTTP stays in Core; Core serves one handler" (D-HTTP-HANDLER-ENTRY1=A).**

- *Attack:* the ratified door is `listen`, `static_dir`, `serve_once` and `RoutePattern`. Three facilities the app uses today are missing from it:
  - lifecycle hooks (`__on_serve`, `__on_stop`, `__on_upgraded`);
  - hashed static assets (`static_hashed`, `static_hash`, `etag_matches`);
  - the in-process request constructor (`server_request`, 23 sites).
- *Resolution:*
  - `on_serve` and `on_stop` can be expressed in the battery: `listen` returns the `HTTPServer`, and the battery runs its start work before `serve()` and its stop work after `wait()`.
  - `on_upgraded` cannot, because the WebSocket handler returns before the connection closes. That has to be a public way to observe the close, which is a Core API addition and an owner gate (G-6).
  - Hashed assets are content addressing on top of `static_dir`. The battery can compute hashes with public `core.crypto` and rewrite URLs, but `etag_matches` is duplicated in Core's static answer. That is a duplicate I8 mechanism; prefer `static_dir` honoring a precomputed hash map (G-7).
  - The test client can move to the battery only if `HTTPRequest` has a public constructor for an inbound request. If not, that is G-8.
- *Verdict:* the claim holds, but **the ratified door is incomplete**. G-6, G-7 and G-8 must be decided as criteria on this card or as follow-up ballots before Phase 2.

**A2. "No private Core call in the package."**

- *Attack:* section 4.2 lists about 260 private sites.
- *Resolution:* each falls into one of three classes:
  - (a) moves with the table (route, mux, layer, CORS, request id, openapi path);
  - (b) has a public equivalent (`time.instant()` for `clock_mono_ns`; ordinary handler values for `__handler`);
  - (c) is a **host power** with no public equivalent (env roles, coded stops, the trace exporter, push wire, app graph members).

  Class (c) is not an implementation detail.
- *Verdict:* true only after B-1. Class (c) is the real cost and the ballot texts did not list it.

**A3. "Compiler rules key on four battery-declared markers."**

- *Attack:* `RouteTable` (`Web.jet:312`), `Form` (`Web.jet:322`, with `impl Marker { check }`) and `ColumnOf` (`Table.jet:74`) exist. `#WebApp` is not started. `sema_web_marker_is` (`HTTPMount.jet:609`) still decides "is this our marker?" by comparing the declaring module to the string `"core.web"`.
  - Swapping the string for `"web"` would pass the c2 grep and still be a module-name key. That is dishonest, and it is spoofable: a path dependency named `web` gets the compiler rules.
- *Verdict:* the claim is only real with a provenance-checked identity (A5).

**A4. "`web.form(Model, action:)` keeps working."**

- *Attack:* `form` is not a declaration. It is the intrinsic row `Intrinsics.rows:153`, and intrinsic rows only name Core modules.
  - Jet library code cannot take a type as a value or reflect a struct's fields; `Core/Reflect` exposes only `inspect`.
  - So there is no library expression of `web.form(Person, action: save)`.
- *Options:*
  - (i) Sema treats a call `m.form(T, action: f)` as the Form rule exactly when `T` carries the `#Form` marker and `m` resolves to the module that declares that marker. The rule runs before member lookup, as `AppRoutes.jet:1200-1210` already does. The user's spelling does not change. The lowering targets resolve from the marker's module through `sema_registration_resolve_export(…, rule.module_identity, …)`, as `sema_rule_lowered_call` does (`Calls/RuleExprs.jet:806-826`, used by `Core/DB/DB.jet:9774` and `Core/Data/Data.jet:6394, 6416`).
  - (ii) Change the spelling to `web.form<Model>(action:)`. That is a public spelling change, so it is an owner gate.
- *Verdict:* take (i). It is inside the ratified "checks stay compiler code, keyed on the marker". Record one I8 debt: `CompilerLowering` (`Core/Prelude/Prelude.jet:1597-1642`) carries no type arguments, so it cannot express `typed<Model>`. That forces a second lowering path. Extending `CompilerLowering` with type arguments would remove the special case, and it belongs on this card as a criterion (G-5).

**A5. Marker identity: what makes the battery's `RouteTable` *the* RouteTable?**

- *Options:*
  - (a) Module-path string. Rejected under A3.
  - (b) **Provenance:** the marker's declaring package was resolved from the toolchain battery root (`Jetpack/Provider/Source/PackageFetch/Battery.jet`: lock source registry `batteries`, authority `toolchain`, tier `core`).
  - (c) Core declares the marker structs and the battery re-exports them. That contradicts "battery-declared".
  - (d) Structural: any marker named `RouteTable` gets the rules. Spoofable and confusing.
- *Attack on (b):* D-WEB-RUNTIME-API1=A rejected first-party runtime bindings as "a second trust tier". Is a provenance check the same thing?
  - No. The rejected tier granted **powers** (host bindings) that third parties could not get.
  - (b) grants **checks**: more diagnostics, never more authority.
  - A third party that declares a look-alike marker gets the ordinary, less-checked behavior. It does not gain unsafety.
  - The prelude principle that only Jet's own markers change how the compiler checks code is then satisfied by treating first-party batteries as "Jet's own" for checking.
- *Verdict:* take (b). Carry the driver's battery provenance onto the sema package fact, and key on (provenance = toolchain battery) ∧ (marker name).
  - Add a spoof case: a path dependency named `web` that declares `RouteTable` gets no route rules.
  - Ask the owner to confirm the checks-not-powers reading (Q-2), because it is adjacent to the rejected option.

**A6. Generated adapters work from a package.**

- *Attack:* `Methods.jet:1563-1725` writes `fn(__AppCall) -> __AppReply` adapters **into the user's module**, calling private protocol methods.
  - In the battery those methods cannot be `__`-named (E0067).
  - If they are `priv`, the user module cannot see them; if they are public, users can call them.
- *Resolution:* nodes that sema generates for a marker are checked with the **marker module's visibility**. This is the same rule `sema_rule_lowered_call` already applies to lowering targets, so it is the one existing mechanism (I8). Rename the protocol methods to plain `priv` names.
- *Verdict:* necessary work, absent from every earlier brief. It is a criterion (G-4).

**A7. `#ColumnOf` as a parameter marker works from a package.**

- *Attack:* the card log records an ICE in the earlier WIP, "sema totality ICE unsupported program form applied rules". A known ICE is a violation of I2.
- *Verdict:* this is a **prerequisite**. Prove a package-declared parameter marker before the move (W2 brief).

**A8. The CLI app graph detects apps.**

- *Attack:* `WebGraph.jet` and `Entry.jet:1124-1139` match tokens (`web.app(`, `"core.web"`). After the move:
  - an alias such as `use site: web#0.1.0` misses;
  - any user module named `web` matches falsely.
- *Verdict:* consume a sema fact keyed on `#WebApp` on `web.app()`, per the card's 2026-11-15 handoff. This keeps I3 intact: sema owns the fact and the CLI only reads it.

**A9. "Beginner path unchanged."**

- *Attack:* every loose app file gains `use web#0.1.0` in place of `use web: core.web`, and packages gain a `deps` entry. Two further risks:
  - a multi-module battery reached through an inline dependency (`web.forms`, `web.store`) is unproven (the battery case covers one module);
  - a version pin in hundreds of tests means every battery version bump churns them (Q-4).
- *Verdict:* one line changes for beginners, which is acceptable. **Prove multi-module inline resolution first** (W3, step 1).

**A10. Authority and effect budgets don't change.**

- *Attack:* the battery's `authority allow` lacks `Env`. If the battery read `JET_APP_PORT` itself through `core.sys`, then either:
  - the battery manifest gains Env and every user's root budget is charged Env; or
  - the read is refused.

  Today the toolchain reads these env vars through builtin roles that skip package authority.
- *Verdict:* the env reads must stay in Core under their roles (B-1, option A). Otherwise this is a silent authority regression.

**A11. Diagnostics stay complete (I4).**

- *Attack:* the ratified door turns run-time route stops into E3001 panics. That was accepted for computed routes. Applying the same treatment to E2416 and E2809 changes:
  - exit 78 into the panic exit;
  - the registered code into E3001.

  At least 7 cases change expectation for a reason the spec never ratified.
- *Verdict:* E2416 and E2809 stay coded in their Core homes (B-1). The route-stop E3001 change is ratified and needs case updates citing the decision's behavior, not its ID.

**A12. One meaning across tiers (I9).**

- *Attack:* a package compiles from source on every build, while Core is prebuilt. There is no semantic difference, since the same Jet runs at every tier. The cold-build cost rises, though: about 11.4k lines per program that uses `web`.
- *Verdict:* there is no I9 issue. Record cold `jet build` time for one web example before and after, on the batch compiler, as a measurement. It does not gate (architectural card).

**A13. "`git grep -n "core.web"` prints nothing" is a precise proof.**

- *Attack:* `.` is a regex wildcard. It also matches `core_web` and `core-web` identifiers in Core, Compiler and Examples, and comments such as `TypeRelations.jet:1274`, `Builtins.jet:83` and `Host.jet:6772`.
- *Verdict:* workers must clear those too. Do not weaken the proof to `-F`.

**A14. D-ONEAPP-MODEL1=A versus "Core's app module".**

- *Attack:* under the earlier decision, a reader expects a package named `app`. Under the later one, Core keeps `app` (`Intrinsics.rows:126`, `Calls/Live.jet:143` keyed on `"app"`).
- *Verdict:* follow the later, specific decision. **Q-1:** the owner confirms, and the stale wording is superseded on Tower by the owner (not by workers).

---

## 6. What the plan keeps and deletes (one mechanism each)

|Meaning|Single home after the cutover|Deleted form|
|---|---|---|
|Serve a handler|`core.http.server.listen`|`__bind`, `server_bind`, `server_on`, `core.web` hosting in compiler packages|
|Serve a folder|`core.http.server.static_dir`|`mount_static_files` as a Core route helper|
|Answer one connection|`HTTPServer.serve_once`|`server_serve_once`|
|Match one route pattern|`core.http.server.RoutePattern` (`route_pattern`, `match`, `overlaps`)|`priv RoutePattern: Grammar` as a private-only matcher (`Core/HTTP/Syntax/Route.jet:6`) becomes the public type's engine|
|Route table, 404/405/OPTIONS/HEAD, middleware, CORS, request id, openapi|battery `web`|`HTTPMux`, `core.http.router()`/`HTTPRouter`, `route_add*`, `layer_add*`, `cors_handler`, `request_id_handler`|
|Browser host, storage|`core.browser.*` (done)|nothing left|
|Live, subscribe, push, invalidate, state, live_stats|Core `app` (done)|nothing left|
|Marker-keyed compiler rules|identity = toolchain-battery provenance + marker name|`SEMA_WEB_MARKER_MODULE`, Core type heads for Web types|
|Platform env reads and their coded stops|Core homes per B-1|`#Builtin.Role` on `Core/Web/Web.jet` functions|

Retired forms get only the ordinary unknown-name diagnostic: no teaching error, no snapshot, no `jet fix` rewrite (owner order 2026-11-06).

---

## 7. Gaps: criteria to attach, and owner ballots

The orchestrator attaches criteria; workers never write to Tower.

**Criteria to add to this card.** Each closes a hole the current criteria leave open; none narrows an existing one.

- **G-1:** No `__` name, `jet.runtime.*` binding, `__core_*` module, `jet_builtins` use or `#Builtin.Role` in `Jetpack/Provider/Batteries/web/**`.
  - Proof: `git grep -n -E "__[a-z]|jet\.runtime\.|__core_|jet_builtins|Builtin\.Role" -- Jetpack/Provider/Batteries/web` prints nothing.
- **G-2:** A spoof case.
  - A path package named `web` that declares `RouteTable`, `Form`, `ColumnOf` and `WebApp` gets none of the four rules. E2474/E2475/E2804 do not fire for it.
  - The real battery gets all four.
- **G-3:** `core.http.router()`/`HTTPRouter` is removed with `HTTPMux`, with all 12 callers migrated to `web.app()`. The sema rules keyed on `"HTTPRouter"` are deleted (`HTTPMount.jet:2652-2815`, `MethodRoutes.jet:261`, `Checking.jet:2079`, `Effects/Checks.jet:6287`).
  - The orchestrator cards the D-ROUTE-ONE1=A conflict if it wants a separate owner.
- **G-4:** Sema-generated adapter nodes resolve with the marker module's visibility. A case proves that user code cannot call the adapter protocol methods.
- **G-5 (I8):** `CompilerLowering` carries type arguments, and the `#Form` lowering uses it. This deletes the bespoke `typed<Model>` path in `AppRoutes.jet`.
- **G-6:** A public way to observe a WebSocket handler's connection close, replacing `__on_upgraded`. API surface, so it needs a ballot if any new public name is required.
- **G-7:** Hashed static assets have one home: `static_dir` serves precomputed hashes, and the battery computes them with public `core.crypto`. There is no second ETag implementation.
- **G-8:** A public inbound `HTTPRequest` constructor for in-process tests, or a battery test client over `listen` plus `serve_once`. Prefer the latter: it needs no new Core API.
- **G-9:** A package-declared parameter marker (`#ColumnOf`) checks without an ICE. A UI snapshot or case proves it at check time.
- **G-10:** Multi-module battery resolution through an inline dependency (`use web#0.1.0`, then `web.forms.*`), proven by a case that runs offline and lock-free.
- **G-11:** A cold-build time measurement for one web example before and after the move, recorded but not gated.

**Owner ballots and questions.** These are decisions the owner must make; workers stop at them.

- **B-1: Core homes for host powers the battery cannot hold.** Covers the env roles (AppPortEnv, AppDevEnv, AppTraceEnv), E2416 and E2809 coded stops, the OTLP trace exporter, and the push wire.
  - **Option A (recommended):** each owning Core module gains one narrow public call that keeps the role and the coded stop.
    - Port and dev mode in `core.http.server`: the platform port with E2809, and the dev flag.
    - Settings decode with its E2416 stop in `core.sys`, beside `decode` (`Core/Sys/Sys.jet:3323`).
    - The trace exporter in `core.log`, which owns `TraceSpan`.
    - Push start and refusal in `app`.

    Exact names go on the ballot; this review invents none.
  - **Option B:** the battery reads env through `core.sys` with Env authority and panics. This charges users Env, changes exit 78 to the panic exit, and changes 7+ goldens.
  - **Option C:** a public Core "coded stop with a registered code" primitive. It is general, and it is the power D-WEB-RUNTIME-API1=A declined to publish.
- **Q-1:** Confirm that the package is `web` and that Core keeps `app`, superseding the D-ONEAPP-MODEL1=A wording.
- **Q-2:** Confirm that provenance-keyed *checks*, as opposed to *powers*, for first-party batteries are not the rejected second trust tier.
- **Q-3:** `core.web.devserver` (43 lines, a toy, 4 corpus files): move it to `web.devserver` or delete it. The plan moves it by default, since deletion is a public API removal.
- **Q-4:** Battery version policy. Does `web` track the toolchain version, or semver of its own? Every pin in Examples and Tests churns on each bump. Recommendation: keep `0.1.0` through this cutover and decide before `a0.0.N`.
- **G-6 ballot:** if the connection-close observer needs a new public name.

---

## 8. Binding cutover list

Every path below changes in the landed batch, or the batch does not land. Line ranges are from the base commit; workers re-read before editing.

**Core:**

- `Core/HTTP/Server.jet`:
  - add `listen`, `static_dir`, `HTTPServer.serve_once` and the public `RoutePattern` (`route_pattern`, `match`, `overlaps`);
  - delete `HTTPMux` (:406), `route_add*` (:448-531), `route_stop` (:532), `mux_*` (:1078 and its friends), the `__on_*` hooks (:1085-1110), `__dispatch` (:1475), `server_on` (:1191), `cors_handler`, `request_id_handler`, `__route_handler_contract` (:1982) and `__route_add_admitted` (:500);
  - the static answer becomes `static_dir`'s body.
- `Core/HTTP/HTTP.jet`: delete `HTTPRouter` (:1720), `router` (:2166) and `router_mux` (:2171). The `server_request` / `__request` helpers remain only if Core still needs them internally.
- `Core/HTTP/Syntax/Route.jet`: the private grammar becomes `RoutePattern`'s engine.
- `Core/Web/*.jet`: all eight files deleted.
- `Core/App/App.jet`: replace the `__` members consumed by the web layer (section 4.2) with public or package-visible API, or keep them consumed only in Core per B-1.
- `Core/Sys/Sys.jet`, `Core/Log/*.jet`, `Core/Builtins/Builtins.jet:83, 399-401`: B-1 homes and roles.
- `Core/package.jet:8`: drop `"core.web"`.

**Compiler:**

- `Compiler/Prelude/Core.rows:316-341`, `Compiler/Prelude/CoreUnits.rows:168-180`: delete the core.web rows.
- `Compiler/Prelude/Intrinsics.rows:103` (`HTTPMux`), `:153` (`core.web` row).
- `Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet:595-630, 2652-2815`.
- `Compiler/JetSema/Source/Sema/Calls/AppRoutes.jet:1200-1421`.
- `Compiler/JetSema/Source/Sema/Calls/Methods.jet:1563-1725, 1922`.
- `Compiler/JetSema/Source/Sema/Calls/Core.jet:1545`, `Calls/Direct.jet:2594`, `Calls/Checking.jet:2079`.
- `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:261`.
- `Compiler/JetSema/Source/Sema/Effects/Checks.jet:762, 6287, 9810-9812`.
- `Compiler/JetSema/Source/Sema/TypeRelations.jet:1274, 1332`.
- `Compiler/JetSema/Source/Sema/CoreHeads.jet:61-62`.
- `Compiler/JetSema/Source/Sema/Calls/RuleExprs.jet:806-826` (shared resolution reused, not forked).
- `Core/Prelude/Prelude.jet:1597-1642` (`CompilerLowering` type arguments, G-5).
- `Compiler/JetDriver/Source/Driver/Pipeline.jet:9807-9817`.
- `Compiler/JetDriver/Source/Driver/CoreReach.jet:551-552, 779`.
- Driver package facts: battery provenance on the sema package fact. The file is chosen by W2 after reading the driver's package model.
- `Compiler/JetIR/Source/CompilerOwned.jet:85-86`.
- `Compiler/JetBackend/Source/CoreLayoutABI.jet:331-349`, `Compiler/JetRuntime/Tests/JetCoreLayout.h:217-229`.
- `Compiler/JetFoundation/Source/ClosedListViews.jet:34-39, 75`.
- `Compiler/JetFoundation/Source/Registry/CoreRecordRows.jet:1012-1059+`.
- `Compiler/JetFoundation/Source/Rings/RingLayer.jet:122-129`.
- `Compiler/JetFoundation/Source/Registry/EnvironmentVariables.jet:113`.
- `Compiler/JetCLI/Source/CLI/WebGraph.jet:640-697, 788, 1383, 1393, 1419-1427, 1586, 1610`; `Entry.jet:1124-1139`.
- `Compiler/JetCLI/Source/CLI/Host.jet:4368, 6772`; `NewApp.jet:401`; `BuildWeb.jet:11, 223-231`.
- `Compiler/JetDevServer/Source/WebHost03.jet:4-32` and the design comment at `Compiler/JetDevServer/Source/WebHost.jet:6` ("The listener is a core.web App"); `Compiler/JetCanvas/Source/Host/CanvasHost.jet:16-17, 209-220`.
- Test strings: `Compiler/JetParser/Tests/Formatter/Structure.jet:278`; `Compiler/JetParser/Tests/Formatter/Entry.jet:420`; `Compiler/JetDriver/Tests/EffectAccessAndRepeatable.jet:494, 517, 540, 598`.
- Comments outside `Core/Web` that c2's grep also prints (each needs rewording, not deleting, and each has one owner in section 9): `Compiler/JetFoundation/Source/Registry/CoreModules.jet:1228` (W6); `Compiler/JetRuntime/Source/Public/Sys.jet:10`, `Compiler/JetRuntime/Source/World.jet:536` and `Core/Image/Image.jet:36` (W9); `Core/App/App.jet:3689, 3859, 3941, 4010, 8722, 9186, 9521` and `Core/HTTP/Server.jet:1189, 3198` (W4); `Core/Builtins/Builtins.jet:638` (W3, beside its `:83`).

**Jetpack:**

- `Jetpack/Provider/Batteries/web/`:
  - `package.jet` keeps name `web` and version `0.1.0` (Q-4); authority changes only if B-1 picks option B;
  - `web.jet` is replaced;
  - add `forms.jet`, `query.jet`, `router.jet`, `store.jet`, `table.jet`, `virtual.jet`, `devserver.jet` (Q-3), plus the battery's tests.
- `Jetpack/Provider/Batteries/BatteryCatalog.jet:69-71, 136-142`: list each new file.
- `Jetpack/Provider/Batteries/backend/backend.jet:10-11, 381`: `use web#0.1.0`, or a manifest dep; `HTTPRouter` removed.
- `Tests/Cases/InlineDeps/Battery.fixture/orders.jet`: the demo order helpers move into the fixture.
- `Jetpack/PackageModel/Source/Manifest/PackageParse.jet:640`; `Jetpack/PackageModel/Tests/PackageFacts.jet:478, 485`.
- `Jetpack/Store/Tests/NixCacheTestSupport.jet:13`, `NixStoreProjection.jet:15`, `StaticCachePublication.jet:6`.

**Examples, Tests, Tools, Docs:**

- Examples: all 38 `core.web` files plus the `HTTPRouter` users. Goldens are updated only where the battery's behavior is ratified to differ (route-stop E3001).
- `Tests/Conformance/Corpus/Core/Web/**` (188 files) → battery tests or `Tests/Conformance/Corpus/Batteries/Web/**`. W5 picks one location after reading the corpus runner, and uses it for every file.
- `Tests/Cases/**` (all trees in 4.5); `Tests/Guards/APILints/ceilings.tsv:119-122`; `Tests/Guards/closed_lists/kernel.tsv:574-582`; `Tests/known-failing.tsv` rows (removed only after a passing run).
- Tools:
  - `Tools/Agent/core-coverage-ratchet.json`, `CoreCoverage.jet:42, 2352-2356`, `CoreSurfaceLedger.jet:292, 1768, 5776`, `CoreModuleCheck.jet:325`;
  - `Tools/Gauntlet/Entries/HTTPService`, `Tools/Gauntlet/Entries/SourceMapLive`, AgentEval programs;
  - `Tools/Hardening/special-routes.tsv:21` (see §4.3: wrong path today; W2 fixes it in Phase 0, W9 deletes it in Phase 2).
- Docs:
  - `Docs/Spec/architecture.md:221-228`, `spec.md:2437, 6462` (`spec.md` is shared with the encoding review; see "Sequencing" in section 9);
  - `Docs/Spec/Reference/core-library.md` (17 hits, including `:2385-2387, 4158`), `packages-and-builds.md:108, 145`;
  - `core-library-native-contract.md`, `browser-and-terminal.md`, `web-backend-wasm.md`, `jetpack-epoch5.md`, `release-policy.md`, `Docs/Spec/Reference/Surfaces/*.json`.
  - Not `Docs/Audits/**` or `Docs/Research/**`.

---

## 9. Phased implementation and disjoint worker briefs

Rules for every brief:

- At most 3 workers at once, on disjoint paths, sharing one worktree.
- Workers make no compiler builds of their own. The orchestrator runs one dev build per phase under the `mkdir` lock: `jet build --profile dev Compiler -- --rebuild-core`.
- No unfiltered suites.
- Record the compiler identity, each command and its result.
- No card numbers or decision IDs in code, tests or comments.

### Phase 0: the doors, while Web still lives in Core (3 workers, parallel)

**W1: the Core HTTP door and compiler hosts.**

- Paths: `Core/HTTP/Server.jet` (additions only in this phase), `Core/HTTP/Syntax/Route.jet`, `Compiler/JetDevServer/Source/WebHost03.jet:4-32`, `Compiler/JetDevServer/Source/WebHost.jet:6` (comment), `Compiler/JetCanvas/Source/Host/CanvasHost.jet:16-17, 209-220`, `Compiler/JetCLI/Source/CLI/BuildWeb.jet:11, 223-231`, plus new `Examples/Network/HTTP/` example(s) and their goldens. W1 keeps `web_host_authorized` (`WebHost03.jet:298-337`) callable as it is; the notebook review's editor server reuses it.
- Steps:
  1. Add the ratified signatures verbatim:
     - `listen(on: String | TCPListener, handler: HTTPHandler, *, tls:, deadline:) -[Net]> HTTPServer HTTPError!`
     - `HTTPServer.serve_once(self) HTTPError! -[Net, FS.Read, Time]>`
     - `static_dir(root, *, prefix, index, dotfiles, follow_links) -> HTTPHandler Never!`
     - `RoutePattern` with `route_pattern`, `match`, `overlaps`
  2. Only `match` writes the request's route and params fields.
  3. Move the three compiler hosts off `core.web` onto `listen` and `static_dir`.
  4. Add one example (I5) serving a folder with no package, and one serving a handler. Each has goldens showing its own output.
- Verify:
  - `jet check --keep-going`
  - `jet test Compiler --profile golden --filter Network/HTTP` on O0, O1 and O2
  - `jet test Compiler --profile cases --filter HTTPServerLifecycle/`
  - `git grep -n "core\.web" -- Compiler/JetDevServer Compiler/JetCanvas Compiler/JetCLI/Source/CLI/BuildWeb.jet` prints nothing

**W2: marker identity, the `form` call, adapters, `#WebApp`, the CLI graph.**

- Paths:
  - `Compiler/JetSema/Source/Sema/Calls/{HTTPMount,AppRoutes,Methods,Core,Direct,RuleExprs}.jet` (the ranges in §8);
  - `Compiler/JetSema/Source/Sema/{CoreHeads,TypeRelations}.jet`;
  - `Compiler/JetSema/Source/Sema/Effects/Checks.jet:762, 9810-9812`;
  - the driver's package-fact file for provenance;
  - `Compiler/JetCLI/Source/CLI/{WebGraph,Entry}.jet` (ranges in §4.3);
  - `Core/Prelude/Prelude.jet:1597-1642`;
  - **only** the marker block `Core/Web/Web.jet:305-335` and the `app:` function head, for `#WebApp`;
  - new UI snapshots and cases under `Tests/UI/…` and `Tests/Cases/WebApp/`;
  - `Tools/Hardening/special-routes.tsv:21`: point the path column at `Compiler/JetSema/Source/Sema/Calls/AppRoutes.jet` and the needle at the re-keyed check, in the same change that removes `SEMA_WEB_MARKER_MODULE`.
- Steps:
  1. Replace `SEMA_WEB_MARKER_MODULE` with identity = (declaring package provenance ∈ {Core, toolchain battery}) ∧ marker name. Phase 2 drops Core from the set.
  2. Route `m.form(T, action:)` through the `#Form` marker (A4 option i), with targets resolved from the marker's module.
  3. Check generated adapters with marker-module visibility (G-4).
  4. Add type arguments to `CompilerLowering` and port the `#Form` lowering onto it (G-5).
  5. Fix the `#ColumnOf` parameter-marker ICE with a package-declared probe (G-9).
  6. Declare `#WebApp`, put it on `web.app()`, and emit the sema fact. `WebGraph` and `Entry` read the fact instead of tokens.
  7. Add the spoof case (G-2).
- Verify:
  - `jet check --keep-going`
  - `jet test Compiler --profile cases --filter WebApp/`
  - `jet test Compiler --profile cases --filter WebAppGraph/`
  - `jet test Compiler --profile ui --filter E2474`, and the same for `E2475` and `E2804`
  - `git grep -n "SEMA_WEB_MARKER_MODULE" -- Compiler` prints nothing
  - `jet test Tests/Guards`

**W3: battery resolution probes and the B-1 Core homes.** Steps 2–3 are blocked until B-1 is decided.

- Paths:
  - `Tests/Cases/InlineDeps/` (new case and fixture);
  - `Jetpack/Provider/Batteries/BatteryCatalog.jet:69-71, 136-142`;
  - `Jetpack/Provider/Source/PackageFetch/Battery.jet` (read-only unless the probe fails);
  - after B-1: `Core/Sys/Sys.jet` (beside :3323), `Core/Log/*.jet`, `Core/Builtins/Builtins.jet:83, 399-401, 638`, `Compiler/JetDriver/Source/Driver/Pipeline.jet:9807-9817`, `Compiler/JetFoundation/Source/Registry/EnvironmentVariables.jet:113`, and `Core/App/App.jet` push-start lines only.
- Steps:
  1. Prove G-10 with a two-module throwaway battery fixture: `use web#0.1.0` plus a submodule reach, offline and lock-free, and no L0203.
  2. Implement the B-1 option the owner picks, keeping E2416 and E2809 coded with their exit codes.
  3. Move `#Builtin.Role` onto the new Core functions.
- Verify:
  - `jet test Compiler --profile cases --filter InlineDeps/`
  - `jet test Compiler --profile cases --filter WebApp/typed_settings_decode_before_serve_and_bind`
  - `jet test Compiler --profile cases --filter RuntimeStops/web_stops_name_their_call_on_every_tier`
  - `jet check --keep-going`

Gate to Phase 1: one orchestrator dev build, then `jet check --keep-going` and `jet test Tests/Guards` with zero new failures against the last full-suite baseline.

### Phase 1: the source move (3 workers, parallel; nothing lands until Phase 2 is done)

**W4: the battery app core.**

- Paths:
  - `Core/Web/Web.jet` → `Jetpack/Provider/Batteries/web/web.jet`;
  - the `Core/HTTP/Server.jet` deletions (§8), with the table code moved into the battery;
  - `Core/HTTP/HTTP.jet:1720-2175` (HTTPRouter removal);
  - `Core/App/App.jet`, only the `__` members in §4.2 and the `core.web` comments at `:3689, 3859, 3941, 4010, 8722, 9186, 9521` (W3 holds the push-start lines; the two never run at once);
  - the `core.web` comments at `Core/HTTP/Server.jet:1189, 3198`.
- Steps:
  1. Translate every class (a) / (b) / (c) site per §5 A2.
  2. Rename every `__` name to `priv`.
  3. Replace `clock_mono_ns` with `time.instant()`.
  4. Turn route stops for computed patterns into the package's own diagnostic text plus a panic, as ratified.
  5. Delete `HTTPMux` and `HTTPRouter`.
- Verify:
  - G-1 grep
  - `git grep -n -E "HTTPMux|HTTPRouter" -- Core Compiler Jetpack` prints nothing

**W5: the battery leaf modules and the corpus.**

- Paths: `Core/Web/{Forms,Query,Router,Store,Table,Virtual,DevServer}.jet` → `Jetpack/Provider/Batteries/web/*.jet`; `Tests/Conformance/Corpus/Core/Web/**` → its chosen battery location; `BatteryCatalog.jet` (handed over from W3 after Phase 0).
- Steps:
  1. Move the files.
  2. Rename `__input_with_rule`.
  3. Replace `__core_encoding_stream.object_entries` (`Router.jet:512`) with the public `core.encoding` API. If the encoding review's W2 has not yet removed the hand-written escapers (`Query.jet:636` `esc_json`, `Store.jet:821` `esc_json`, `Router.jet:523` `json_escape`), W5 removes them here under that card's proof instead (see "Sequencing").
  4. Migrate the 188 corpus files.
- Verify:
  - G-1 grep on the moved files
  - `jet test Compiler --profile golden --filter Web` on the moved corpus location

**W6: compiler registry and row removal.**

- Paths: `Compiler/Prelude/{Core,CoreUnits,Intrinsics}.rows`, `RingLayer.jet`, `ClosedListViews.jet`, `CoreRecordRows.jet`, `CompilerOwned.jet`, `CoreLayoutABI.jet`, `JetCoreLayout.h`, `CoreReach.jet`, `Compiler/JetFoundation/Source/Registry/CoreModules.jet:1228` (comment), `Core/package.jet:8`, `Tests/Guards/APILints/ceilings.tsv:119-122`, `Tests/Guards/closed_lists/kernel.tsv:574-582`.
- Steps:
  1. Delete every core.web row in §4.3.
  2. Flip W2's identity set to the toolchain battery only.
- Verify: `git grep -n "core.web" -- Compiler/Prelude Compiler/JetFoundation Compiler/JetIR Compiler/JetBackend Compiler/JetRuntime Core/package.jet` prints nothing.

### Phase 2: the caller cutover (3 workers, parallel; lands with Phase 1 as one batch)

**W7: Examples and Docs/Spec.**

- Paths: `Examples/**` (38 plus `HTTPRouter` users) and `Docs/Spec/**` per §8, excluding Audits and Research.
- Spelling:
  - loose files: `use web#0.1.0`, plus submodules through `web.forms`, and so on;
  - packages: a `deps` entry added with `jet add web`.
- Verify:
  - `git grep -n "core.web" -- Examples` prints nothing
  - `jet test Compiler --profile golden --filter web` and `--filter Browser`, on O0, O1 and O2

**W8: Tests/Cases and Tests/Guards.**

- Paths: every `Tests/Cases/**` file in §4.5; the 7 exit-78 cases are checked to still hold under B-1 option A; `Tests/known-failing.tsv`, rows only after a passing run.
- Verify:
  - `jet test Compiler --profile cases --filter WebApp/`, plus `HTTPServerLifecycle/`, `WebDev/`, `WebAppGraph/`, `HTTP/`, `WebBuild/`, `Run/Web/`, `Run/Net/`, `WsLaw/` and `UI/Effects/`
  - `jet test Tests/Guards`

**W9: Tools, Jetpack tests, compiler test strings, CLI scaffolds.**

- Paths: the Tools and Jetpack items in §8 (including the deletion of `Tools/Hardening/special-routes.tsv:21`); `Compiler/JetCLI/Source/CLI/{Host,NewApp}.jet` text; `Compiler/JetParser/Tests/Formatter/Structure.jet:278` and `Compiler/JetParser/Tests/Formatter/Entry.jet:420`; `Compiler/JetDriver/Tests/EffectAccessAndRepeatable.jet:494-598`; the comments at `Compiler/JetRuntime/Source/Public/Sys.jet:10`, `Compiler/JetRuntime/Source/World.jet:536` and `Core/Image/Image.jet:36`.
- Verify:
  - `git grep -n "core.web" -- Core Compiler Examples` prints nothing (c2)
  - `git ls-files Core/Web` prints nothing (c1)
  - `git grep -n -E '^(live|subscribe|invalidate): fn' -- Core` prints nothing (part of c11's proof; c11 itself stays open on Q-1)
  - `jet Tools/Agent/LaneCheck.jet --personal-info`

**Batch close gate (orchestrator):**

1. One dev build.
2. `jet check --keep-going`.
3. `jet test Tests/Guards`.
4. The c1 and c2 golden runs on O0, O1 and O2.
5. `jet test Compiler --profile cases --filter WebApp/`.
6. Re-runs of the met criteria c3, c5, c8 and c19.
7. The c20 browser cases.

Every result is compared against the last full-suite baseline, with zero new failures.

### Phase 3: feature criteria (at most 3 workers at once, after the batch lands)

- **F1: c10.** `Tests/Cases/WebApp/store_generic_impl.case` (new), battery-side only: one `WebStore<T>` impl serves two state types, and the battery holds no per-type copy. Proof: `jet test Compiler --profile cases --filter WebApp/store_generic_impl`.
- **F2: c17 and c16.** New `Tests/Cases/WebApp/one_source_web_and_linux.case` (one app source built for web and Linux desktop, both outputs checked), and the new AppSuite example under `Examples/Apps/Web/` (routes, queries, forms, tables and stores in one app) with goldens on O0, O1, O2 and web. Proof: `jet test Compiler --profile cases --filter WebApp/one_source_web_and_linux` and `jet test Compiler --profile golden --filter Web/AppSuite`. The example's path must make that filter select it; F2 checks the golden runner's naming before choosing the file name.
- **F3: c9, the web-tier fetch leg.**
  - Paths: the runtime web bindings and the wasm host provider under `Compiler/JetRuntime` / `Compiler/JetWasm` (exact files from that worker's read).
  - Design: a `jet.runtime.web` fetch binding through a host-provider leaf wrapped in `WebAssembly.Suspending` (JSPI), with events queued while a call is suspended.
  - Proof: c9's case (a client built for web and native calls one `#App` method on each and prints the same result and the same `app.CallError`), plus the `remote_call_typed_errors` (c18) and `live_takes_one_remote_call` cases on the web tier.
  - Browser floor as recorded: Chrome/Edge 137, Firefox 153, Safari 27; Node 25.0.0 / 24.20.0 by default.
- **F4: c4, E2815.** Sema only: `Compiler/JetSema/Source/Sema/Calls/AppCaller.jet` (`sema_app_caller_diagnostics`, `:88`), plus whatever the worker's read shows feeds it the checked bodies. The known-failing rows say the late pass "finds no call to `app.caller()` in the checked bodies", so the defect is in what the pass reads, not in the diagnostic. F4 shares no path with W1–W9 and does not depend on the move, so it may take any free slot from Phase 0 on. Proof: `jet test Compiler --profile cases --filter WebApp/caller_needs_a_signed_in_path` and `jet test Compiler --profile ui --filter web_app_caller_without_signed_in_path` pass on the batch compiler, a Public-path `app.maybe_caller()` case still checks clean, and `Tests/known-failing.tsv` rows 331 and 332 are removed after that passing run.
- **Not planned here:** c6 (the route-set half, and the mail `link:` owner question), c7 (handler typing across the UI and native controls; a UI/App feature card), c11 (Q-1), and c12–c15 (orchestrator and owner work on the parity audit, not code workers).

### Landing size, builds and rollback

AGENTS.md makes `dev` integration Priority 0 with small batches and one build each. Phases 1–2 pull against that, so the cost is stated here instead of averaged away:

- **Phase 0** lands on its own after **one** orchestrator dev build. Every change in it is additive or keeps Core in the marker identity set, so the tree after Phase 0 still serves `core.web` unchanged. That commit is the **rollback point**.
- **Phases 1–2** are one batch and **one** commit: about 11,440 moved lines, the router half of `Server.jet`, and the 591 tracked files that mention `core.web` (section 4.5). Workers make no builds; the orchestrator makes **one** dev build at the batch close gate, and any fix-and-rebuild is counted and reported. The batch cannot be split: landing Phase 1 alone would leave `dev` with `core.web` deleted and its callers unmigrated, which the greenfield cutover rule forbids. If the batch regresses after landing, it is reverted as that one commit, which returns `dev` exactly to the Phase 0 rollback point.
- **Phase 3** lands per worker or in small groups, one build per group, with no dependency on each other.

### Sequencing against other reviews (file collisions)

Concurrent writers need disjoint paths. These reviews of the same date own paths this plan also edits:

- **Encoding review (`Docs/Audits/2026-12-14-encoding-formats-review.md`, #6877), its W2** removes the hand-written JSON escapers in `Core/Web/Query.jet:636`, `Core/Web/Store.jet:821` and `Core/Web/Router.jet:523`, the files W5 moves. **That W2 lands before Phase 1.** It needs no build and no ballot, while Phase 1 waits on B-1. If Phase 1 starts first, that W2 drops these three files and W5 removes the escapers on the battery copies (W5 step 3).
- **Encoding review, its W3** edits `Docs/Spec/spec.md:1201-1238`; W7 here edits `spec.md:2437, 6462`. The hunks are disjoint but the file is one path: never at the same time.
- **CoreLib peer review (`Docs/Audits/2026-12-14-corelib-peer-gaps-review.md`, #3559):**
  - its W1 edits `Compiler/JetSema/Source/Sema/Calls/Core.jet` (`use` block and `:252-269`), which W2 here also edits (`:1545`). Its W1 needs no ballot and **lands first**; W2 rebases.
  - its W3 edits `Tools/Agent/CoreSurfaceLedger.jet` (`:188-203` and container maps) and regenerates `Docs/Spec/Reference/Surfaces/go-surface.json` and `rust-surface.json`. W9 here edits the same ledger (`:292, 1768, 5776`), and W7 removes the one `core.web` hit in each of the ten surface JSONs (csharp, elixir, go, js, julia, kotlin, r, ruby, rust, swift). Its W3 **lands first**; never concurrently.
  - its W4 adds rows after `Compiler/Prelude/Core.rows:72`; W6 here deletes `:316-341`. Never concurrently; the second to land rebases.
- **Notebook review (`Docs/Audits/2026-12-14-notebook-engine-review.md`, #6922):** its editor server reuses `web_host_authorized` (`Compiler/JetDevServer/Source/WebHost03.jet:298-337`) without editing it, and serves through `core.http.server`, so it adds no `core.web` caller to c2's grep. W1 here owns `WebHost03.jet` while it runs and keeps that function's signature.

---

## 10. Risks and measurements

|Risk|Likelihood|Mitigation|
|---|---|---|
|Multi-module inline battery resolution fails|medium|W3 step 1 runs before any move|
|`#ColumnOf` ICE recurs on a package parameter marker|known|G-9 in Phase 0|
|Cold build of every web test slows by compiling about 11.4k lines from source|certain|G-11 measurement, plus `jet perf` on one web example. Report it; do not gate (architectural card).|
|The batch is too large for Priority-0 landing|high|Phases 0 and 3 land on their own. Phases 1–2 are one greenfield batch by necessity (cutover rule), one build, one revertible commit, with Phase 0 as the rollback point ("Landing size, builds and rollback"). Keep it to this card.|
|A hidden private reach is found mid-move|medium|G-1 grep is the stopping rule. Any new class (c) item goes back to B-1, never to a new private escape.|
|`backend` battery breaks|certain without W9|It is in W9's paths|

---

## 11. Explicitly out of scope

- Changing any ratified spelling: `web.app()`, `app.get`, `app.bind`, `app.serve()`, `web.form(Model, action:)` and `openapi` stay as they are.
- Adding user-typable syntax. `#WebApp` is already ratified; new marker names are not.
- Editing `Tools/Tower/.tower/`, closing or reopening cards, or rewording criteria.
- Migrating dated `Docs/Audits/**` or `Docs/Research/**`.
