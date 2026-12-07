# Web framework parity audit (2026-12-05)

This audit compares Jet's web framework, element by element, with the best
framework for that element. The Jet framework here is the app graph in
`Core/App/App.jet` plus the web modules in `Core/Web/`. The audit was made
at the a0.0.47 candidate tree.

The reference set comes from the card's body. It is TanStack (Start, Router,
Query, Form, Table, Virtual, Store, DB, devtools), Next.js, Remix and React
Router, SvelteKit, SolidStart, Qwik, Astro, Nuxt, Angular, Phoenix LiveView,
Rails with Hotwire, Laravel with Livewire, Django, Leptos, Dioxus, htmx, and
Elysia and Hono.

## How to read a row

- **Best** is the framework whose version of the element is strongest. When
  two are close, both are named.
- **Jet today** cites code paths and an executable example. A row that cites
  no example has no runnable proof yet.
- **Status** is one of:
  - `parity`: Jet's element does what the best one does, and an example
    proves it.
  - `partial`: Jet's element exists, but its depth or its proof falls short.
  - `gap`: Jet has no working element.

  No row claims that Jet is better. A better-than claim needs a passing
  adversarial review under `Docs/Audits` first, and none has been written.
- **Downsides** are the known costs of the best implementation. Each one is
  paired with the Jet design that removes it. A design marked **ballot**
  adds syntax, public API or product behavior, so it waits for an owner
  ballot before anyone builds it.

## Summary

| # | Element | Best | Status |
|---|---------|------|--------|
| 1 | Routing and typed search params | TanStack Router | partial |
| 2 | Data loading and caching | TanStack Query | partial |
| 3 | Mutations and optimistic updates | TanStack Query; Remix actions | partial |
| 4 | Forms and validation | TanStack Form; Remix and Rails progressive forms | partial |
| 5 | Tables | TanStack Table | partial |
| 6 | Virtualization | TanStack Virtual | partial |
| 7 | State stores | TanStack Store; Svelte stores | partial |
| 8 | Client collections and sync | TanStack DB | partial |
| 9 | SSR | Next.js, SvelteKit, Remix | partial |
| 10 | SSG | Astro | gap |
| 11 | ISR and revalidation | Next.js | gap |
| 12 | Streaming | Next.js; SolidStart | gap |
| 13 | Islands | Astro | gap |
| 14 | Resumability | Qwik | partial |
| 15 | CSR | SolidStart; Leptos | partial |
| 16 | Server functions and actions | SolidStart, TanStack Start; Remix actions | partial |
| 17 | Real-time and live views | Phoenix LiveView | partial |
| 18 | Auth and sessions | Rails; Laravel; Django | partial |
| 19 | i18n | Angular; Nuxt i18n | gap |
| 20 | Images and assets | Next.js Image; Astro assets | partial |
| 21 | Styling | Svelte and Vue scoped styles; Astro | gap |
| 22 | Testing | Phoenix LiveView tests; Rails system tests | partial |
| 23 | Devtools | TanStack devtools; Angular DevTools | partial |
| 24 | Error boundaries | Remix and React Router; Next.js | partial |
| 25 | Deployment and edge targets | Hono; Nuxt Nitro | gap |
| 26 | Dev loop | Vite-based (SvelteKit, Nuxt, SolidStart); Phoenix live reload | partial |

## Rows

### 1. Routing and typed search params

- **Best:** TanStack Router. Route trees are typed end to end; search params
  are validated, typed state; links are type-checked.
- **Jet today:**
  - The app graph's `.screen(path, view)` is lowered in
    `Compiler/JetSema/Source/Sema/Calls/AppRoutes.jet`. Path params and
    `#App.Query` fields are typed fields of the view's state struct.
  - `app.url_of` builds an address from a state value; `app.go` and
    `app.current` navigate and read back the state.
  - A standalone router lives in `Core/Web/Router.jet`: `route`,
    `route_with_search_codec`, `navigate`, `preload`, `abort`, `link`.
  - Examples: `Tests/Cases/WebApp/app_graph_builds_screens_and_api.case`,
    `Tests/Cases/WebApp/screen_get_serves_html_and_resume_state.case`,
    `Examples/Apps/Web/AppRouteTable.jet`.
