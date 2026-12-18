# One Boundary trait: adversarial design review (#7005, G3)

Date: 2026-12-14. Card: #7005, "One Boundary trait drives CLI, HTTP, MCP,
jobs, tests, exports and foreign-language bridges" (P2, plan). This audit is
the pre-build design review that AGENTS.md "Design review before build"
requires, and it is the evidence for #7005 c1. Tree read: the review
worktree at `743ace5c7a0`. Tower read-only. Peer facts come from the cited
projects' public documentation as the reviewer knows it; none was re-fetched
in this session, so a worker who relies on one detail checks it first.

Sources read in this session: card #7005 and #6865, #6497, #6504, #6508; the
greenfield-language proposal (P4, §3.7, §3.15, §3.17) and its first review
(C24, C27); `Docs/Audits/2026-11-14-d-export-target1-review.md`; the decisions
D-MCP-SURFACE1, D-ENDPOINT-SHAPE1, D-ROUTE-ONE1, D-HTTP-ROUTE-EXPOSE1,
D-MARKER-USES1, D-FAIL-MODEL1, D-FFI-EXPORT3, D-EXPORT-WASM1, D-CLI-ARG1,
D-CLI-RECIPE1, D-JOB-EVERY1, D-JOB-ARGV1, D-SERVICE-WORKER1, D-WEBAPP-SHAPE1,
D-JSBIND1, D-C-CAP-UNSAFE1, D-FFI-INLINE1, D-CODABLE-OPTIONS1; and the
source files cited below.

The greenfield-language proposal and its first review are **untracked drafts
in the owner's checkout, not in git**; no commit, including the review
baseline, contains them. This audit cites them by section label only, and
states the passages it relies on here (as they stood on 2026-12-14):

- **Proposal P4, "One boundary contract":** a function's signature is the
  schema at every edge of a program. Each edge (CLI, HTTP route, agent tool,
  job, test, export) implements one `Boundary` trait that decodes the
  arguments from a wire, calls, encodes the result, and maps failures to the
  right audience; the typed client, schema, docs, form and help text come
  from the same trait. MCP keeps its SDK, and its builder accepts any
  `Boundary` value. "Why": "One decoder, one error mapping and one schema
  generator, instead of five. A function becomes a CLI command, a route and
  an agent tool by adding markers, with identical validation." (The draft
  spells the edge markers in proposal-era names, several of them unratified;
  this audit names only the registered ones.)
- **Proposal worked example (refused input):** a refused route input answers
  `400 {"errors": [{"at": "id", "message": "expected a whole number"}]}`.
- **First review C24 fix (b):** "The server runs under explicit grants, and
  destructive tools preview first by default."
- **First review C27 (export to Python and Node):** attacks are platform
  packaging, Python's interpreter lock and reference counting, and moving
  large data; fixes are maturin's wheel matrix, holding the lock only while
  converting values, and zero-copy buffers (Arrow or the buffer protocol).

## Verdict up front

Build it, but not the way the card's text reads literally. The sound part is
the core idea: one function signature is the contract for every edge. Jet
already has a working kernel for it in three places that do not know about
each other. These are `Decode`/`Encode` over one `Dyn` tree with
`FieldError` paths, the App's `RemoteArgs`/`__AppCall` trampolines, and the
library-owned `#CLI` expansion. Four readings of the card do not survive:

1. **"An agent tool by adding markers" (c3)** conflicts with D-MCP-SURFACE1=A,
   which rejected compiler-discovered tool markers. Owner ballot B2.
2. **"`#Test` implements Boundary" (c3)** is a category error. A test is a
   parameterless block on a `.Test` site, with no wire and no caller. Owner
   ballot B3.
3. **"One decoder shared by every edge" (c2)** cannot hold literally for the
   C ABI without a `Dyn` round trip on every foreign call. That would break
   the strict performance gate and D-FFI-EXPORT3's rejection of the
   "scalars + JSON" design. The decoder that can be shared is one
   validation: predicates, refinements and `FieldError` paths. Owner
   ballot B7.
4. **"One function gains a CLI command and a route by adding markers" (c3)**
   collides with two ratified shapes. Route markers are `sites: [.Method]`
   on a mounted struct (D-HTTP-ROUTE-EXPOSE1). `#CLI` struct fields are
   flags (`Core/CLI/CLI.jet`). So no single declaration today can be both a
   command and a route without delegation. Owner ballot B9.

The binding design is a Core `Boundary` trait with five parts, each a single
source of truth:

