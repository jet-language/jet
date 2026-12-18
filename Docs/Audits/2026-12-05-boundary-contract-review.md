# Design review: one `Boundary` contract for CLI, HTTP, MCP, jobs, tests, exports and foreign bridges (#7005 / P4)

- **Date:** 2026-12-05
- **Card:** #7005, criterion 1. The source is proposal item P4 ("One boundary contract", `Docs/Proposals/2026-11-24-greenfield-language.md` §2.3 and §3.15).
- **Base:** commit `f73530c55ea`, the a0.0.47 candidate tree (2026-12-05). Every `file:line` below was read from that tree. Line numbers drift: the cutover list (§7) is keyed to symbols, and its line numbers are only locators.
- **Settled inputs:**
  - The owner approved P4 on 2026-11-25. The approval covers the Core `Boundary` name and the goal of one decoder, one error mapping and one schema generator shared by every edge.
  - **Owner condition:** foreign-language bridges ship as libraries and implement the same trait. There is no compiler-side derivation per language.
  - **D-MCP-SURFACE1:** MCP is a typed SDK. Compiler-discovered tool markers were rejected.
  - **D-ENDPOINT-SHAPE1=A:** contracts are derived from typed handlers.
  - **D-HTTP-ROUTE-EXPOSE1=A**, respelled by **D-MARKER-CASE1=A:** route markers on struct methods, as `#Server.Get(path)`, added with one call.
  - **D-ROUTE-ONE1=A:** one route table.
  - **D-EXPORT-TARGET1=A:** a transpilation target is a library implementing one trait (#6675).
  - **P12 has landed:** errors use `Display` for the caller and `Debug` for the operator (spec.md "Errors with two audiences").
- **Method:**
  - Read-only. Nothing was built, run or timed, so every cost statement is structural and marked unmeasured.
  - Counts come from `git grep` over the base tree.
  - Outside sources are cited by their public documentation and were not re-fetched for this review.

## Verdict

**PASS with conditions.** P4's mechanism is sound, and the tree already contains most of its parts, in five to seven copies:
- a shared failure currency (`FieldError`);
- a shared value tree (`Dyn` with `Encode`/`Decode`);
- two audiences on every error;
- effect access classes that already derive MCP tool hints;
- an endpoint call path (`Remote<S>.__call`) that already has the boundary's shape.

Collapsing these into one Core contract removes real drift, listed in §2. The build may start only when both of these hold:

1. Ballots **B1–B6** (§6) are ratified. They settle what the trait is, its wire, its failure classes, and the parts of criteria c3–c5 that the live tree contradicts.
2. Rows **R1–R12** (§8) are on #7005. Workers may not reword criteria themselves.

**Findings that change the card's claims:**

- **F1. The card names an MCP SDK builder that the tree does not have.**
  - What exists: `ToolErrorReport` (`Core/Service/Service.jet:173`), `ToolAnnotations` and `EffectAccess.tool_annotations` (`Core/Prelude/Prelude.jet:1661-1690`), and a toolchain-internal protocol core (`Jetpack/Integrations/Source/MCP/MCPProtocol.jet`, `MCPPeer`).
  - What is missing: there is no user-facing tool builder.
  - So c5 needs an owner for the SDK (B6).
- **F2. The proposal writes `#Tool`, which D-MCP-SURFACE1 already rejected.** The proposal shows `#CLI #HTTP.Get("/users/:id") #Tool` on one function. A marker that makes a function an agent tool without an explicit registration is the compiler discovery D-MCP-SURFACE1 rejected. The live HTTP design shows the conforming shape: "Mounting reflects one explicit struct value … No backend discovers routes" (`Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet:1-2`).
- **F3. `#HTTP.Get(path)` is not the live spelling.** Routes are `#Server.Get(path)` (`Core/HTTP/Server.jet:38-130`) and App endpoints are `#App.Public`/`#App.SignedIn` (`Core/App/App.jet:133-180`). P4 must not add a third route spelling. No new marker spelling is needed for c2–c3.
- **F4. "Jobs" means three unrelated things today.** They are listed in §2.5. Typed `#Job` arguments are unbuilt: "typed job arguments are not built, so a job with parameters is not selectable either" (`Compiler/JetDriver/Source/Driver/Pipeline.jet:6280-6281`).
- **F5. A `#Test` block has no inputs and no result.** It cannot "implement" a decode/call/encode contract. Only a generated-input test (property tests, #7006 c4) consumes one. c3 needs rewording (B4).
- **F6. Export-direction language bindings have no generator in the tree.**
  - Today the language bridges are about 20 per-language binders in the toolchain (`Compiler/JetCLI/Source/CLI/ForeignBind.jet:17-46`, `Jetpack/PackageModel/Source/Foreign/Binders/*.jet`, `Jetpack/Integrations/Source/Foreign/Binders/*.jet`), and they run only in the calling-out direction.
  - In the calling-in direction, `outputs.<name>.Library{bindings: [python]}` is read (`Jetpack/PackageModel/Source/Manifest/PackageFacts.jet:72`, `binding_languages`). `Examples/Interop/FFI/Projections/Python/Host.py` imports a generated `projection_python` module, but no generator for it appears under `Compiler/` or `Jetpack/` (`git grep -E 'def load\(|ctypes'` finds only a syntax table and a test).
  - [INFERENCE] The export-direction projections are planned, not built.
  - The owner condition (bridges as libraries) is therefore a *greenfield* build for calling in, plus a *move* for calling out.
- **F7. The "one schema generator" claim starts from at least five generators** (§2.3). One of them lives in sema. Removing that one is the largest single deletion here.

---

## 1. Strongest existing solutions

| System | What it gets right for P4 | What P4 must not copy | Source |
|---|---|---|---|
| Smithy (AWS) | One protocol-agnostic model. Protocols such as `restJson1`, `awsJson1_1` and `rpcv2Cbor` are *traits applied to a service*, not separate models. Client, server, docs and validation come from one model. | Smithy is a separate IDL. In Jet the signature is the model, so there is nothing to keep in sync. | smithy.io/2.0/spec, "Protocol traits" |
| gRPC + `google.api.http` transcoding | One service definition. An HTTP mapping annotation adds a REST edge, and OpenAPI is generated from the same file. | Annotation-per-edge drift: the HTTP mapping can disagree with the proto unless a checker binds them. Jet's sema already checks route patterns (`sema_http_route_pattern_error`). | cloud.google.com/endpoints/docs/grpc/transcoding |
| FastAPI + Typer (one author, two libraries) | The function signature with type hints is the schema. Validation errors carry the parameter location (`loc: ["path","id"]`), OpenAPI and docs are derived, and Typer applies the same idea to CLIs. | Two libraries with two validators and two error shapes: exactly the duplication P4 removes. | fastapi.tiangolo.com/tutorial/handling-errors; typer.tiangolo.com |
| Encore (Go/TS) | `//encore:api public method=GET path=/users/:id` on a plain function gives routing, request decoding and validation, a typed client, and API docs from one signature. Auth is an annotation, not a handler concern. | Discovery by static analysis of the whole program. Jet keeps an explicit mount/registration (D-HTTP-ROUTE-EXPOSE1, D-MCP-SURFACE1). | encore.dev/docs/primitives/defining-apis |
| Effect `Schema` (TypeScript) | One schema value gives the decoder, the encoder, JSON Schema, a pretty printer *and an `Arbitrary` generator for property tests*. It is the strongest precedent for "one value feeds decode, schema and tests". | A schema written separately from the type. Jet derives it from the type and its `#Check` predicates (#7006). | effect.website/docs/schema/introduction |
| UniFFI (Mozilla) and the WebAssembly Component Model (WIT, `wit-bindgen`) | One interface description, with bindings for Kotlin, Swift, Python and others produced by *separate generator crates*. UniFFI supports external "bindings generators". This is the precedent for "bridges ship as libraries". | Both need a language-neutral IDL. Jet's equivalent is the Boundary value's schema plus one C entry (§5). | mozilla.github.io/uniffi-rs; component-model.bytecodealliance.org |
| MCP SDKs (Python `FastMCP`, TypeScript `McpServer.tool`) | A tool's input JSON Schema is derived from the function's types. The TS SDK registers explicitly (`server.tool(name, schema, handler)`). | FastMCP's decorator-based discovery is what D-MCP-SURFACE1 rejected. | modelcontextprotocol.io/docs; github.com/modelcontextprotocol/typescript-sdk |

**Lesson carried into §5:**
- The contract is a *value* derived once from the signature.
- Each edge is an adapter that lifts its wire into that value's input tree, and lowers the result and failures back out.
- Edges never re-derive types, and registration is always explicit.

---

## 2. Where the same fact or operation lives today

### 2.1 Decoders: wire to typed arguments

| Edge | Decoder | Failure currency |
|---|---|---|
| CLI, `#CLI` struct | `#CLI` expansion (`Core/CLI/CLI.jet:410-`) generates `impl T.args.CLIDecode`. `__jet_cli_decode` (`Core/Args/Args.jet:28-35`) walks argv through `cli_parse_level` (`Args.jet:1036`). | `[FieldError]` |
| CLI, builder | `ArgsSpec` (`Args.jet:2106`), a runtime spec with its own parse and help (`args_help`, `Args.jet:2419`). | `CLIErrorReport` |
| CLI, untyped | `decode_argv` (`Args.jet:60-`) gives a `Dyn` tree keyed by option. | none |
| HTTP route | `__route_handler_contract` (`Core/HTTP/Server.jet:1822`). Path params are split by `route_params` (`Server.jet:2139`), and the body is read by `request.json<T>()`. | `[FieldError]`, `HTTPError` |
| App endpoint | Sema lowers each endpoint into synthesized mux calls (`sema_app_mount_endpoint`, `HTTPMount.jet:933`). The client posts a JSON array of encoded args (`Remote.__call`, `Core/App/App.jet:428-440`). | `CallError.Invalid([FieldError])` |
| Job queue | `JobQueue.enqueue<T: Encode>` encodes the one payload as canonical CBOR (`Core/Jobs/Jobs.jet:255-`). It is decoded by `Decode` on the worker. | `ServiceError` |
| Agent tool | none in Core (F1) | `ToolErrorReport` |
| C export | `#Export(c)`: the native ABI, with no decoding (`jet_driver_c_export_rows`, `Pipeline.jet:6257`) | C status codes |

The shared pieces already exist:
- the `Dyn` tree, with the compiler-owned `Encode`/`Decode` traits (`Core/Encoding/Encoding.jet:480-490`);
- the compiler-owned `FieldError{path, reason}` record (`Compiler/JetFoundation/Source/Registry/CoreRecordRows.jet:663`), which the CLI, `Decode` and `CallError` all already use.

The CLI is the outlier: it decodes argv without going through `Dyn`/`Decode`.

### 2.2 Failure mapping: error to audience and code

| Edge | Mapping | Code chosen by |
|---|---|---|
| CLI | `CLIErrorReport.from_error<E: [Display, Debug]>(error, exit_code: Int{1})` (`Args.jet:2359`) | the caller passes `exit_code` |
| HTTP | `respond_error<E>(request, status, error)` on `HTTPMux` (`Server.jet:400`) and on `web.App` (`Web.jet:370`), recording `HTTPErrorRecord` (`Server.jet:220`) | the caller passes `status` |
| Jobs | `JobError.from_error<E>(type_id, error)` (`Jobs.jet:73`). Retry is read from `Transient` (`Prelude.jet:435`). | `Transient` |
| Agent tool | `ToolErrorReport.from_error<E>(tool, error)` (`Service.jet:199`), giving `isError` | fixed |
| App endpoint | `CallError` (`App.jet:523`), with `__raise` into the method's own error | fixed per case |

All five map the same `Display`/`Debug` pair. None of them maps the *kind* of failure (invalid input, not found, unauthenticated, forbidden, conflict, unavailable) to the edge's code. Each call site picks a status or exit code by hand. **This is the copy P4 deletes.** It needs a failure class on the error (B3).

### 2.3 Schema generators

1. `encode_schema_payload(CLISchemaSpec)`: the CLI's v8 command schema record (`Core/CLI/CLI.jet:149`, built from `CLISchemaSpec` at `:75`).
2. `route_type_schema`, used by `__route_handler_contract`: JSON Schema from `Type` reflection, evaluated in `#run` (`Server.jet:1822-1880`).
3. `sema_http_route_schema_type_graph` and `sema_http_route_handler_schemas`: JSON Schema serialized *by the compiler* from the registration graph, then fed into Core's `#run` route contract default (`HTTPMount.jet:2343-2535`).
4. `json_schema_field` / `json_schema_object` (`Core/Predicate/Predicate.jet:1049-1067`): predicate constraints as schema keywords.
5. `openapi` / `openapi_mux` (`Core/Web/Web.jet:4039-4075`): parses each route's contract string back and renders one document.
6. Planned elsewhere: `json.schema<T>()` (#6865 c9, unbuilt) and the MCP tool input schema (F1, none).

Generators 2 and 3 compute the same JSON Schema for the same route, once in Core and once in sema.

### 2.4 Help, docs and clients

- **Help:** `help_text`, `help_from` and `args_help` (`Args.jet:382, 577, 2419`), plus the `#CLI` expansion's own help. `#Doc` is read for the type summary (`CLI.jet:433`).
- **Docs:** OpenAPI `summary` (from the route contract) and `jet doc` (`///` comments) are separate.
- **Typed client:** only `Remote<S>` for App endpoints, compiler-lowered (`sema_app_remote_call`, `HTTPMount.jet:453`). CLI, jobs and tools have none.
- **Form:** `Web.form(Model, action:)`, elaborated by sema (`Web.jet:4030` comment), and `core.web.forms` (`Core/Web/Forms.jet`).

### 2.5 The three meanings of "job"

1. **`#Job fn`:** a top-level function selectable as an argv word (`MathLayout.jet:858-864`, `Compiler/JetSema/Source/Sema/Jobs.jet`, `jet jobs` in `Compiler/JetCLI/Source/CLI/Front.jet:1192`). Typed arguments are unbuilt (F4). #6952 (`jet generate`) runs one as a generator.
2. **`core.jobs`:** a `#Job` function with exactly one payload, queued by `JobQueue.enqueue`/`delay`. This is enforced by `QueueJob` / E0112 (`Jobs.jet:205-245`).
3. **`#App.Job(retries:)`:** a service method queued by `enqueue(fn() { self.method(args) })` (`App.jet:312`).

Meanings 1 and 2 share the spelling `#Job` with different argument rules: none at all, or exactly one payload.

### 2.6 Safety facts already derived

- `EffectAccess` (`Reads`/`Adds`/`Replaces`) gives MCP `ToolAnnotations` (`Prelude.jet:1655-1690`).
- `FunctionInfo.repeatable` and `EffectInfo.open_world` exist (`core-library.md:728`).
- No route refuses a destructive effect on GET yet. That is P7 (a separate item), but its input is this same fact.

---

## 3. What the claims require, and where they break

**Attack 1. "Markers implement `Boundary`": who is `Self`?**
- A marker (`#CLI`, `#Server.Get`) is a struct implementing `Marker`, and it runs at compile time. A `Boundary` must exist at run time per *operation*: decode this function's arguments, call it, encode its result.
- Read literally, c3 makes `CLI: struct { … impl Marker … }` also implement `Boundary`. Its `decode` would then have to be generic over every function it marks. It cannot be, without an associated type per marked function.
- **Resolution:** the operation is the `Boundary` value. Markers and registrations *produce* it, from the function's reflected `FunctionInfo` in `#run`, as `__route_handler_contract` already does. Edges *consume* it. → B1.

**Attack 2. "One decoder" across wires that are not trees.**
- argv has flags, short clusters, `--no-x`, positionals, repeated options and environment fallbacks (`#Arg(env:)`). HTTP splits input over path, query, headers and body. MCP is one JSON object. C is native layout.
- One decoder is achievable only if each edge first *lifts* its wire into one `Dyn` object keyed by parameter name, and the shared `Decode` (with #7006's predicates) does the rest.
- The edge-specific facts (`short`, `env`, `secret`, `in: path|query`) are edge annotations. They must not leak into the contract.
- **Cost (unmeasured):** routing the CLI through `Dyn` contradicts #6497, whose target is ≤16 KB of CLI bytes for `#CLI struct Args{n: Int}`. The decoder must therefore be *specialized per signature at compile time* (generated in the boundary's `#run`), not an interpreter over `Dyn`.
- Both proofs must hold together → R3.

**Attack 3. "One error mapping": nothing to map from.**
- §2.2 shows the error type carries no failure kind, so every edge needs a status from its caller. One mapping needs a closed failure class (for example `Invalid`, `NotFound`, `Unauthenticated`, `Forbidden`, `Conflict`, `Unavailable`, `Internal`) implemented by error types, defaulting to `Internal`. Each edge then has one table: class → status, exit code, `isError` or retry.
- `Transient` already answers "retry?" and must not be duplicated: `Unavailable` should imply nothing beyond what `transient()` says.
- Deleting the five `status`/`exit_code` parameters is the cutover. → B3.

**Attack 4. "One schema generator": which one survives?**
- Generator 3 (§2.3) is compiler code that serializes JSON Schema from sema's registration graph. Generator 2 is Core code doing the same from reflection.
- The language-is-a-library direction (D-EXPORT-TARGET1, and #7046's DSL trait) and P4's "Core `Boundary`" both point to **Core comptime over `FunctionInfo`/`TypeInfo`** as the survivor.
- Sema keeps only checks, such as route pattern validity and E2805. It must not produce schema text.
- Generator 4 (predicates) becomes an input to the survivor, not a second generator.
- Generators 1 and 5 become renderings of the survivor's output (CLI schema record, OpenAPI document).
- Recursion, `#Rename`, custom codecs and optional/default fields must be represented honestly. #6865 c9's acceptance applies to the survivor → R4.

**Attack 5. Typed clients for every edge?**
- Only HTTP endpoints have a client (`Remote<S>`), and it is compiler-lowered.
- A typed client *for another Jet program* needs a transport. "A CLI client" (spawn and decode stdout) and "a tool client" (an MCP call) are plausible, but nothing in the card asks for them.
- c2 lists "client" as a trait member. The minimal honest scope: the Boundary value gives the client its schema and codec, and `Remote<S>` becomes the HTTP edge's client built on it. → R5, and B2 if the owner wants more edges.

**Attack 6. `#Test` as a boundary.**
- A `#Test("name") { … }` block takes no arguments and returns nothing (`KW_TEST`, `MathLayout.jet:819`). Its "decode" and "encode" are empty.
- The real coupling is the other way round. A property test *calls* a Boundary with inputs drawn from its schema and predicates (#7006 c4), and asserts that the result encodes and that every failure maps to a class.
- That is a consumer, like the MCP builder. → B4 rewords c3.

**Attack 7. Jobs.**
- Unifying the decoders gives meaning 1 (§2.5) its missing typed arguments: argv lifted to `Dyn`, then the same `Decode`. It gives meaning 2 a schema for its payload.
- It does not resolve the shared spelling `#Job` with two argument rules. That ambiguity predates P4. Folding it in silently would hide a semantic change. → R7 names it, and B5 asks whether P4 owns it.

**Attack 8. Exports and foreign bridges.**
- `#Export(c)` is an ABI: arguments arrive in registers, not as a wire. Routing every C call through `Dyn` would add an allocation and a tree walk per call (unmeasured, but certain), and would break existing C hosts.
- **The owner condition is met without that.** A bridge library (Python, Node, Rust) needs only two things:
  1. one generic C entry that calls a Boundary value by name with an encoded argument tree and returns the encoded result or failure class;
  2. the Boundary's schema, to generate an idiomatic wrapper at the bridge's own build or run time.
- This is the UniFFI / WIT model with Jet's schema as the IDL. No per-language code stays in the compiler.
- Calling out is the mirror: the bridge library supplies a value implementing `Boundary` whose `call` crosses into the foreign runtime. The 20 toolchain binders (F6) become sources for those libraries.
- The binder move intersects #7064 (extensible `FFI` root: `c.FFI`, `python.FFI`), #6069 (port the Python bridge), #6949 and #6950. P4 must not re-plan them. → R8, R9, and B5 for `#Export(c)`'s status.

**Attack 9. MCP without discovery.**
- `mcp.server(...).tool(user_boundary)` is an explicit registration. It satisfies D-MCP-SURFACE1 exactly as `app.mount(value)` satisfies D-HTTP-ROUTE-EXPOSE1.
- `#Tool` (F2) would not. The tool's input schema, annotations (`EffectAccess.tool_annotations`) and `isError` result (`ToolErrorReport`) all come from the Boundary value.
- The SDK itself has no owner (F1). → B6.

**Attack 10. Signatures that cannot be boundaries.**
- These cannot be boundaries:
  - generic functions;
  - closures;
  - methods taking `^self` or a write parameter;
  - a parameter type without `Decode`;
  - a result or error without `Encode`;
  - a `View`/borrowed return.
- A method needs a mounted receiver. The rule already exists for endpoints (E2805, "needs read-only self, read parameters and a concrete signature", `HTTPMount.jet:936`), and must become the one rule for every boundary.
- Each refusal needs a registered diagnostic with what/why/fix text and a UI fixture. E2805's route-only wording must be generalized, not copied. → R10.

**Attack 11. Authority at the edge.**
- A boundary call runs under the edge's authority: CLI grants (`--allow`/`--deny` are reserved flags, `CLI.jet:439`), `#App.SignedIn` for HTTP, tool annotations for agents.
- The Boundary carries the callee's effect row and access class. Each edge decides the grant.
- No edge may widen authority because the contract is shared. → R11.

**Attack 12. Two route families and one more spelling.**
- Struct-method routes (`#Server.*`), App endpoints (`#App.Public`/`SignedIn`) and closure routes (`app.get(path, handler)`) all need a Boundary.
- A closure route has a signature, but no name or docs: its operation ID comes from the pattern, as today.
- c3's "a route" covers all three. The card must not introduce `#HTTP.*` (F3). → R2.

---

## 4. Seams with other cards

| Card | Seam | Rule |
|---|---|---|
| #6865 | The endpoint contract becomes the HTTP edge of `Boundary` (c2). Its c1 "one descriptor" *is* the Boundary value. | #6865 builds on the Boundary value. Its c9 schema acceptance binds the surviving generator. |
| #7006 | Predicates feed decode, schema and test generation. | The Boundary decoder runs `Validate`/`#Check`. The schema reads the Predicate value. #7006 owns the predicate. |
| #7008 | `FieldError.path` as a typed key path. | The Boundary reports paths in #7008's form once it lands, and as text until then. |
| #6497 | CLI binary size ≤16 KB. | R3: the specialized decoder must pass #6497's proof. |
| #7064, #6069, #6949, #6950 | The foreign binders and the FFI root. | P4 adds only the generic C entry and the trait. Binder moves stay on their cards. |
| #6675 (D-EXPORT-TARGET1) | A library implements a toolchain trait. | This is the same pattern for a different meaning (source translation, not calls). The two are not merged. |
| #6952 | A `#Job` generator. | Gains typed arguments through R7. |

---

## 5. Target design (for ballots, not ratified)

```jet
// Core: one operation's contract, derived once from a function and its
// signature (spelling to be ratified by B1/B2).
Boundary: trait {
    name: fn(self) -> String,
    doc: fn(self) -> String,
    schema: fn(self) -> BoundarySchema,          // inputs, result, failures, access
    call: fn(self, input: Dyn) -> Dyn BoundaryFailure!,  // decode, call, encode
}
```

- **Producer:** a `#run` helper over `FunctionInfo` builds the value from a function or a mounted method. It refuses signatures that fail the rule in Attack 10. It generates the specialized decoder and encoder (Attack 2). Markers (`#CLI`, `#Server.Get`, `#App.Public`, `#Job`) call this one producer.
- **Edges:** the CLI, HTTP mux, job queue, MCP SDK builder and bridge C entry each lift their wire to `Dyn`, call, and lower the result. Failures go out through the one class table (Attack 3).
- **Schema:** one generator (Attack 4). CLI help, the CLI schema record, OpenAPI, MCP tool schema and bridge IDL are renderings of `BoundarySchema`.
- **Not in the trait:** CLI short flags, env fallbacks and HTTP parameter placement. These are edge annotations read by the edge.

---

## 6. Ballots

- **B1. What implements `Boundary`?**
  - (A, recommended) The operation: a value produced from a function by one Core producer, which markers and registrations call.
  - (B) Each edge marker, with an associated type per marked function.
  - (C) Both: a `Boundary` for operations and a separate `Edge` trait for transports. This adds a second trait name.
- **B2. The wire and the trait's members.**
  - (A, recommended) `Dyn` in, `Dyn` out, with a per-signature specialized codec behind it. Members: `name`, `doc`, `schema`, `call`. "Client" and "help" are derived from `schema`, not trait members.
  - (B) Bytes (CBOR) in and out.
  - (C) As c2 lists, with seven members (decode, call, encode, failure mapping, schema, client, help).
- **B3. Failure classes.**
  - (A, recommended) A closed Core enum of failure classes. Error types declare theirs, and the default is `Internal`. Each edge has one class → code table, and the five per-call `status`/`exit_code` parameters are deleted.
  - (B) An open per-edge mapping trait.
  - (C) Keep the per-call codes. This fails c2's "one error mapping".
- **B4. `#Test`'s role.**
  - (A, recommended) Reword c3: a property test *consumes* a Boundary (generated inputs, checked encodes). `#Test` itself is not a boundary.
  - (B) Keep the wording and define a test boundary with empty input.
- **B5. `#Export(c)` and `#Job`.**
  - (A, recommended) `#Export(c)` stays the zero-copy C ABI, which has a different meaning. Bridges use one generic Boundary C entry. P4 gives `#Job fn` typed arguments through the shared decoder. The two `#Job` argument rules (none vs one payload) get their own ballot on the jobs card.
  - (B) `#Export(c)` is removed, and every export goes through the Boundary entry.
  - (C) P4 also renames one of the two `#Job` meanings.
- **B6. MCP SDK home and `#Tool`.**
  - (A, recommended) The `core.mcp` server builder, with `server.tool(boundary)`, is built on this card. There is no `#Tool` marker.
  - (B) A separate card builds the SDK, and c5 waits for it.
  - (C) `#Tool` as a fact-only marker, still registered explicitly. This is a second spelling for registration.

---

## 7. Binding cutover list

**Delete (once the Boundary producer and edges are live):**
1. `sema_http_route_schema_type_graph`, `sema_http_route_collect_type_id_schemas`, `sema_http_route_collect_call_schemas`, `sema_http_route_handler_schemas` and `sema_http_route_json_quote` (`HTTPMount.jet:2303-2535`). These are the compiler-side schema copies (Attack 4).
2. `route_type_schema` and the schema half of `__route_handler_contract` (`Server.jet:1822-1880`). They are replaced by the one generator.
3. The `exit_code` parameter of `CLIErrorReport.from_error`, the `status` parameter of both `respond_error`s, and the per-edge class choice inside `JobError.from_error` and `ToolErrorReport.from_error`. They are replaced by the class table (B3).
4. The `CLIDecode` trait and `__jet_cli_decode` (`Args.jet:28-35`), and the `#CLI` expansion's generated decoder. CLI decoding becomes argv-to-`Dyn` lifting plus the shared decoder (subject to R3).
5. The `ArgsSpec` builder's separate parse and help (`Args.jet:2106-2450`), if B1=A. A runtime-built CLI is a Boundary value built at run time, so it is not a third path. Otherwise it gets its own row.
6. `encode_schema_payload`'s independent type walk (`CLI.jet:91-160`). It becomes a rendering of `BoundarySchema`.
7. Sema's endpoint lowering in `sema_app_mount_endpoint`/`sema_app_mount_answer` that synthesizes per-endpoint decode/encode (`HTTPMount.jet:933-1058, 1454-1520`). Sema keeps the checks (E2805, E2819 and route clashes) and calls the producer.
8. Registry and text: the E2805 wording becomes the general boundary-signature diagnostic. Its `Compiler/Prelude/Diagnostics.jet` row is reworded, and its UI snapshots re-blessed.

**Build:** the `Boundary` trait, the producer, the class enum and tables, the generic bridge C entry, the MCP builder (if B6=A), and typed `#Job fn` arguments.

**Docs and snapshots:**
- the spec's "Errors with two audiences" section (spec.md:2600-2650) gains the class table;
- `core-library.md` gets a `Boundary` section;
- `Docs/Spec/Reference/` pages for CLI, HTTP, jobs and MCP;
- the editor grammars (only if a ballot adds a spelling; none is recommended);
- every golden whose CLI help, OpenAPI or error body text changes.

**Sweeps:** after the cutover, each of these `git grep` patterns must find no live copy:
- `route_type_schema|sema_http_route_schema` must find nothing outside `Docs/Audits`;
- `from_error\(.*exit_code|respond_error\(.*status` must find no call site.

---

## 8. Rows for #7005

- **R1.** The Boundary producer refuses every signature in Attack 10 with one registered diagnostic, which has what/why/fix text and UI fixtures. The E2805 route wording is generalized, not copied.
- **R2.** One function, a `#Server.Get` route, a `#CLI` command and an MCP tool registration give byte-identical `FieldError` lists for the same malformed input, and the same failure class. Proven by a golden on O0, O1 and O2 with a curl/argv/JSON-RPC case.
- **R3.** #6497's size proof still passes with the CLI on the shared decoder.
- **R4.** The schema generators listed in §2.3 are one. Proven by the §7 sweep, and by #6865 c9's JSON Schema golden reading the survivor.
- **R5.** `Remote<S>` is the HTTP edge's client over the Boundary schema and codec, with no sema-synthesized codec.
- **R6.** The failure class table is documented in spec.md. Each edge's mapping is a golden.
- **R7.** `#Job fn` with typed parameters is selectable from argv through the shared decoder. The removed driver note (`Pipeline.jet:6280`) is the proof site.
- **R8.** One generic C entry that calls a Boundary by name with an encoded tree, plus a bridge library (Python first, per #6069) that wraps it with no compiler-side per-language code.
- **R9.** A calling-out bridge value implements `Boundary` over one foreign function, proven against one of #6950's binders.
- **R10.** Every refusal and failure-class diagnostic is registered in `Compiler/Prelude/Diagnostics.jet` with what/why/fix text and a UI fixture.
- **R11.** No edge widens authority: a Boundary call under a CLI `--deny` and an unauthenticated HTTP call both fail before the callee runs, with a golden.
- **R12.** The §7 cutover list is complete: every delete item is gone, and every sweep is empty.