- **Gap:**
  - There are two route surfaces: the app graph and `Core/Web/Router.jet`'s
    string patterns with `[WebRouterField]`.
  - Search params on the standalone router are strings, not a typed struct.
  - Nested layouts and route-level loaders are not on the app graph.
- **Downsides → Jet design:**
  - Route trees generated from files, with codegen drift → routes are
    declared in source, and the state struct is the route's type. Nothing is
    generated.
  - Search-param validation is a runtime schema the developer writes → the
    `#App.Query` field types are the schema, and the compiler checks every
    `url_of`.
  - Two ways to declare a route → retire `Core/Web/Router.jet`'s untyped
    surface in favor of the app graph (**ballot**: removes public API).

### 2. Data loading and caching

- **Best:** TanStack Query, for keyed caching, stale time, dedupe and
  background refetch.
- **Jet today:**
  - `app.live` and `app.state` give a `Loadable<T, E>`, keyed by the Remote
    method and its arguments (`Core/App/App.jet:1676`). A write invalidates
    the live reads it touches (`__live_invalidate`, `Core/App/App.jet:1776`).
  - `Core/Web/Query.jet` keeps a string-keyed query cache: `load`,
    `mark_stale`, `refresh`, `cancel`.
  - A GET answer carries an ETag, and a later request revalidates it
    (`Core/App/App.jet:3799`).
  - Examples: `Examples/Apps/Web/QueryLifecycle.jet`,
    `Tests/Cases/WebApp/live_query_lifecycle.case`,
    `Tests/Cases/WebApp/app_live_reruns_on_overlapping_writes.case`.
- **Gap:**
  - Two caches exist: `app.live`, keyed by method, and `Core/Web/Query.jet`,
    keyed by string. Query's values are `String`, not typed.
  - There is no measured dedupe or gc-time contract on the app graph.
- **Downsides → Jet design:**
  - Hand-written query keys that drift from the fetch → the key is the
    Remote method plus its codable arguments, which the compiler derives.
  - Invalidation by hand (`invalidateQueries`) → writes invalidate the live
    reads they touch, with no call site.
  - Fetch waterfalls between nested components → each screen's reads are
    known per route, so they can be started together (design only, **ballot**).

### 3. Mutations and optimistic updates

- **Best:** TanStack Query, for mutations with optimistic update and
  rollback. Remix actions, for revalidation after a write.
- **Jet today:**
  - Writes are `#App.SignedIn` or `#App.Public` methods called through
    `app.Remote<S>`.
  - `offline(.Queue)` queues writes made while offline and replays them, and
    a replayed write gets its stored result.
  - `Core/Web/Store.jet:172` has `optimistic` and `patch`, with rollback.
  - Examples: `Tests/Cases/WebApp/replayed_write_returns_stored_result.case`,
    `Tests/Cases/NativeApp/resume_resubscribes_and_drains_the_queue.case`,
    `Examples/Apps/Web/StateSurface.jet` (its `optimistic` and
    `rollback patch` lines).
- **Gap:**
  - Optimistic writes live in the store module. They are not connected to
    the Remote write that confirms or refuses them.
- **Downsides → Jet design:**
  - Optimistic updates written by hand, with ad-hoc rollback → the predicted
    write is declared beside the Remote method and rolled back on its typed
    error. The design is reviewed in `Docs/Audits/2026-11-16-d-optimistic1-review.md`;
    the build is not done.
  - Lost writes when offline → the device queue (`offline(.Queue)`) with
    replay identity.

### 4. Forms and validation