- one comptime-folded **shape** generator (which also closes #6865 c9);
- one **text-leaf parser**;
- one **two-audience failure projection**;
- one **trampoline derivation**;
- per-edge **adapters** that are ordinary library code.

It deletes 3 schema generators, 5 failure mappings and 3 trampoline
synthesizers (inventory below).

---

## 1. Grounded current state

### 1.1 Where each Boundary fact lives today

| Fact | Copies today (file:line, symbol) | Count |
|---|---|---|
| **Decode input** | `Core/CLI/CLI.jet` 492–503: type classed by string match on `type.name` (`"Int"`, `starts_with("Int(")`, `"Path"`, …) into `CLIValueKind {Bool, Int, Float, String, Path}` (line 35); `int_of`/`float_of`/`text_of` decode copy-pasted for root fields, EntryDispatch and commands (1556–1770+). `Core/HTTP/HTTP.jet:817` `__route_input<Target: Decode>`: decodes the text first as a quoted JSON string, then as raw JSON, and **drops every `FieldError`** (returns `Target?`). `Core/App/App.jet:9081` `RemoteArgs.__take<T: Decode>` (keeps `FieldError`). `Core/Web/Web.jet:99–136` `__AppCall.__input<T: Decode>`. `Examples/Metaprogramming/Reflection/ConsoleRegistry/CLI/cli.jet:58–99`: a fourth hand-rolled parse, capped at three arguments. | 4 Core, 1 example |
| **Call (trampoline)** | `Compiler/JetSema/Source/Sema/Calls/AppJobs.jet:188–225` `sema_app_job_statements` synthesizes AST `a_i: args.__take<T_i>(i)` … `?? return Ok(args.__reply_err<E>(err))` (used by `HTTPMount.jet:1181,1224`); `Core/CLI/CLI.jet:1785–1860` `cli_recv.#{cli_cm_fn}(...#{cli_cm_args})` splices; `Core/HTTP/Server.jet` route markers are body-less (33–129), and dispatch comes from sema `HTTPMount.jet` `sema_call_http_mount` 670, `sema_app_mount_endpoint` 936, `_upload` 983, `_webhook` 1093, `_schedule` 1159, `_job` 1196, `_websocket` 1265. | 3 synthesizers (sema AST, CLI template, sema mount) |
| **Encode output** | `RemoteArgs.__reply_value`/`__reply_unit`/`__ran` (`App.jet` ~9081–9115); `__AppCall.__json<V: Encode>` and `__AppReply {Page, JSON, Rejected, Failed}` (`Web.jet:151`); CLI prints with `print`/`term`; raw routes return `HTTPResponse` by hand. | 3 |
| **Failure mapping** | `ToolErrorReport` (`Core/Service/Service.jet:174`, MCP `isError`/`content`); `JobError.from_error` (`Core/Jobs/Jobs.jet:58–75`); `WebRecordedError{public_text, detail_text}` and `AppHandler.run` → 500 (Display to the caller, Debug to the operator); `RemoteArgs.__reply_err`/`__failed`; CLI `term.eprint` + `process.exit(status)`; `HTTPRequest.__route_rejected` (`HTTP.jet:829`) answers a bare `400 Bad Request` with **no field list**; `OpenAPIError`. | ≥ 6 |
| **Schema** | (a) sema `Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet:2353` `sema_http_route_schema_type_graph`: builds JSON Schema as strings; **enums and non-struct nominals return None**. Fed by `sema_http_route_handler_schemas` 2611. (b) Core `Core/HTTP/Server.jet:1982` `__route_handler_contract(info: FunctionInfo, schemas)` and `route_type_schema` 2033: **None for `.Enum`**; every param is `"in":"query"`, even path params; the body is inferred from recorded `request.json<T>()` calls. Also `route_contract` 1971 and `route_complete_contract` 2126. (c) `Core/Predicate/Predicate.jet:1065–1100` `json_schema_field`/`json_schema_object` (used by `Refinement.jet:212–215`). (d) CLI v8 schema bytes: runtime `encode_schema_payload` (`CLI.jet:154`) **plus two near-identical inline copies** in the expansion (1289–1406 method commands, 1408–1527 bound-function commands; the whole block is 1139–1527). (e) App facts JSON hand-built in `Core/Web/Web.jet:4152–4212`; `openapi` 4235, `openapi_mux` 4247, `openapi_route_input` 4672. (f) `Compiler/JetCLI/Source/CLI/WebGraph.jet` (2194 lines) **re-walks the AST builder chain** (`jet_cli_web_struct_mount` 719, rows 852–869, `jet_cli_web_wire_text` 225 for constant defaults) to rebuild route fields. No `json.schema<T>()` exists (`Core/Encoding/JSON.jet` has no schema). | 6 |
| **Help** | CLI string concatenation (`CLI.jet` 880–951, 1027–1135); per-param help is the placeholder "value for --flag"; ConsoleRegistry `help()`; OpenAPI descriptions from `#Doc`; nothing for MCP. | 3 |
| **Client** | `app.Remote` through sema (`__AppCall`/`RemoteArgs` payloads); Jetpack binders in `Jetpack/PackageModel/Source/Foreign/Binders/*` (Python.jet 244 lines, JavaScript.jet, Go.jet…); `#Export` host headers through `Pipeline.jet:6286` `jet_driver_c_export_rows`. No CLI or MCP client. | 3 |
| **Edge type law** | E1305 `UnmappedCLIFieldType` (CLI); E0702 `FfiBoundaryTypeNotAllowed` (`Compiler/Prelude/Diagnostics.jet:8207`); `E-WEB-ABI-TYPE` `WebBoundaryTypeNotAllowed` (8994); `Guest.jet` C-safe law (`sema_guest_scalar`, E3203, E1341); E2805 (a job method needs a read-only self and a concrete signature); `ServiceWorkerShape` (`Service.jet:2185`, handlers capture nothing). | 5 |
| **Registration/discovery** | `app.mount` / `mux.mount` (sema special case, 2875 lines); `#CLI` on the `run` arg type; Prelude `#Job` (`Compiler/Prelude/Markers.jet:256`) via the compiler-projected `is_job`/`job_metadata`; `#App.Job`, `#App.Every`, `#App.Webhook` (`App.jet:220–339`); `#Export` (`Spellings.jet:121–126`, `MarkerHooks.jet:20,69`); `M.reflect().uses` built (`Examples/Metaprogramming/Reflection/MarkerUses.jet`). | 6 |

### 1.2 Findings that are defects today, independent of #7005

- **F1.** `__route_input` (`HTTP.jet:817`) discards decode errors, and
  `__route_rejected` (829) answers a plain `400`. The proposal's
  `400 {"errors":[{"at":"id",…}]}` shape does not exist, so callers get no
  field path.
- **F2.** OpenAPI marks every handler param `"in":"query"`
  (`Server.jet:1982`). A `/jokes/:id` path param is published as a query
  param, so the document misdescribes the live route.
- **F3.** Enum-typed inputs and outputs get no schema from either generator
  (`HTTPMount.jet:2353`, `Server.jet:2033`), although `#Codable` fully
  supports enums with `tag:` (`Codable.jet:211–278`).
- **F4.** CLI v8 schema bytes are encoded three times (`CLI.jet:154`,
  1289–1406, 1408–1527). A field added to one copy silently forks the
  `__jet_section_command_<T>` format.
- **F5.** E1318 carries two meanings, a length limit and a duplicate. This
  violates I4 ("never reuse a code for a new meaning").
- **F6.** The C export symbol is computed twice: `Pipeline.jet:6339`
  `jet_driver_c_symbol` and `Guest.jet:96` `sema_guest_export_native_symbol`.
- **F7.** A Prelude `#Job` with parameters is never selectable
  (`Pipeline.jet:6306–6336`, `selectable: scope != .Internal &&
  params.len() == 0`), although D-JOB-ARGV1 gives a job its argv.
- **F8.** I8: two schedule spellings (`#Job(every:)` in Prelude,
  `#App.Every(cron:)` in `App.jet:333`) and two job markers (`#Job`,
  `#App.Job`), plus the `core.jobs` queue (`Core/Jobs/Jobs.jet`). c3 says
  "`#Job`" without saying which.
- **F9.** `WebBoundaryTypeNotAllowed` uses the code `E-WEB-ABI-TYPE`, which
  is not of the `E####` form. The registry's acceptance of it needs checking
  (I4).
- **F10.** The name `Boundary` is already taken five ways:
  `ForeignBoundaryContract` (`Jetpack/PackageModel/Source/Foreign/Bridge/BoundaryContract.jet:294`),
  `ForeignBoundaryCapability`/`Observation`/`Disposition`,
  `ForeignBoundaryIdentity` (`BridgeIdentity.jet:62`), `ImportBoundary`
  (`Manifest/Blocks/Boundaries.jet:5`), the web "pending boundary"
  (`WebGraph.jet:372`), and the E0702/E-WEB-ABI-TYPE "boundary type" wording.

### 1.3 What already works and is reused, not rebuilt

- `Decode: trait { decode: fn(tree: Dyn) -> Self [FieldError]! }` and
  `Encode` (`Core/Encoding/Encoding.jet:560–568`). Both are compiler-owned
  (`Compiler/Prelude/Traits.jet:161,173`), and lists, options, unions and
  structs derive them. `FieldError{path, reason}` is a builtin record
  (`CoreRecordRows.jet:669`). `__decode_under` (622) frames paths.
- `Format` (`Encoding.jet:339`): `name`, `read(bytes) -> Dyn`,
  `write(Dyn) -> bytes`. It is the right seam for body formats.
- Template splicing with argument spread, `f(...#{args})`
  (`CLI.jet:1785`, `Codable.jet:799`), which removes arity caps.
- `M.reflect().uses` (D-MARKER-USES1), which folds to a constant.
- The `check: fn(self, call: CompilerCall)` marker hook, which sees
  `call.args[i].function == .Val(info)` (`Service.jet:2207`). A builder call
  site can read the passed function's `FunctionInfo` at compile time.
- `EffectAccess.tool_annotations` (`Core/Prelude/Prelude.jet:1703–1737`),
  which maps effects to MCP hints.
- The MCP protocol core
  (`Jetpack/Integrations/Source/MCP/MCPProtocol.jet`, `MCPMessages.jet`).
  **No typed tool builder exists.**

---

## 2. Strongest existing solutions

| Peer | What it gets right | What Jet must not copy |
|---|---|---|
| **Smithy** (smithy.io/2.0/spec) | One protocol-neutral *operation* model; per-protocol **binding traits** (`@http(method, uri)`, `@httpLabel`, `@httpQuery`) are explicit data on the model; errors are modeled shapes with `@error("client")` and `@httpError(404)`; codegen per language is a plugin outside the core. Closest peer to #7005. | An IDL separate from code. Jet's IDL is the function signature. |
| **gRPC / protobuf** (grpc.io/docs/guides/error; google.aip.dev/193) | One schema, generators as `protoc-gen-*` plugins; a **closed canonical status-code set** that every transport maps (grpc-gateway maps codes to HTTP). This is the model for one failure projection. | Schema-first codegen and stringly `Any` details. |
| **FastAPI + pydantic** (fastapi.tiangolo.com; docs.pydantic.dev) | Type hints drive validation, OpenAPI and docs from one model; a validation failure is a list of `{loc, msg, type}` returned 422. That is one decoder, one schema and one error, the property c2 asks for. | Runtime reflection and exceptions as control flow. |
| **FastMCP** (gofastmcp.com) | `@mcp.tool` on an *explicit server object* derives `inputSchema` from the same pydantic model; tool errors become `isError: true` results, distinct from JSON-RPC protocol errors. Registration is explicit, in line with D-MCP-SURFACE1. | A decorator that mutates a global at import time. |
| **serde** (serde.rs/data-model.html) | One data model, many formats; string-leaf formats (`serde_urlencoded`) parse a leaf when the type asks (`deserialize_i64`). | The visitor API per format. Jet's tree-based `Decode` instead needs one text-leaf parser (§3.3). |
| **clap derive** (docs.rs/clap) | One struct gives parser, help and errors; `value_parser!` reuses `FromStr`/`ValueEnum`. | Its own type-to-parser table, the same mistake as `CLIValueKind`. |
| **axum extractors** (docs.rs/axum/latest/axum/extract) | Each param is an extractor; a rejection implements `IntoResponse`, which is one place to map failure. | `Handler` impls macro-generated per arity (up to 16). Jet's spread splicing makes arity caps unnecessary. |
| **Swift Codable / ArgumentParser / swift-openapi-generator** | Compiler-synthesized codecs; `ParsableCommand.validate()` runs one validation hook before `run`. | The OpenAPI generator is spec-first, the opposite direction. |
| **PyO3, napi-rs, wasm-bindgen** (pyo3.rs; napi.rs; rustwasm.github.io/wasm-bindgen) | Mature host glue; wasm-bindgen emits `.d.ts` from the same types. | **Per-language conversion traits** (`FromPyObject`, `FromNapiValue`, `IntoWasmAbi`): exactly the "per-language derivation" c4 forbids. |
| **uniffi** (mozilla.github.io/uniffi-rs) | One interface (`#[uniffi::export]`), with bindings for Kotlin, Swift, Python and Ruby; third parties write bindgens for other languages. Closest peer to c4 and D-FFI-EXPORT3. | The scaffolding is a serialized buffer for compound types. Measure before adopting it. |
| **Roc glue** (roc-lang.org) | A *glue spec written in Roc* reads a type description and writes host types. Host glue is a library, as D-FFI-EXPORT3 wants. | — |
| **Zig comptime** (`std.json.parseFromSlice` via `@typeInfo`) | A decoder driven by comptime reflection, with no derive at all, specialized per type with zero runtime schema. That is the size model #6497 needs. | No validation layer and no error paths. |
| **Go net/rpc, cobra** (pkg.go.dev/net/rpc; cobra.dev) | net/rpc constrains the method shape (`func (t *T) M(args A, reply *R) error`), a simple contract. | Runtime reflection; cobra is imperative, with no types. |
| **OCaml cmdliner, ppx_deriving_yojson** | cmdliner terms compose; ppx derives per type. | Two separate derivations, one for argv and one for JSON: the duplication #7005 removes. |
| **Haxe / Reflaxe** | Targets as libraries (see the D-EXPORT-TARGET1 review). | Version skew between target and compiler (that review's gap X2). |

**Synthesis.** The strongest designs do three things:

- They separate a protocol-neutral operation model (Smithy, protobuf,
  pydantic) from explicit per-protocol binding facts (Smithy traits, axum
  extractors).
- They map failure through a closed canonical code set (gRPC).
- They put per-language generators outside the compiler (protoc plugins,
  uniffi bindgens, Roc glue).

Jet can beat all of them on one axis: the model is the checked function
signature itself, with no IDL and no runtime reflection, folded at comptime.

---

## 3. Unified architecture

### 3.1 Single sources of truth

| Truth | Owner (one place) | Projections |
|---|---|---|
| Operation shape | `Core/Boundary/Shape.jet`: `Shape` computed at comptime from the reflected `Type`/`FunctionInfo`, `#Codable` options, predicates and `#Doc`; memoized per type identity; recursive types become `$ref` | JSON Schema 2020-12 (`json.schema<T>()`), OpenAPI components and params, the CLI v8 section record, MCP `inputSchema`/`outputSchema`, help text, the export table rows for `Language` packages, the WebGraph route fields |
| Text leaf → value | `Core/Boundary/Leaf.jet`: one grammar per scalar kind | argv, env, path, query, header and form values, the ConsoleRegistry parse |
| Input validation | the input record's `Decode` (predicates and refinements included) | every tree edge; the C edge runs the same generated validation on its typed layout (§3.6) |
| Failure projection | `Core/Boundary/Failure.jet`: `BoundaryFailure{kind, public, detail, fields}` built from `Display` (public) and `Debug` (operator), per D-FAIL-MODEL1 | HTTP status and body, CLI exit code and stderr, MCP `isError` result, job retry or give-up, C status carrier (#6504 c7) |
| Trampoline | one derivation (ballot B1) | every edge's dispatch |
| Registration | explicit, per ratified decisions: `app.mount`, `#CLI` entry, `jet <job>`, the MCP builder, the export table | none: markers carry binding facts only (the Smithy model) |

### 3.2 The trait

The sketch uses registry syntax only: associated types as in `Iterator`,
trait constants as in `Format`, and the `[FieldError]!` failure as in
`Decode`. Names are subject to ballot B4.

```jet
// The contract of one callable edge: its input record, its answer, its
// failure, and the shape every edge projects.
Boundary: trait {
    Input: type,
    Output: type,
    Failure: type,

    name: String,
    shape: BoundaryShape,

    decode: fn(tree: Dyn) -> Input [FieldError]!,
    call: fn(self, input: ^^Input) -> Output Failure!,
    encode: fn(output: Output) -> Dyn,
    fail: fn(failure: Failure) -> BoundaryFailure,
}

// What a failed call says: `public` to the caller, `detail` to the operator
// log only, `fields` for a refused input.
BoundaryFailure: struct {
    kind: FailureKind,
    public: String,
    detail: String,
    fields: [FieldError],
}
```

`call` carries the wrapped function's effect row (gap K13). A builder whose
authority lacks that row is refused with a registered code.

### 3.3 Per-edge adapters (library code, no compiler)

Each adapter turns its wire into **one `Dyn` object keyed by parameter
name**, using the shape, then calls `B.decode`. It is the only per-edge code.

| Edge | Adapter | Binding facts from |
|---|---|---|
| CLI (`#CLI`, D-CLI-ARG1) | argv → object; flags, positionals, env and defaults come from the shape; text leaves go through `Leaf` | `#Arg(flag_only:, short:, env:)` |
| Prelude `#Job` | the same CLI adapter over the argv after the job name (D-JOB-ARGV1). This fixes F7. | `#Job(...)` |
| HTTP route / App endpoint | path and query text through `Leaf`; the body through a `Format` (`json.Codec`) as one subtree, *moved* into the object, not copied. Each parameter is read only from its one declared location; a duplicate (the same name twice in the query, or in both the path and the query or body) is refused with a registered code, never resolved by first-wins or last-wins (A27) | the route marker template plus D-ENDPOINT-SHAPE1's explicit mapping. The location is declared, never inferred from recorded calls. This fixes F2. |
| App job / Remote / enqueue | the existing payload is already the object (`RemoteArgs`) | `#App.Job` |
| MCP tool | the JSON-RPC `arguments` object is the tree | builder call (ballot B2) |
| `#Export` / `#Foreign` | no `Dyn`: the C ABI layout stays the compiler's (I2, I3); Boundary supplies the shape to `Language` packages and the failure projection | `#Export(hosts…)` (D-FFI-EXPORT3) |

Raw escapes stay as ratified: `core.args` and raw argv (D-CLI-RECIPE1), and
handlers that take an `HTTPRequest` or return an `HTTPResponse`. A raw
handler contributes only its method and path to the shape. Its
`#Recorded request.json<T>()` inference feeds the **same** `Shape` generator
for `T`, so the generator count stays at one.

### 3.4 Where the trampoline comes from (ballot B1)

A library cannot today turn an arbitrary *function value* passed at a call
site into typed decode-and-call code. `check:` hooks can read `FunctionInfo`
but cannot generate code, which is why sema synthesizes AST in
`AppJobs.jet:188`. The ConsoleRegistry example shows the library ceiling:
three arguments, unrolled by hand. The options:

| Option | Mechanism | Verdict |
|---|---|---|
| A. Derive over function items | `impl Boundary.Derive { expand: fn(target: Target) {…} }`, written in Core like `impl Equatable.Derive` (`Compiler/Prelude/Derives.jet:19`), over the item's `signature.params` with `f(...#{args})`; triggered where a function item is used as a `Boundary` | **Recommended.** One template in Jet, reviewable and the same on every tier. It needs a compiler capability: a named function item as a derive target. The spec has no "function item type" (`spec.md:2768` names function items only for borrowing), so this is the one compiler addition, and it collapses three synthesizers (I8). |
| B. One sema builtin role | generalize `sema_app_job_statements` into `#Builtin.Role(.BoundaryOf)` | Acceptable fallback. It keeps the trampoline in sema code no library author can read. |
| C. Marker-only, at the declaration | each edge marker's `expand` calls one shared Core template | Fails c5: the MCP builder must accept unmarked functions (D-MCP-SURFACE1). |
| D. Arity impls (axum) or runtime reflective invoke (Go, FastMCP) | — | **Rejected**: arity caps and bloat; dynamic invoke breaks I1 and the performance gate. |

### 3.5 Tiers (I9)

`Shape` is computed by ordinary Core Jet under `#run`, so O0 (`jet run`,
`jet dev`, comptime), O1, O2 and web share it by construction. `Leaf` is
written in Jet and never calls a host parser: no JS `parseInt` or
`Number()` on web, which is the X3 lesson from the D-EXPORT-TARGET1 review.
Edge applicability: CLI and `#Job` do not apply to web; HTTP and MCP do
(server on native, client on web); `#Export(wasm)` is the web export.

### 3.6 What sema keeps (I2, I3)

Sema keeps the edge type law. One "this type has no shape on this edge"
check replaces E1305 and the shape-related part of E2805. E0702,
E-WEB-ABI-TYPE and the `Guest.jet` C-safe law stay as they are, because they
are ABI facts. Codegen lowers the derived trampolines like any other code.
A backend refusal of one is exit 101 (I2).

---

## 4. Adversarial attack matrix

| # | Class | Attack | Mitigation or rejection |
|---|---|---|---|
| A1 | Soundness | Text-leaf coercion lets in `"007"`, `"+5"`, `"1e3"` for `Int`, `"NaN"`/`"inf"` for `Float`, an over-range exact `Int`, Unicode digits, or `"null"` for an optional. Today `__route_input` accepts whatever either JSON parse accepts. | One `Leaf` grammar per kind, specified in the reference page. Every edge goes through it. The `boundary_leaf_grammar` cases fix each spelling on every tier. |
| A2 | Soundness | Predicates and refinements are skipped on one edge. | Validation lives only in the input record's `Decode`. The C edge calls the generated validator on the typed layout (B7). Cross-edge case K19. |
| A3 | Soundness / security | Private or `.Skip` fields cross (#6865 c3). | Output goes through `Encode` only, which honors `priv` and `#Codable(.Skip)`. A golden asserts their absence on HTTP, MCP and CLI JSON output. |
| A4 | Security | Mutation runs before policy (#6865 c6). An upload body is read before `#App.UploadCheck`. | The adapter order is fixed: head (auth, limits), then decode, then policy, then call. Streams (`Upload`) are a shape kind the adapter hands over unread and never `Dyn`-decoded. |
| A5 | Security | `Debug` detail (SQL text, secrets) leaks to the caller. | `BoundaryFailure.public` comes only from `Display`, and `detail` goes only to the operator log. Test K15 puts a secret in `Debug` and greps every edge's caller output for it. |
| A6 | DoS | A deep or huge tree, or argv flooding. | `EncodingLimits` and `C_MAX_BODY_BYTES` are applied before decode, and an argv limit before the CLI adapter. The limits sit in the shape, so they are the same per edge. |
| A7 | Aliasing | The body subtree aliases the request buffer into the output. | The adapter *moves* (`^^`) the subtree into the input object. `call` takes the input by move. `Dyn` values are owned. No borrow crosses `call`. |
| A8 | Lifetime | A Boundary over a closure that captures locals outlives them. Over a bound method, the receiver lifetime is unclear. | Only top-level functions and methods of a value moved into the registry qualify. Reuse the `ServiceWorkerShape` rule ("top-level functions that capture nothing", `Service.jet:2185`) under one Boundary diagnostic. |
| A9 | Concurrency | HTTP and MCP call one service at once while `self` mutates. | A Boundary method requires a read-only `self`, generalizing E2805. State lives in `Shared`/stores, as in `JokesAPI.jet`. |
| A10 | Effects / authority | An MCP tool exposes `-[DB.Replace]>` with no destructive hint, or a server without `DB` authority registers it. | `call` carries the effect row (K13). The tool annotations come from `EffectAccess.tool_annotations`, never hand-set (K14). Destructive tools preview first (review C24). |
| A11 | Generics | `fn<T>` has no concrete shape. | Refused by the type law with one code. Instantiated wrappers are allowed. |
| A12 | Defaults | A computed default (`Time.now()`) cannot go in a schema. | The shape carries constant defaults only, as `jet_cli_web_wire_text` does today. A computed default is shown as "computed" and the param is optional in the schema. A registered note, not an error. |
| A13 | Output | A function returns a handle, stream, iterator or `Unit`. | The type law refuses non-`Encode` outputs (other than stream kinds). `Unit` maps to 204, exit 0 and an empty MCP `content`. |
| A14 | ABI | The C export symbol is computed twice (F6); host stubs drift from the compiler's export table. | Unify the symbol function first (S0). The export table carries a version and a shape digest, and a `Language` package built for another version gets a registered error (D-EXPORT-TARGET1 review, X2). |
| A15 | ABI / performance | The C path detours through `Dyn`. | **Rejected.** C keeps typed layouts (#6946). Only validation and failure projection are shared (B7). |
| A16 | Bootstrap | Core starts using the function-item derive before the seed compiler has it; JetCLI's own command line depends on `#CLI`. | Two-stage landing: the compiler capability (B1-A) lands and rebuilds first (`jet build --profile dev Compiler -- --rebuild-core`), and Core uses it in the next batch. Every sema deletion lands only after its Core replacement is green on the batch compiler. The compiler's own command line does not use `#CLI`: `git grep -n '#CLI' -- Compiler` at `743ace5c7a0` finds no `#CLI` declaration in any compiler package's source, only comments, diagnostics text and user-program text. That user-program text is what S4 must migrate in the same batch (greenfield): `Compiler/JetDriver/Tests/CLIArgsDecode.jet:21`; the JetSema fixtures `Compiler/JetSema/Tests/Fixtures/FailureMarksCLIEntry.fixture/CLIEntry.jet:6` and `FailureMarksCLIEntryUnmarked.fixture/CLIEntryUnmarked.jet:6`; the `jet new` template strings at `Compiler/JetCLI/Source/CLI/Host.jet:4365-4366`, whose `jet new` goldens are re-run; and the embedded test programs at `Compiler/JetCLI/Tests/PublicAPIPorts.jet:88`, `Compiler/JetParser/Tests/Parser/MarkerRegistryCoverage.jet:132`, `Compiler/JetParser/Tests/Parser/State02.jet:81` and `Compiler/JetSema/Tests/OutputFixtures.jet:394`, if the S4 expansion changes what they assert. |
| A17 | Byte identity | #6497 c2 requires `#CLI` help, refusal, EBADF and EPIPE output byte-identical to dev `360e470044`. | The CLI help renderer must reproduce today's bytes. Goldens are rerun unchanged. Any intended text change (for example real per-param help instead of "value for --flag") needs a reason checked against the spec and the owner's view of #6497 c2. |
| A18 | Binary size | #6497 c1 allows ≤ 16 KB of CLI-attributable bytes. A runtime schema walker and generic `Dyn` path would exceed it. | `Shape` folds at comptime; help and OpenAPI text become rodata constants. `Leaf` code exists only for the kinds used. No runtime renderer unless the program calls one. Gate: #6497 c1 numbers do not get worse. |
| A19 | Performance | The intermediate `Dyn` loses to serde's direct deserialization on HTTP JSON cells (peer floor, Jet/peer < 1.00). | No worse than today: `request.json<T>()` already builds `Dyn`. The adapter must add **zero** extra tree passes (one object per call, subtrees moved). A fused format-to-record decode is a codec card, not this one. Proof: `jet perf` on one HTTP cell and one MCP cell before and after, plus a second, different program. |
| A20 | Compile time | Shape × edges × functions blows up expansion; recursive types loop. | Shape is memoized per type identity, and recursion uses a name graph with `$ref`, as `sema_http_route_schema_type_graph` already does. Measured on a synthetic 500-endpoint program against the 30M LOC/s target; recorded, not gated. |
| A21 | UX: identical errors | CLI users expect `--id`, HTTP clients `/id`; "identical" errors read wrong somewhere. | `FieldError.reason` is byte-identical across edges. Only the path rendering is per edge (`--id`, JSON pointer, `id`). The cross-edge case K19 asserts both. |
| A22 | UX: unknown inputs | CLI refuses an unknown flag; HTTP ignores extra query keys; MCP is unspecified. c3 demands identical validation. | Owner ballot B6. Denying every unknown query key breaks real web traffic (tracking params); allowing everything breaks c3. |
| A23 | UX: one function, three edges | `#CLI` struct fields are flags and route sites are methods, so one declaration cannot be both (verdict item 4). | Owner ballot B9. |
| A24 | I8 | `Boundary` collides with the five existing names (F10). Two job and two schedule mechanisms (F8). | Ballots B4 and B8. |
| A25 | Versioning | A published operation's shape changes and breaks old clients (#6558, #6865 c10). | The shape digest lives in the export table and the OpenAPI document. `#Codable(published)` snapshots extend to operation shapes (criterion K20). |
| A26 | Diagnostics | New refusals with no code, snapshot or what/why/fix (I4). | Each new code gets a `Compiler/Prelude/Diagnostics.jet` row, UI snapshot and `diagnostics_coverage` pass. Retired codes (E1305 meaning, E2805 shape part) are deleted, never reused. |
| A27 | Soundness / security: parameter pollution | An HTTP caller sends `?id=1&id=2`, or the same name in the path and the query, or in the query and the JSON body, so a proxy, a policy check and the handler each see a different value (HTTP parameter pollution). Today `__route_input` has no declared location to enforce. | Each parameter is read only from its declared location (D-ENDPOINT-SHAPE1's explicit mapping); a name sent in any other location is an unknown input under B6. A parameter that appears more than once in its location, unless its shape is a list, is refused with a new registered code (what/why/fix and a UI snapshot), never resolved first-wins or last-wins. Proof: `Tests/Cases/Boundary/parameter_pollution_*` (duplicate query key, path-versus-query, query-versus-body) on O0, O1, O2 and the web client (K21). |

---

## 5. Verdict and binding cutover

**Verdict: build, gated on ballots B1, B2, B3, B7 and B9.** B4, B6 and B8
may run in parallel but must land before S4. Within approved scope,
implementation choices are the workers' to make.

### 5.1 Cutover table (binding)

| Stage | Add | Modify | Delete |
|---|---|---|---|
| **S0** prerequisites (no behavior change) | — | `Compiler/JetSema/Source/Sema/Guest.jet:96` becomes the one C symbol function | `Pipeline.jet:6339` `jet_driver_c_symbol`; the duplicate E1318 meaning (split into a new code with snapshot, F5) |
| **S1** Core kernel, both paths live | `Core/Boundary/Boundary.jet` (trait, `BoundaryFailure`, `FailureKind`), `Shape.jet`, `Leaf.jet`, `Failure.jet`; `json.schema<T>()` in `Core/Encoding/JSON.jet` delegating to `Shape` (#6865 c9); spec page `Docs/Spec/Reference/boundaries.md` | `Core/Predicate/Predicate.jet:1065–1100` renders through `Shape` | — |
| **S1b** compiler capability (if B1-A) | function-item derive target in sema/expand; UI snapshots | `Compiler/Prelude/Derives.jet` gains `impl Boundary.Derive` | — |
| **S2** HTTP and OpenAPI | path/query/body adapter; 400 body carrying `fields` (F1) | `Core/HTTP/HTTP.jet:817,829`; `Core/HTTP/Server.jet` route contract from `Shape` with declared locations (F2, F3); `Core/Web/Web.jet:4152–4212,4235,4247,4672` | `HTTPMount.jet:2353` `sema_http_route_schema_type_graph`, `:2611` `sema_http_route_handler_schemas`, `sema_predicate_json_members` use; `Server.jet:2033` `route_type_schema`; the quoted-then-raw heuristic |
| **S3** App endpoints, jobs, Remote | one tree adapter merging `RemoteArgs` and `__AppCall` | `Core/App/App.jet:9081–9115`, `Core/Web/Web.jet:99–151`; `HTTPMount.jet:936–1380` call the derived trampoline | `AppJobs.jet:188–225` `sema_app_job_statements` AST synthesis; `WebRecordedError`, `__reply_err`, `__failed`, `__rejected` as separate mappings |
| **S4** CLI | CLI adapter over `Shape` and `Leaf` | `Core/CLI/CLI.jet` expansion (425–1640+) emits from `Shape`; help from `Shape` and `#Doc`, byte-identical (A17); in the same batch (greenfield), the `#CLI` user-program text inside the compiler listed in A16: `Compiler/JetDriver/Tests/CLIArgsDecode.jet:21`, the two `FailureMarksCLIEntry*.fixture` programs under `Compiler/JetSema/Tests/Fixtures/`, and the `jet new` templates at `Compiler/JetCLI/Source/CLI/Host.jet:4365-4366` (with the `jet new` goldens re-run), plus the embedded test programs A16 names where their assertions change | `CLI.jet:492–503` string type matching and `CLIValueKind`; inline v8 encoders 1289–1406 and 1408–1527 (F4); per-kind `int_of`/`float_of` copies; E1305 meaning (replaced by the shared type-law code) |
| **S5** Prelude `#Job` | typed job params via the CLI adapter | `Pipeline.jet:6306–6336` selectable rule; `Front.jet:1273,1304`; `Sema/Jobs.jet:286–301` | the `params.len() == 0` restriction |
| **S6** MCP | typed builder `.tool(b)` accepting any `Boundary`, schema from `Shape`, annotations from effects | `Jetpack/Integrations/Source/MCP/*`; `Core/Service/Service.jet:174` `ToolErrorReport` becomes a projection of `BoundaryFailure` | the separate MCP error mapping |
| **S7** Export / foreign | export-table rows from `Shape` for `Language` packages (D-FFI-EXPORT3) | `Core/Prelude/Prelude.jet:1803` `Language` gains export/import writer methods; `Jetpack/PackageModel/Source/Foreign/Bridge/*` per B4 naming; `Core/Jobs/Jobs.jet:58–75` `JobError.from_error` becomes a projection | per-binder schema copies, where they exist (Binders/*, `Data/JSONSchemaBinder.jet`: to audit in S7) |
| **S8** tooling and docs | example and goldens, editor grammars, reference pages | `Compiler/JetCLI/Source/CLI/WebGraph.jet` reads checked route facts and `Shape` instead of re-walking the AST; `Docs/Spec/spec.md` program-entries section; `Docs/Spec/Reference/typed-cli-and-outputs.md` | WebGraph field reconstruction (719, 852–869, 225); `Examples/.../ConsoleRegistry` hand parse (rewritten on `Leaf`, keeping its teaching point) |

Bootstrap rule: every "Delete" lands in the same batch as its migration
(greenfield cutover), but only after the replacement's goldens pass on the
batch compiler. S1b lands and rebuilds one batch before any Core use of it.

### 5.2 Acceptance proofs

| Proof | Kind | Tiers |
|---|---|---|
| `Examples/Apps/OneBoundary/` (folder name per `AcronymPathCase`): one operation served as a CLI command, an HTTP route and an MCP tool, with the same bad input refused identically on each; golden per edge | golden (I5) | O0, O1, O2; web for the HTTP/MCP client half |
| `Tests/Cases/Boundary/identical_validation_*`: bad `Int`, missing required, predicate failure, unknown key, nested enum, recursive type; byte-identical `reason`, per-edge path | cases | O0, O1, O2, web |
| `Tests/Cases/Boundary/leaf_grammar_*` (A1) | cases | every tier, including web |
| `Tests/Cases/Boundary/parameter_pollution_*` (A27, K21): duplicate query key, path-versus-query, query-versus-body, each refused with the registered code | cases | O0, O1, O2, web client |
| `Serde/JSONSchema` golden (#6865 c9), enums included (F3) | golden | O0, O1, O2, web |
| OpenAPI golden with path params `"in":"path"` (F2) | golden | O0, O2 |
| secret-in-`Debug` never reaches a caller (A5, K15) | cases | O0, O2 |
| typed `#Job` params selectable and decoded (F7) | cases | O0, O2 |
| UI snapshot per new or retired diagnostic | ui | — |
| #6497 c1 bytes and c2 byte identity unchanged | asm-parity census plus goldens | O2 |
| `jet perf` HTTP JSON cell and MCP cell, Jet/peer before and after, on two different programs | perf (recorded; G7 gates) | O2 |
| close gate: `jet check --keep-going`, `jet test Tests/Guards` | guards | batch compiler |

### 5.3 Gaps: every one becomes a criterion or a ballot (for the orchestrator to post)

**Owner ballots**

| ID | Question | Options (recommendation first) |
|---|---|---|
| B1 | Source of the trampoline | A: function-item derive in Core (one compiler capability); B: one sema builtin role; rejected: arity impls, runtime invoke |
| B2 | c3 "agent tool by adding markers" vs D-MCP-SURFACE1 | A: explicit `.tool(b)` builder, with c3 reworded to "one builder line"; B: a library marker in the MCP package read through `M.reflect().uses`, which partly supersedes D-MCP-SURFACE1 |
| B3 | `#Test` in c3 | A: drop `#Test` from implementers; `core.testing` *consumes* a Boundary (contract replay, schema-generated property inputs); B: keep it, defined as a parameterized test whose cases decode through the shape |
| B4 | Name | A: keep `Boundary` and rename the Jetpack `ForeignBoundary*` types to `ForeignBridge*`; B: `Operation` (Smithy's term); C: `Edge` |
| B5 | `FailureKind`, a closed set and its per-edge mapping table (public API) | gRPC-like small set (Invalid, NotFound, Denied, Conflict, Unavailable, Internal) with a default of Internal; or error-type-declared kinds |
| B6 | Unknown-input policy (A22) | per location: deny in body, args and argv, allow in query; or deny everywhere with an opt-out |
| B7 | c2 "one decoder" on the C ABI | A: shared validation and failure projection, typed layouts on C; B: literal `Dyn` on every edge (performance gate risk) |
| B8 | `#Job` vs `#App.Job`, `#Job(every:)` vs `#App.Every(cron:)` (F8) | collapse into one job and one schedule spelling, or ratify the split with named distinct meanings |
| B9 | One declaration on CLI, route and tool (A23) | A: route markers also on `.Function` sites, with `app.mount` taking functions; B: the shared unit is a service-struct method, and CLI binds it as a command (`user = Users.user`) with the receiver built from root flags; C: keep delegation and reword c3 |

**New criteria** (on the named card)

| ID | Card | Criterion |
|---|---|---|
| K1 | #6865 | Enum and non-struct nominal types have schemas in `json.schema<T>()` and OpenAPI (F3). |
| K2 | #7005 | E1318's two meanings split into two registered codes with snapshots (F5). |
| K3 | #7005 | One C export symbol function (F6). |
| K4 | #7005 | One CLI v8 schema encoder (F4). |
| K5 | #7005 | A `#Job` with typed params is selectable and decodes its argv (F7). |
| K6 | #6865 | A refused route input answers 400 with its `FieldError` list (F1). |
| K7 | #7005 | The `__route_input` heuristic is replaced by `Leaf` (A1). |
| K8 | #6865 | OpenAPI params carry their declared location (F2). |
| K9 | #6865 | The request body schema comes from the declared mapping; recorded-call inference survives only for raw handlers. |
| K10 | #7005 | `WebGraph.jet` reads checked facts; no AST route reconstruction. |
| K11 | #7005 | Per-param help comes from `#Doc`, consistent with #6497 c2. Allowing `#Doc` on params is to verify, and is a ballot if it is new. |
| K12 | #7005 | `E-WEB-ABI-TYPE` is checked against the code registry (F9). |
| K13 | #7005 | `Boundary.call` carries the effect row; a builder without the authority is refused with a registered code. |
| K14 | #7005 | MCP tool annotations come from `EffectAccess`. |
| K15 | #7005 | No `Debug` text reaches a caller on any edge. |
| K16 | #7005 | `Leaf` gives identical results on O0, O1, O2 and web. |
| K17 | #6497 | c1 and c2 hold after S4. |
| K18 | G7 | HTTP and MCP decode cells recorded on two programs. |
| K19 | #7005 | A cross-edge identical-validation case. |
| K20 | #6865 | Operation shapes join the `published` snapshot and migration check (c10). |
| K21 | #7005 | Each HTTP parameter is read only from its declared location, and a duplicated parameter is refused with a registered code; `Tests/Cases/Boundary/parameter_pollution_*` on every tier (A27). |
| K22 | #7005 | S7 audits binder-level schema copies under `Jetpack/PackageModel/Source/Foreign/` and lists deletions. |

Out of scope and left as is: the C ABI lowering itself (stays in sema and
codegen), the `core.args` and raw argv escapes, the raw `HTTPRequest` and
`HTTPResponse` handlers, and seeding or new machine writers.