- **Best:** TanStack Form, for typed field state and async validation.
  Remix and Rails, for forms that work without scripts.
- **Jet today:**
  - `#Web.Form` structs and `web.form(Model, action:)` are in
    `Core/Web/Forms.jet`. Field access is checked through `KeyPath`.
  - The typed form renders accessible markup (label `for`, `aria-invalid`,
    `aria-describedby`, `aria-busy`) that posts to `/actions/<name>`, and
    `no_script` gives the POST body.
  - `#Check` rules and `action_checked` report field errors.
  - Examples: `Examples/Apps/Web/AppFieldErrors.jet`,
    `Tests/Cases/WebBuild/forms_table_web_lowering_preserves_typed_form_contract.case`,
    `Tests/Cases/WebBrowser/forms_table_browser_submit_reaches_typed_action.case`.
- **Gap:**
  - Field names in the untyped `forms.field`/`forms.set` API are strings.
  - Async validators run inline. No debounce or cancel is observed in a
    browser.
- **Downsides → Jet design:**
  - Validation written twice, once for the client and once for the server →
    one `#Check` set on the model runs on both sides.
  - Runtime-only type errors in form handlers → the action's parameter type
    is the form's model, which the compiler checks.

### 5. Tables

- **Best:** TanStack Table, a headless table with sorting, filtering,
  paging and column models.
- **Jet today:**
  - `Core/Web/Table.jet` has `new`, `new_keyed`, `column` with
    `#ColumnOf`, `sort_by`, `filter_by`, `page` and `with_server_page`.
  - Example: `Examples/Apps/Web/StateSurface.jet`.
- **Gap:**
  - No golden prints a table's rows on the web tier.
  - Column grouping, pinning and resizing are absent.
- **Downsides → Jet design:**
  - Column accessors that are untyped strings → `#ColumnOf` checks a
    column's name against the row type.

### 6. Virtualization

- **Best:** TanStack Virtual.
- **Jet today:**
  - `Core/Web/Virtual.jet` has `window`, `window_measured`, `plan`,
    `plan_measure` and `plan_scroll_to`.
  - Example: `Tests/Cases/CoreLibPartsRuntime/WebVirtualWindowUsesJetSourceCarrier`.
- **Gap:**
  - It is not wired to a rendered list in a page, and nothing measures it in
    a browser.
- **Downsides → Jet design:**
  - Measuring in the DOM causes layout thrash → measured sizes go in as data
    (`plan_measure`), so the window is computed without reading layout.

### 7. State stores

- **Best:** TanStack Store, Svelte stores.
- **Jet today:**
  - `Core/Web/Store.jet` has `WebStore<T>`: one generic implementation over
    its state type, with transactions, history, `optimistic` and `patch`.
  - `Core/Reactive/Reactive.jet` provides signals.
  - Examples: `Examples/Apps/Web/StoreHistory.jet`,
    `Examples/Apps/Web/StateSurface.jet`.
- **Gap:**
  - The store's `values: [String]` change labels are untyped.
- **Downsides → Jet design:**
  - Mutable shared state changed from anywhere → edits run inside a
    labelled transaction on `^WebStore<T>`, which the ownership check
    enforces.

### 8. Client collections and sync

- **Best:** TanStack DB, for client collections with live queries over
  synced data.
- **Jet today:**
  - `app.live` re-runs a query when a write touches it.
  - `Core/Sync/Sync.jet` and `Core/App/Syntax/SyncDocument.jet` provide
    synced documents.
  - Example: `Tests/Cases/WebApp/live_binding_under_sustained_writes_settles.case`.
- **Gap:**
  - There is no client-side collection with local queries and joins.
- **Downsides → Jet design:**
  - A second client schema that mirrors the server's → collections reuse
    the service's codable types (design only, **ballot**).

### 9. SSR

- **Best:** Next.js, SvelteKit, Remix.
- **Jet today:**
  - A `.screen` GET answers with server HTML of the view, followed by the
    page's resume state.
  - Example: `Tests/Cases/WebApp/screen_get_serves_html_and_resume_state.case`.
- **Gap:**
  - Views return `String`. The proposal's `ui.Node` screens, rendered as
    semantic HTML, are not built.
- **Downsides → Jet design:**
  - Hydration cost and mismatch bugs → the page resumes from its serialized
    state (`jet-resume`) instead of re-running the view.
  - Secrets leaking across the server/client boundary → the client-safe
    graph holds no database handle or secret, and server-only methods are a
    compile error from a Remote (`Tests/Cases/WebApp/remote_has_only_marked_methods.case`).

### 10. SSG

- **Best:** Astro.
- **Jet today:**
  - `web.app().ssg()` (`Core/Web/Web.jet:657`) only records a mode label.
    It writes no pages at build time.
- **Gap:** no static generation.
- **Downsides → Jet design:**
  - Rebuilding every page for one content change → generate per route
    state from the graph's sitemap states (design only, **ballot**).

### 11. ISR and revalidation

- **Best:** Next.js.
- **Jet today:**
  - HTTP caching with ETag and `Cache-Control` on Remote GETs
    (`Core/App/App.jet:3799`).
- **Gap:** no regenerate-on-stale for pages.
- **Downsides → Jet design:**
  - Time-based revalidation is opaque and serves stale pages after writes →
    revalidate from the write-invalidation facts that `app.live` already
    keeps (design only, **ballot**).

### 12. Streaming

- **Best:** Next.js (React Server Components and Suspense), SolidStart.
- **Jet today:**
  - `web.app().stream()` and `.streaming()` (`Core/Web/Web.jet:659-661`)
    only record a mode label.
- **Gap:** no streamed HTML.
- **Downsides → Jet design:**
  - Suspense boundaries placed by hand → stream at the loading states of
    `Loadable<T, E>` reads (design only, **ballot**).

### 13. Islands

- **Best:** Astro.
- **Jet today:** `web.app().island()` (`Core/Web/Web.jet:663`) only records
  a mode label.
- **Gap:** no partial hydration.
- **Downsides → Jet design:**
  - Islands are marked by hand, and state is not shared across islands →
    the resume state already limits work in the page to the handlers that
    run. Measure that before adding islands.

### 14. Resumability

- **Best:** Qwik.
- **Jet today:**
  - Pages end with a `jet-resume` JSON state block.
  - Page lifecycle resume drains the queue and re-runs live reads
    (`Tests/Cases/NativeApp/resume_resubscribes_and_drains_the_queue.case`).
- **Gap:** no lazy loading of handler code, and no bundle-size measurement.
- **Downsides → Jet design:**
  - Serialization boundaries (`$`) are visible in user code → the compiler
    knows each handler's captures from its typed closure, so no marker is
    needed (design only, **ballot**).

### 15. CSR

- **Best:** SolidStart, Leptos (fine-grained signals).
- **Jet today:**
  - Programs compile to wasm with a JS host (`Compiler/JetWeb/Source/Web/Host.jet`).
  - `ui.mount` renders in the page.
  - Examples: `Examples/Apps/Web/UIWebMount.jet` (`.web.out`),
    `Examples/Apps/Web/UIWebReactive.jet` (`.web.out`),
    `Examples/Apps/Web/WebHello.jet` (`.web.out`).
- **Gap:** bundle size and time to interactive are not measured against the
  best.
- **Downsides → Jet design:**
  - Client bundle growth → one compiled wasm module with dead-code
    elimination, and no framework runtime shipped as JS. Needs a gauntlet
    cell.

### 16. Server functions and actions

- **Best:** SolidStart and TanStack Start server functions; Remix actions.
- **Jet today:**
  - `#App.Public` and `#App.SignedIn` methods are called through
    `app.Remote<S>`, from a screen like a plain function. Arguments are
    typed and errors are typed (`Core/App/App.jet:418`).
  - `web.app().action/form/data` mount `POST /actions/<name>`.
  - Examples: `Tests/Cases/WebApp/remote_call_typed_errors.case`,
    `Tests/Cases/WebApp/remote_from_web_and_native_clients.case`,
    `Tests/Cases/WebApp/app_hello_serves_home_and_save_action.case`.
- **Gap:** none in kind; depth waits on the cases above passing.
- **Downsides → Jet design:**
  - RPC endpoints that are public by accident → only marked methods are
    endpoints, and other methods are a compile error.
  - Runtime-only argument errors → arguments and results are codable types
    checked at both ends, and decode failures are `CallError.Invalid` with
    field paths.

### 17. Real-time and live views

- **Best:** Phoenix LiveView.
- **Jet today:**
  - `app.live` subscriptions are keyed by method and arguments; writes push
    to them (`__live_push`, `Core/App/App.jet:1768`).
  - `app.live_stats` reports live subscriptions.
  - Examples: `Tests/Cases/WebApp/app_live_reruns_on_overlapping_writes.case`,
    `Tests/Cases/WebApp/caller_dependent_live_query_is_not_shared.case`.
- **Gap:** the transport is not measured under load, and there is no
  presence or broadcast API.
- **Downsides → Jet design:**
  - A stateful server process for each connected user → the server keeps
    subscription keys, not view state, and the view runs on the client.

### 18. Auth and sessions

- **Best:** Rails, Laravel and Django: batteries-included sessions, CSRF
  protection and auth.
- **Jet today:**
  - `#App.SignedIn` endpoints; `app.caller`, `app.maybe_caller` and
    `app.as_caller` (`Core/App/App.jet:2185-2223`).
  - `app.sign_in`, with token renewal (`Core/App/App.jet:1362`).
  - `Core/Auth/Auth.jet`.
  - Example: `Tests/Cases/NativeApp/app_native_session_refreshes_and_ends_on_revoke.case`.
- **Gap:**
  - The caller-path check (`app.caller()` only on signed-in paths) does not
    fire yet; see `Tests/Cases/WebApp/caller_needs_a_signed_in_path.case`
    in `Tests/known-failing.tsv`.
- **Downsides → Jet design:**
  - Auth checks forgotten on one route → a signed-in method is the only way
    to reach a caller, and that is checked at compile time.

### 19. i18n

- **Best:** Angular i18n, with extraction at compile time; Nuxt i18n.
- **Jet today:** only `Core/Text/Fmt.jet:71` `plural`, for English two-form
  plurals.
- **Gap:** no message catalogs, locale negotiation or ICU plurals.
- **Downsides → Jet design:**
  - Message keys as strings that drift from catalogs → typed message
    declarations that the compiler checks against each catalog (design
    only, **ballot**).

### 20. Images and assets

- **Best:** Next.js Image, Astro assets.
- **Jet today:**
  - `Core/Web/Web.jet` image variants with content-addressed URLs and
    immutable caching (`Core/Web/Web.jet:2516`).
  - Hashed assets.
  - Examples: `Examples/Apps/Web/AppImages.jet`,
    `Tests/Cases/WebBuild/hashed_assets_are_immutable.case`.
- **Gap:** no responsive `srcset` sizing measured against the best.
- **Downsides → Jet design:**
  - Image optimization as a separate service → variants are built by the
    app itself, named by their bytes.

### 21. Styling

- **Best:** Svelte and Vue scoped styles, Astro.
- **Jet today:** none for web pages. `Core/UI/UI.jet` has drawing styles
  only.
- **Gap:** no scoped CSS or style API for screens.
- **Downsides → Jet design:**
  - Global CSS collisions and dead CSS → styles typed per view and
    tree-shaken with the view (design only, **ballot**).

### 22. Testing

- **Best:** Phoenix LiveView tests (render and interact without a browser);
  Rails system tests.
- **Jet today:**
  - `Core/Browser/Browser.jet` drives a real browser.
  - `Core/Testing/Testing.jet`.
  - `app.as_caller` for signed-in tests.
  - Examples: `Tests/Cases/WebBrowser/forms_table_browser_submit_reaches_typed_action.case`,
    `Examples/Apps/Web/BrowserSurface.jet`.
- **Gap:** no in-process screen test harness that renders and clicks
  without a browser.
- **Downsides → Jet design:**
  - Slow, flaky end-to-end tests → render screens in process from the
    graph, and keep browser runs for browser-only behavior (design only,
    **ballot**).

### 23. Devtools

- **Best:** TanStack devtools, Angular DevTools.
- **Jet today:**
  - `Core/Devtools/Devtools.jet` and `Compiler/JetCanvas`.
  - The web graph explanation (`Compiler/JetCLI/Source/CLI/WebGraph.jet`).
  - Example: `Tests/Cases/WebAppGraph/explain_routes_lists_every_row.case`.
- **Gap:** no in-page cache or live-subscription inspector.
- **Downsides → Jet design:**
  - A devtools-only API surface that differs from production → inspect the
    same graph facts that `live_stats` and the route table expose.

### 24. Error boundaries

- **Best:** Remix and React Router route error boundaries; Next.js
  `error.tsx`.
- **Jet today:**
  - Typed errors on every Remote call; `Loadable.Failed`.
  - A router `not_found` handler (`Core/Web/Router.jet:110`).
  - A screen whose address makes no state answers 404.
  - Example: `Tests/Cases/WebApp/screen_get_serves_html_and_resume_state.case`
    (its 404 line).
- **Gap:** no per-screen error view on the app graph.
- **Downsides → Jet design:**
  - Boundaries that catch untyped exceptions → failures are typed values,
    so a screen's error view is selected per error type (design only,
    **ballot**).

### 25. Deployment and edge targets

- **Best:** Hono (one app on many runtimes), Nuxt Nitro presets.
- **Jet today:**
  - Native server binaries, a web bundle (`jet build --target web`) and an
    installable manifest
    (`Tests/Cases/WebBuild/installable_writes_the_manifest_and_icons.case`).
- **Gap:** no edge runtime target and no deploy presets.
- **Downsides → Jet design:**
  - Lock-in to one host's adapter → a server output built as wasm for any
    WASI host (design only, **ballot**).

### 26. Dev loop

- **Best:** Vite-based dev servers (SvelteKit, Nuxt, SolidStart) with HMR;
  Phoenix live reload.
- **Jet today:**
  - `Core/Web/DevServer.jet`, 18 lines of URL helpers.
  - Embedded dev server cases under `Tests/Cases/WebDev/`.
- **Gap:**
  - `jet dev` watch and rebuild cases are known-failing
    (`Tests/Cases/WebDev/jet_dev_app_zero_arg_watches_launched_file.case`).
- **Downsides → Jet design:**
  - Slow rebuilds as apps grow → incremental compilation from the
    compiler's query graph (`Compiler/JetQueries`). Needs a measured
    rebuild cell.

## Owner choices this audit raises

Each row marked **ballot** above needs a Tower ballot with same-program
alternatives before it is built:

1. Retire `Core/Web/Router.jet`'s untyped route surface for the app graph
   (row 1).
2. Start each screen's reads together from the route's known reads (row 2).
3. Client collections over service types (row 8).
4. SSG from the graph's sitemap states (row 10).
5. Revalidate pages from write invalidation (row 11).
6. Stream at `Loadable` loading states (row 12).
7. Infer handler captures, with no serialization marker (row 14).
8. Typed message catalogs (row 19).
9. Typed per-view styles (row 21).
10. An in-process screen test harness (row 22).
11. Per-error-type screen error views (row 24).
12. A WASI server output for edge hosts (row 25).

No ballot ID or child card exists for these yet.
