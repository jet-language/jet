# Canvas protocol

Canvas is a source-backed projection protocol. Ordinary Jet source is the only
semantic source of truth; clients may cache viewport and other private editor
state, but graph facts and edits come from checked source. The AST coverage is
cataloged in [`canvas-parity.md`](canvas-parity.md). This reference is for
Canvas clients, devserver contributors, and tools that consume the project,
graph, debug, query, action, and source-control documents.

The executable schema and transaction paths are in
[`SchemaApi.jet`](../../../Compiler/JetDevServer/Source/Canvas/SchemaAPI.jet),
[`GraphProjection.jet`](../../../Compiler/JetDevServer/Source/Canvas/GraphProjection.jet),
and [`EditActions.jet`](../../../Compiler/JetDevServer/Source/Canvas/EditActions.jet).
The source write seam is covered by
[`SourceModel.jet`](../../../Compiler/JetCanvas/Source/Host/SourceModel.jet) and
project writes by
[`ProjectTransactions.jet`](../../../Compiler/JetDevServer/Source/Canvas/ProjectTransactions.jet).
Vocabulary is in [Jet vocabulary](../vocabulary.md).

## Envelope and routes

Canvas HTTP responses use the shared status envelope: `schema` is
`jet.status/v1`, `action` identifies the request, `ok` reports success, and the
Canvas payload is under `canvas`. Examples in this document show that inner
Canvas payload for readability; clients must preserve the outer status envelope
and its reports.

The devserver exposes the Canvas routes under `/__jet_canvas/...` and
`/canvas/...`. The `/panel/...` aliases expose the same documents for panel
clients. A route alias does not change the schema or authority boundary.

All schema constants in this reference have `schema_version` `1` unless a
field table says otherwise.

## Project document

`GET /__jet_canvas/project`, `GET /canvas/project`, and the corresponding
`/panel/project` alias return `jet.canvas.project`. The project document is the
workspace/package layer above file graphs. Its source truth is ordinary project
files:

- `single_file`: the opened `.jet` file;
- `package`: `package.jet` plus package source files;
- `workspace`: `workspace.jet`, member `package.jet` files and source files,
  environment source such as `env.jet`, and `.jet/lock`.

Top-level fields are:

| Field | Meaning |
|---|---|
| `protocol` | Literal `jet.canvas.project`. |
| `schema_version` | Integer schema version; the value is `1`. |
| `project_root` | Display path for the package or workspace root. |
| `project_revision` | Stable hash of the projected source-truth file set. |
| `entry` | Entry source path relative to `project_root`. |
| `mode` | `single_file`, `package`, or `workspace`. |
| `capabilities` | Checked panel capabilities; unsupported capabilities are omitted or disabled. |
| `workspace` | `workspace.jet` projection with member names and paths, or `null`. |
| `packages` | Parsed `package.jet` facts for the root package and members. |
| `targets` | Package/build targets with package paths and manifest source. |
| `outputs` | Valid build outputs exposed by the normal launcher. Choices stay local until command authority receives them. |
| `envs` / `services` | `env.jet` projection from Jetpack evaluation, including package references, prompts, secrets, and dev services. |
| `files` | Projected source-truth files with per-file revisions and kinds. |
| `parts` / `part_conflicts` | Source parts and scan conflicts associated with the projected files. |
| `locks` | `.jet/lock` facts used by the projection. |
| `diagnostics` | Project-level Jet diagnostics. |
| `source_control` | Git text-truth summary. |
| `state_policy` | The boundary between source semantics and private view state. |

A representative inner payload is:

```json
{"protocol":"jet.canvas.project","schema_version":1,"project_root":"/repo","project_revision":"sha256-...","entry":"packages/game/src/main.jet","mode":"workspace","workspace":{"path":"workspace.jet","members":[{"name":"game","path":"packages/game"}],"diagnostics":[]},"packages":[{"path":"packages/game","manifest":"packages/game/package.jet","name":"game","version":"0.1.0","target":"web","deps":[],"targets":[{"package":"game","target":"executable"}],"effects_enabled":false,"diagnostics":[]}],"targets":[{"package":"game","package_path":"packages/game","manifest":"packages/game/package.jet","target":"executable"}],"outputs":[{"package":"game","package_path":"packages/game","manifest":"packages/game/package.jet","target":"executable"}],"envs":[],"services":[],"files":[{"path":"packages/game/src/main.jet","revision":"sha256-...","kind":"source"}],"parts":[],"part_conflicts":[],"locks":[],"diagnostics":[],"source_control":{"truth":"git-text"},"state_policy":{"semantic":"source","local":["tabs","viewport","selection","breakpoints","watches","comment_boxes","staged_nodes"],"shared_visual":"source-anchored-comments"}}
```

Project documents do not create a Canvas project asset. Package/workspace
semantics remain in `package.jet`, `workspace.jet`, source files, environment
source, and `.jet/lock`. Local tabs, zoom, selected nodes, breakpoints, and
watches may be cached locally. Shared visual intent uses source-anchored Canvas
comments or collapse hints only when the user chooses to share it.

## Resident session

`GET /__jet_canvas/session`, `GET /canvas/session`, and `/panel/session` return
`jet.canvas.session`. Canvas, text, graph, designer, preview, terminal,
debugger, test, and custom-server views read one resident identity and source
stream. The session is not a second semantic store.

```json
{"protocol":"jet.canvas.session","schema_version":1,"session":{"id":"jet-session-123-1","source_revision":"sha256-...","accepted_revision":"sha256-...","last_good_revision":"sha256-...","last_good_program":"web-build-2","state":"ready","clients":2,"run":{"output":"web","target":"browser"},"debugger":{"state":"active"},"tests":{"state":"idle"},"history":{"count":4,"receipts":[{"kind":"replace_source","status":"accepted","before":"sha256-old","after":"sha256-new","client":"client-a"}]},"listeners":{"canvas":{"host":"127.0.0.1","port":8080,"transport":"canvas"},"application":{"host":"127.0.0.1","port":49152,"transport":"application","routes":"application-owned"}},"custom_servers":{"owner":"application","transport":"application","reload":"source-transaction"}}}
```

Accepted and refused source/project transactions append receipts to shared
history. A stale revision is refused before write; undo and redo are checked
source transactions. `last_good_revision` and `last_good_program` change after a
successful rebuild, so a failed rebuild can show current diagnostics while the
preview and graph remain on the last accepted program. Reconnect reads the same
session object and preserves accepted edits, run selection, debugger state,
history, and last-good program for every client.

The Canvas listener and application listener are intentionally separate. Canvas
routes belong to the IDE transport. Application routes, custom hosts, ports,
middleware, and reload policy remain application-owned. In a web dev session,
`--canvas-port` selects the Canvas control listener and `--port` selects the
application preview listener; omitting either lets that listener choose its own
port.

## Project transactions

`POST /__jet_canvas/project/transaction`, `POST /canvas/project/transaction`,
and `/panel/project/transaction` edit package/workspace source through an
explicit multi-file envelope. They never write a Canvas project asset.

Required fields are:

| Field | Meaning |
|---|---|
| `schema_version` | Project transaction schema version, `1`. |
| `op` | Project operation name. |
| `project_revision` | Revision from `jet.canvas.project`; it must still describe the projected file set. |
| `files` | Touched source-truth files, each with `path` and expected `revision`. |
| `preview` | Optional boolean; `true` returns diff/audit without writing and defaults to `false`. |

The supported project operations are:

| `op` | Extra fields | Effect |
|---|---|---|
| `add_dependency` | `manifest`, `name`, `spec` | Inserts or updates one dependency through the manifest edit helper, then validates the package parser. |
| `remove_dependency` | `manifest`, `name` | Removes one dependency through the manifest edit helper, then validates the package parser. |
| `edit_pkg_field` | `manifest`, `field`, `value` | Edits a known package field or migration-era payload field, then validates the manifest parser. |
| `add_target` | `manifest`, `name`, `target` | Inserts or updates one package target and validates the manifest parser. |
| `create_package` | `package_path`, `name`, `target`, optional `entry` | Creates a package directory with `package.jet` and an entry source file. New files enter `files` with revision `missing`. |
| `add_workspace_member` | `workspace`, `member_path` | Creates or edits `workspace.jet` to include a package directory, then validates workspace evaluation. |
| `add_env_service` | `env`, `name`, optional `enable`, `port`, `run`, `ready`, typed `shutdown`, `data_dir` | Creates or edits `env.jet` to include a development service, then validates Jetpack evaluation. |
| `edit_game_selection` | target descriptors and `field_patch` | Edits a checked target selection; descriptors carry `source_id`, `revision`, `authored_instance_id`, and `source_span`. |
| `rename_binding` / `rename_function` | `source_id`, `from`, `to` | Renames the selected definition and resolved project references through one checked multi-file source transaction. |

A preview or successful edit response uses `jet.canvas.project.edit` and records
the authority, touched files, and write class. Its `diff` is the unified diff
of each touched file, without context lines, as `jet fmt --check --diff`
prints it:

```json
{"protocol":"jet.canvas.project.edit","schema_version":1,"ok":true,"op":"add_dependency","preview":true,"changed":true,"project_revision":"sha256-...","after_project_revision":"sha256-...","writes":"preview_only","authority":["canvas.source_edit:project"],"audit":{"touched_files":[{"path":"packages/app/package.jet","revision":"sha256-...","changed":true}],"diagnostics":[]},"diff":"--- packages/app/package.jet\n+++ packages/app/package.jet\n@@ -4,0 +5,1 @@\n+    logging: ../logging,\n"}
```

A stale `project_revision` or touched-file `revision` fails before any write:

```json
{"protocol":"jet.canvas.project.edit","schema_version":1,"ok":false,"kind":"conflict","message":"source file changed since this Canvas project was drawn"}
```

Apply mode builds overlays for all changed source files, runs the Jet formatter,
rechecks the front end, and evaluates the relevant package, workspace, or
environment input. A diagnostic leaves every source file unchanged. The shared
publish seam compares each expected source snapshot immediately before publish,
writes synced temporary files, atomically replaces changed files, and rolls back
already-published files if a later publish fails. The resulting audit distinguishes
`preview_only` from `source_transaction`; no graph-side semantic sidecar is
created.

## Graph document

`GET /__jet_canvas/graph`, `GET /canvas/graph`, and `/panel/graph` return
`jet.canvas.graph`. Add `?source_id=<project-relative .jet path>` to project a
source file inside the opened package or workspace. The server resolves that
path through the project document and rejects paths outside the project.

Top-level fields are:

| Field | Meaning |
|---|---|
| `protocol` | Literal `jet.canvas.graph`. |
| `schema_version` | Graph schema version, `1`. |
| `source_id` | Project-relative display path for the projected source file. |
| `revision` | Stable source hash echoed by edit transactions. |
| `fmt_fingerprint` | Hash of formatter-normalized source used to detect drift. |
| `source_text` | Current source text used by local undo/redo; clients may ignore it. |
| `graphs` | Function, test, and lambda graph documents. |
| `diagnostics` | Jet parser/sema diagnostics, not host-compiler output. |
| `facts` | Semindex handles and non-semantic Canvas facts. |
| `rails` | Display rail classes projected from checked semantics. |

A compact graph payload contains the fields clients must preserve:

```json
{"protocol":"jet.canvas.graph","schema_version":1,"source_id":"main.jet","revision":"sha256-...","fmt_fingerprint":"sha256-...","source_text":"square: fn(n: Int) -> Int { n * n }\n","graphs":[],"diagnostics":[],"facts":{"semindex_schema_version":21,"blueprint":{},"handles":[]},"rails":[]}
```

Each graph carries a stable `graph_id`, title, `source_span`, nodes, pins,
wires, regions, inline expressions, and the graph's `rails`. Nodes carry
`node_id`, `kind`, `archetype`, title, source span, layout, badges, and edit
affordances. `archetype` is one of `value`, `function_exec`, `function_pure`,
`control`, or `entry`. Function, method, and dispatch-shaped calls use
`kind:"function"`; enum construction uses `kind:"variant"`. Exec pins use
type `exec`.

Pins carry `pin_id`, `node_id`, name, direction, type, optional role,
`pattern_source`, ability, fallibility, effect-grant need, and `source_span`.
Pattern-match and dispatch arms use `role:"arm"` and `pattern_source`; editable
arms also carry `pattern_source_span`. List-literal item pins carry a narrow
source span, `append_op:"remove_multi_input_element"`, and `element_index`.
When the compiler cannot expose a narrower pin span, the owning source node
anchors it. Wires carry source spans; control wires also carry the source spans
of their connected statements.

### Blueprint facts

`facts.blueprint` contains source-derived affordances that do not change program
meaning, plus an optional live event projection:

- `state_graphs` contains checked typestate states and edges. A state records
  `terminal`, `reachable` (or `null` when no entry transition exists), and its
  source span. This compile-time metadata is not runtime state storage.
- `runtime_events` is `null` unless Canvas is opened with
  `/canvas?pid=<live Jet pid>`. With a PID, the graph uses the same owner,
  identity, and age checks as `jet inspect live` and projects only
  `executed, payload-free` `Event`, `AsyncEvent`, and `DecisionHook`
  observations:
  subscriptions, queue and backpressure counts, priority, failures, and
  lifecycle. A source call that did not execute does not appear.
- `event_dispatchers` contains checked source facts for `core.events`
  constructors and Event/AsyncEvent/Hook/DecisionHook/Subscription/EventScope
  calls. Each fact carries source span and text, resolved receiver type, and
  source-backed subscription scope when present. These facts are ordinary Jet
  source truth; they never populate `runtime_events` or claim execution.
- `interfaces` contains source-authored traits and trait-impl facts for
  interface views and create-impl transactions. Compiler-generated derives stay
  out of this source-authoring surface. Facts include module scope, associated
  types, canonical method signatures, required/default status, effect row, and
  source span.
- `task_flows` contains `task` spawn/join/channel and `#Task(.Group)` facts for
  asynchronous rails.

Rails are display facts only. They project control flow, data flow, fallible
propagation, async/task scopes, effects and abilities, unsafe/proof regions, and
runtime debug overlays already proven by the front end. A rail never adds
behavior.

### Source-backed visual state

The editor shell reads `jet.canvas.project.files` for the Files rail and passes a
selected path as `source_id`. Functions come from `graphs`; variables come from
function parameters and local binding/assignment/get nodes. Details edits
function inputs/outputs through `graph.function`, inline initializers through
`inline_exprs`, and all writes through checked rename, signature, or inline-edit
transactions.

A Details control exists only when a live source operation exists. A child edit
rebuilds its parent expression and uses `edit_inline_expr`. Validation, stale
revision refusal, Escape, blur, undo, and redo preserve the original source
when the candidate is invalid.

Shared Canvas comments persist as ordinary source comments:

```jet
// canvas:comment span=120..260 title="damage path" color="#2f80ed" alpha=0.25 bounds=(10,20,320,140)
```

The span is shared truth. Title, color, alpha, and bounds carry visual intent;
stale anchors degrade to auto-layout or local view state. V2 `comment_boxes`,
`staged_nodes`, staged wires, and copy/paste clipboard state are private editor
state. They do not appear in graph JSON and do not write Jet until a staged node
is connected to a source-backed pin or a paste operation creates a valid source
transaction.

Source-backed paste uses `replace_source` with `source_edit:"paste_clone"`. The
client renames cloned bindings against the current source, inserts the clone
after the selected source span, and shows rename pairs in Details. The
clipboard carries the source revision; a changed revision rejects paste without
writing source. “Paste as staged” stays local until a compatible source-backed
connection materializes it. Entry and return anchors are not copyable. Mixed or
source-incompatible selections use staged fallback only when every selected node
has an insertable descriptor.

Collapsed views persist as ordinary comments:

```jet
// canvas:collapse span=120..260 title="validated path"
```

A collapsed region is a view over its source span. Every wire that crosses the
span is drawn on a tunnel pin of the collapsed node, named for the value it
carries. `extract_collapsed_region` turns the region into an ordinary helper:
values read from outside become parameters, and the bindings later source
reads become its result, one value or a record the call destructures. A region
that returns, breaks or continues out of its function is refused.

`extract_inline_expr` writes an ordinary helper function and replaces the
selected expression with a helper call. `inline_helper_call` replaces a call of
a one-expression helper with that expression. It is refused when a parameter
is read more or fewer times than once and its argument is not a plain name or
literal, and the front end must accept the rewrite.

Clients ignore unknown top-level and nested fields. Unknown fields are
forward-compatible only when they are non-semantic; a new field must not carry
behavior that an old client would silently miss.

## Debug session

`POST /__jet_canvas/debug`, `POST /canvas/debug`, and `/panel/debug` return
`jet.canvas.debug`. Debug state is local editor state. Breakpoints are anchored
to source spans and the source hash; Canvas does not write breakpoints or
watches to `.jet` files unless a shared-probe syntax is ratified
(D-CANVAS-DEBUGSTATE1).

Requests carry:

| Field | Meaning |
|---|---|
| `schema_version` | Debug schema version, `1`. |
| `source_id` | Optional project-relative source selected in the Files rail. |
| `revision` | Source revision from the graph document. |
| `session_id` | Returned by a running response to continue or stop that session. |
| `tier` | `native` (the default) keeps one live paused program; `native-recorded` replays a `jet run --record` recording, as `jet debug --replay` does, so the reverse commands and `why` run; `native-dump` reads a `.jetdump`, as `jet debug <dump>` does, where nothing runs. All run on Jet's own native debugger. A new session's tier follows `recording` or `dump`, and a tier that disagrees with them is refused `bad_request`; any other tier is refused `bad_request`. Continuations keep the tier: one that names another is refused `conflict` and the session kept. |
| `recording` | Opens a `native-recorded` session on the recording: the NAME of a `jet run --record NAME` run of the entry, or a project-relative `.jetproof-replay` path. A recording that can't be replayed answers its own report as a `diagnostic`. |
| `dump` | Opens a `native-dump` session on a `.jetdump` of the entry, a path taken from the entry's directory when relative. A dump of another program is refused `bad_request`. Its `#Secret` locals read redacted. |
| `commands` | `step`, `next`, `continue`, `finish`, `reverse-step`, `reverse-next`, `reverse-finish`, `reverse-continue`, `why <name>`, `locals`, `print <name>`, `backtrace`, `frame <n>`, `tasks`, `task <n>`, `events` or `disassemble [NAME \| LINE \| FILE:LINE \| FILE:A-B] [--bytes]`, with the console's short forms (`disas`). The reverse commands and `why` answer a refusal outside a replay; a dump answers that it doesn't run to every run command. `disassemble` lists machine code as the console does, into the transcript the overlay's `trace` shows. |
| `breakpoint_spans` | Local source anchors encoded as `start:end`, or `start:end@REVISION` to name the source revision the span was drawn on. |
| `breakpoints` | Optional line breakpoints for clients that already mapped spans. |
| `watches` | Local names evaluated at the stopped frame, or `name@REVISION` to name the revision the watch was drawn on. |
| `folded` | The machine panels the page has folded, `registers` or `disassembly`; the overlay leaves their fields out. Any other name is refused `bad_request`. |
| `reads` | Up to 8 reads answered at the stop and kept out of the transcript: `{"kind":"memory","where":WHERE,"count":N,"type":T}`, read as the console's `memory WHERE N as T` (`count` and `type` optional), or `{"kind":"disassembly","from":"0x…","skip":S,"count":N}`, the 1 to 64 instructions that start S instructions from `from` (S at most 64 either way). More reads, another kind or a bad bound are refused `limit` or `bad_request`. |
| `stop` | Optional boolean that ends a live session without changing source. |

A running response projects one bounded runtime snapshot:

```json
{"protocol":"jet.canvas.debug","schema_version":1,"ok":true,"source_id":"main.jet","revision":"sha256-...","session":{"id":"canvas-debug-1","state":"running","tier":"native-recorded","persistence":"local-source-span","source_id":"main.jet","revision":"sha256-..."},"overlay":{"debug_overlay":"running","runtime_state":"live","source_id":"main.jet","revision":"sha256-...","active_line":12,"active_span":{"start":240,"end":258},"active_graph_id":"fn:main.jet.run@1-20","active_node_id":"fn:main.jet.run@1-20:stmt:7","active_wire_id":"","wire_path":[],"breakpoints":[{"line":12,"source_span":{"start":240,"end":258},"state":"valid"}],"locals":[{"name":"total","type":"Int","value":"6"}],"watches":[],"call_stack":["#0 run() at main.jet:12"],"trace":[],"limits":{"locals_truncated":false,"watches_truncated":false,"call_stack_truncated":false,"trace_truncated":false,"wire_path_truncated":false}}}
```

The first request creates a source- and revision-bound session. On the
`native` and `native-recorded` tiers it builds the entry first (`jet build
-O0`, as `jet debug` does), so its answer comes once that build and the run
to the first stop are done, however long a loaded host takes; the protocol
sets no deadline on it. `runtime_state:
"live"` means values, stack, active node, and wire path came from the current
paused runtime snapshot. Finished values are historical and do not pulse the
graph. A program killed out from under the debugger (`SIGKILL`) ends its
session `"disconnected"`: the session's `state`, `debug_overlay` and
`runtime_state` are `"disconnected"`, and the overlay has no active line,
values or stack, nothing read at an earlier stop. A disconnected or stale
session clears its overlay before reporting the state. A later request sends
`session_id` and commands to continue the same session.

An anchor drawn on another revision than the request's is stale, since an edit
may have moved the code it named. A stale breakpoint stops nowhere and is
listed with `"line":null`, `"source_span":null`, its `anchor` and
`"state":"stale"`. A stale watch isn't evaluated and is listed with its `name`,
its `anchor` and `"state":"stale"`, with no value. A `start:end` anchor that
names no span of the source is stale too.

`active_node_id` is the statement node that starts first on the active line,
or the narrowest node touching the line when no statement starts there.
`wire_path` is the control wires the run took to reach the stop, oldest first:
each `step` or `next` that stays in its frame adds the wires from the
statement it left to the one it reached, when the graph allows exactly one way
through the rest of the line it left. Any other move (`continue`, `finish`, a
reverse command, a step into or out of a call) starts the path again at its
stop, so the path never spans a stretch the debugger didn't see.
`active_wire_id` is the newest wire of the path, or `""` when it is empty. The
path keeps the newest 64 wires, and `limits.wire_path_truncated` says when it
dropped older ones.

Stop requests check source path, revision, and tier before removing the session.
A mismatched tier or source is refused; a stale request returns `conflict` and
keeps a newer live session. The bounded limits are 32 live sessions, 64
commands, 128 breakpoints, 32 watches, 32 call-stack frames, and 128 trace
entries. Build and debugger failures return structured Jet diagnostics and never
expose host-compiler output. Every tier runs under Jet's own native debugger,
which needs no external tool.

The overlay's `source` carries the stopped source around the active line:
`first_line` and up to 12 `lines` on each side, so the Debug view draws source,
stack, locals, watches and the console transcript from one answer without a
second request.

At a live stop the overlay also carries the machine panels the request didn't
fold. `registers` is the selected frame's registers, the console's
`registers`: each with its `name` and, when the frame holds it, its `value`
in hex, a small value in `decimal`, the local or symbol in its `label`, and
`changed` when the page saw the same frame at the previous stop with another
value; one the frame doesn't hold reads `"known":false`. A queued task that
hasn't run lists none. `disassembly` is the 16 instructions around the
frame's pc, the one holding it `"here":true`, each with its `address`,
`bytes`, `text`, `symbol`, `file` and `line`; an address with no code reads
`"valid":false`.

The answer's top-level `reads` answers the request's reads in order. A
disassembly read lists its `rows` like the overlay's `disassembly`. A memory
read the console refuses answers `"ok":false`, `refused` and the console's
`message`. Else it answers the `address`, the console's `heading`, the
`bytes` in hex and a `state` character for each byte (`.` read, `?`
unmapped, `#` redacted in a dump, `d` the debugger's own), the `pointers`:
offsets of aligned words that point at readable memory, the `labels` of
each 16-byte row, the `values` read `as` a number type, and a `note` when
the read stopped short. The page's Memory panel opens at a clicked local's
name, a clicked register or a typed WHERE. A click on an underlined pointer
word follows it, and Back returns. The page keeps at most 64 pages, dropped
when the program moves, and its folded panels in its local settings.

The page keeps every session it opened. Its session selector lists them,
each with its engine (`jet dev O0` for `native`, `compiled run replay` for
`native-recorded`, `compiled run dump` for `native-dump`), which the liveness
chip and the Debug view name too; Run in the Debug view opens one more
session, and stopping the shown session shows the newest one left. At a live
stop the page draws each local's value on the output pins of the stopped graph
that carry it, and on the data wires leaving them: a parameter never written,
a binding before the stop that is its name's only write, and a read on the
stop's line or, of a local written at most once, before it. A pin fed by an
earlier write of a name written again shows nothing. A pulse runs along the
`wire_path` wires and around the active node at a live stop only, and holds
still under reduced motion. A watch added from a node is kept with the node's
source span and the revision it was drawn on, and sent as `name@REVISION`.

## Profile

`POST /__jet_canvas/profile`, `POST /canvas/profile`, and `/panel/profile`
return `jet.canvas.profile`, the Profile view's timeline of one `.jettrace`.

| Field | Meaning |
|---|---|
| `schema_version` | Profile schema version, `1`. |
| `source_id` | The projected entry. |
| `revision` | Source revision from the graph document. |
| `trace` | Optional `.jettrace` path, relative to the entry's directory. Without it the server profiles the entry with `jet perf run` and keeps that one trace for later zooms; the next recording replaces it. |
| `from_ns`, `to_ns` | Optional window on the trace's clock; the whole trace by default. |
| `width` | Most marks a lane carries, 1 to 4096; 800 by default. |
| `instructions` | Optional function name or `FILE:LINE`, or `""` for the hottest function: the answer's `instructions` then holds the rows `jet perf view --instructions --json` gives (kind `jet.trace.instructions`), each instruction with its address, bytes, text, line and its samples and counter events. It is `null` when the request names none. |

```json
{"protocol":"jet.canvas.profile","schema_version":1,"ok":true,"source_id":"main.jet","revision":"sha256-...","trace":"/tmp/jet-canvas-profile-1/canvas.jettrace","trace_id":"...","window":{"from_ns":0,"to_ns":91000,"first_ns":0,"last_ns":91000,"width":800},"lanes":[{"name":"spans","reduced":false,"marks":[{"start_ns":0,"end_ns":91000,"count":1,"label":"run"}]},{"name":"zones","reduced":false,"marks":[]},{"name":"waits","reduced":false,"marks":[]},{"name":"io","reduced":false,"marks":[]}],"samples":12,"hot_lines":["..."],"instructions":null,"limits":{"hot_lines_truncated":false}}
```

The lanes are captured task spans (`spans`), log spans (`zones`), task waits
(`waits`) and file and network transfers (`io`), all on the trace's one clock.
The server reduces each lane to the window shown: past `width` events, one
mark covers the events that start in each `width`th of the window, with their
`count` and the label of the longest. A large trace therefore never ships
whole to the page; zooming asks again with a narrower window of the same
`trace`. `hot_lines` are the CPU samples' hottest source lines, at most 64.
A trace that is not a valid `.jettrace` is refused `trace`; a program that
does not build or run answers its own report as `diagnostic`. A trace that
keeps no instruction samples of what `instructions` names is refused
`instructions`, its message starting `Jet.PerfNoInstructions: ` and naming
functions the trace does keep.

## Preview

`POST /__jet_canvas/preview`, `POST /canvas/preview`, and `/panel/preview`
return `jet.canvas.preview`: the entry's named previews and playgrounds,
rendered as HTML.

An entry declares them as ordinary `core.ui` values, with no syntax of its
own: a top-level `previews` function with no parameters returns a
`ui.UIPreviewRegistry`, optionally fallible, built by `ui.previews` from
`ui.preview(name, body, viewport:)` and `ui.playground(name, body,
viewport:)` values. Each value keeps the place of its call. One run checks
the entry, calls `previews` once, so a fixture it builds is shared by every
variant, and renders every variant once, in registration order. Each body
works on what it captured; a variant that changes its own copy of a shared
value changes no other variant. `jet dev <file.jet> --preview` makes the same
run and prints it; with `--json` it prints one `jet.preview` document with
the fields below, less `source_id`, `runs`, `frames_revision` and `selected`,
plus `ok`.

```jet
use ui: core.ui

previews: fn() -> ui.UIPreviewRegistry ui.UIPreviewError! {
    orders: [String]{"tea", "cake"}
    ui.previews([ui.UIPreview]{
        ui.preview("Empty", fn() -> ui.UINode { ui.text("no orders yet") }),
        ui.preview("Full", fn() -> ui.UINode { ui.text("{orders.len()} orders") }, viewport: ui.phone()),
    })!
}
```

| Field | Meaning |
|---|---|
| `schema_version` | Preview schema version, `1`. |
| `source_id` | The projected entry. |
| `preview` | Optional name of the variant to select; the answer's `selected` is then its frame. |

```json
{"protocol":"jet.canvas.preview","schema_version":1,"source_id":"main.jet","revision":"sha256-...","runs":1,"frames_revision":"sha256-...","frames":[{"kind":"preview","name":"Empty","device":"desktop","width":1280,"height":800,"scale":1,"line":5,"column":9,"html":"<p>no orders yet</p>"}],"selected":null,"console":{"revision":"sha256-...","stdout":"","stderr":""},"problems":null}
```

The server runs the previews again only when the entry's text changed since
its last run; selecting another variant of the same revision runs nothing
again. `revision` is the entry's revision now. `frames` are the frames of the
last run that rendered, and `frames_revision` its revision (`null` before
one). `console` is the last run's own output and `problems` what kept it from
rendering (`null` when it rendered), each naming the revision that ran: a
malformed preview answers its errors there while the last good frames stay
served. `problems.code` is the first error's code and `problems.report` the
report `jet check` prints. A request in another `schema_version` is refused
`schema`; another `source_id`, or a `preview` no frame of the last good run
names, is refused `not_found`, with HTTP 409.

## Edit transactions

`POST /__jet_canvas/transaction`, `POST /canvas/transaction`, and
`/panel/transaction` apply a source edit. Required fields are `schema_version`,
`op`, and `revision`; `source_id` selects a project-relative source file when
present. A stale revision fails before any write.

The `jet.canvas.edit` operation set is:

| `op` | Extra fields and effect |
|---|---|
| `noop` | Reprojects without changing source. |
| `rename_binding` | `from`, `to`; renames a binding through source edits. |
| `rename_function` | Renames a function and project references where selected by the client. |
| `create_function` | Creates a function through the checked source transaction. Use the current `name: fn(params) -> Type { ... }` form. |
| `edit_function_signature` | Replaces a function signature after formatting and front-end checks. |
| `edit_inline_expr` | `inline_expr_id`, `new_expr`; replaces an inline expression after validation. |
| `promote_to_binding` | `inline_expr_id`, `name`; inserts an ordinary binding and replaces the inline expression. |
| `insert_visible_conversion` | `inline_expr_id`, `callee`; wraps an expression in an ordinary checked call. |
| `break_link` | `wire_id`; replaces the source expression behind a wire with `#Todo`. |
| `move_link` | `wire_id`, `replacement`; rewrites the source expression to another visible name or path. |
| `reorder_statements` | Graph and statement spans plus optional `position` (`before`/`after`); moves one statement in the same checked block. Cross-block moves are refused. |
| `preview_reorder_statements` | Same fields; returns the checked, formatted reorder diff without writing. |
| `add_pattern_arm` | Graph/node spans and `pattern`; appends a checked pattern arm. |
| `edit_pattern_arm` | Graph and pattern spans plus `pattern`; replaces an arm pattern, then formats and checks. |
| `remove_pattern_arm` | Graph and pattern spans; removes an arm, but not the last remaining arm. |
| `toggle_switch_state` | Graph/node spans; removes an existing `#Off`/`#Off(.Release)` marker or adds `#Off` to a checked statement. |
| `append_multi_input` | Node spans and optional `element`; appends a list-literal element. |
| `remove_multi_input_element` | Node and element spans; removes one element and its adjacent separator. |
| `insert_call` | `graph_id`, `callee`, `args`, optional binding and pin/wire fields; inserts an ordinary Jet call. |
| `replace_source` | `source`; replaces the file with exact prior/future Jet source after formatting and validation. |
| `replace_source` with `source_edit:"exec_convergence"` | Resolves a checked incoming convergence using `extract`, `helper`, or `duplicate`, then writes only the complete validated candidate. |
| `insert_branch` | Optional graph and exec-pin fields; inserts an ordinary checked `if true { ... } else { ... }` skeleton at the saved target. |
| `insert_switch` | Optional graph and exec-pin fields; inserts an ordinary checked `if 0 == { ... }` dispatch skeleton. |
| `insert_loop` | Optional graph and exec-pin fields; inserts an ordinary `loop { break }` skeleton. |
| `insert_fallible_rail` | Optional graph and exec-pin fields; inserts a fallible-result binding and `?` propagation; non-fallible contexts are rejected. |
| `create_comment_region` | Graph, source span, title, color, alpha, and bounds; inserts a `// canvas:comment` source hint. |
| `edit_comment_region` | Region ID and optional title, color, alpha, and bounds; rewrites one comment hint. |
| `move_comment_region` | Region ID and bounds; geometry alias of `edit_comment_region`. |
| `resize_comment_region` | Region ID and bounds; geometry alias of `edit_comment_region`. |
| `delete_comment_region` | Region ID; removes one comment hint while leaving program source intact. |
| `create_collapsed_region` | Graph, source span, and title; inserts a `// canvas:collapse` view hint. |
| `expand_collapsed_region` | Region ID; removes one collapse hint without changing program semantics. |
| `extract_collapsed_region` | Region ID and `function`; moves the region's statements into an ordinary helper and replaces them with a call. |
| `preview_extract_inline_expr` | `inline_expr_id`, `function`, `ret_type`; returns an exact extraction diff without writing. |
| `extract_inline_expr` | Same fields; inserts an ordinary helper function and replaces the expression with a call. |
| `inline_helper_call` | `inline_expr_id` or `start`/`end`; replaces a direct call of a one-expression helper with that expression. |
| `create_trait_impl` | `type_name`, `trait_name`; appends an ordinary `impl Type.Trait { ... }` with checked stubs. Traits with associated-type choices are refused. |
| `preview_canvas_action` | Action ID, graph, callee, and arguments; checks an action candidate and returns a source diff without writing. |

The server ignores unknown request fields in v1. Unknown operations return a
`jet.canvas.edit` response with `kind:"unsupported"`. Semantic failures return
the rendered Jet diagnostic and a structured `diagnostics` array. Successful and
failure envelopes include the source revision; a successful response also
returns the committed `source_text` used by local undo/redo.

A pin-drag insertion remains source truth. `wire_expr` becomes a call argument
or `wire_inline_expr_id` replaces an input expression in the same transaction.
The returned graph projects the real wire from source; Canvas never stores a
semantic edge in a graph asset. Control-wire endpoint dragging first sends
`preview_reorder_statements` with the source spans of the connected statements
and shows the diff; Apply sends the same request as `reorder_statements`.

Successful and failure shapes are:

```json
{"protocol":"jet.canvas.edit","schema_version":1,"changed":true,"revision":"sha256-...","source_text":"square: fn(n: Int) -> Int { n * n }\n"}
```

```json
{"protocol":"jet.canvas.edit","schema_version":1,"ok":false,"kind":"conflict","message":"source changed since this Canvas graph was drawn"}
```

Every successful write runs through the Jet formatter, rechecks through the
front end, and reprojects from source. The final publish compares and publishes
against the request's source snapshot. If source changes after validation, the
transaction returns `kind:"conflict"` without replacing it. Failed saves create
no undo entry. A matching checkpointed semantic-op receipt may describe the
operation, but Canvas trusts only the receipt whose file path and source revision
match; a hand edit never inherits an older receipt.

## Query and action catalog

`POST /__jet_canvas/query`, `POST /canvas/query`, and `/panel/query` are
read-only. They use shared semindex facts for definitions, references, rename
ranges, and impact analysis. `source_id` selects a file; `revision` must match
that file. Cross-file queries snapshot the projected files and reject a changed
project before returning mixed-source results.

| `op` | Effect |
|---|---|
| `find` | Finds matching nodes, definitions, references, and source text in the selected file. |
| `project_search` | Searches matching nodes, definitions, references, and source text across projected files. |
| `references` | Returns project-wide definition/reference sites and impact facts. |
| `source_to_graph` | Maps a source byte range to matching nodes and inline expressions. |
| `preview_rename` | Returns a single-file diff or, with a current `project_revision`, a per-file atomic rename diff. |
| `actions` / `palette_entries` | Returns source-backed `project_functions` metadata and one ranked Canvas action list. |
| `core_catalog` / `corelib_catalog` | Returns read-only `core.*` modules and members: the names from the Core export registry, each with the signature, parameters, result, purity and availability its Core declaration gives, for the Core modules the checked file imports. A member of a module the file does not import reports `needs_import`. |

Project query results include `result_limit` and `truncated`; the server keeps
at most 200 result sites and the client discloses when a search must narrow.
A project rename preview returns `diff.files` with each path, before revision,
after revision, and changed flag. Applying that diff uses the exact touched-file
envelope.

The Canvas Library is a read-only view over `actions`. It groups checked
`canvas.core_catalog` and ordinary `canvas.action` entries by `module_path`,
shows signatures, documentation source, typed pins, and availability reasons,
and uses `insert_call` for source edits. Core entries marked `available:true`
carry `insert_callee`, `insert_op:"insert_call"`, source-edit authority, and
`writes:"source_transaction_only"`. The client uses `insert_callee` rather than
deriving a spelling from a display title or ordinary `callee` field. Staged
`needs_canvas_defaults` and `method_only` rows remain local until a compatible
wire runs the checked transaction; a `method_only` row carries its typed
`receiver_type` and never receives an invented `Value` receiver.

An action descriptor and preview look like:

```json
{"protocol":"jet.canvas.query","schema_version":1,"ok":true,"op":"actions","revision":"sha256-...","results":[],"impact":null,"diff":null,"actions_schema_version":1,"project_functions":[{"name":"square","signature":"square: fn(n: Int) -> Int","callee":"square","insert_callee":"square","module_path":"main.jet","pure":true,"ret":"Int","pins":[{"name":"n","direction":"input","type":"Int"}],"default_args":["1"],"available":true,"insert_op":"insert_call"}],"actions":[{"action_id":"canvas.action:main.jet:square","kind":"canvas.action","title":"square","callee":"square","insert_callee":"square","engine":"checked+jit","authority":["canvas.source_edit:package"],"package_id":"app","version":"0.1.0","touched_files":["main.jet"],"writes":"source_transaction_only"}]}
```

```json
{"schema_version":1,"op":"preview_canvas_action","revision":"sha256-...","graph_id":"fn:main.jet.run@0-3","action_id":"canvas.action:main.jet:square","callee":"square","args":["1"]}
```

The preview server checks that `callee` exactly matches the descriptor encoded by
`action_id`. A successful preview reports `jet.canvas.action`, uses the
`checked+jit` engine, and writes only through a `source_transaction_only`
path:

```json
{"protocol":"jet.canvas.action","schema_version":1,"ok":true,"changed":true,"engine":"checked+jit","execution":"preview","writes":"source_transaction_only","authority":["canvas.source_edit:package"],"audit":{"package_id":"app","version":"0.1.0","hash":"sha256-...","touched_files":["main.jet"],"diagnostics":[]},"diff":"--- main.jet\n+++ main.jet\n@@ -2,0 +3,1 @@\n+    square(1)\n"}
```

A Canvas action never gets a private runtime, compiler, or graph asset store. An
`external adapter` is an opt-in native/tool bridge that must request additional
authority before tool, file, network, cache, or unsafe access.

## Command authority and receipts

The command endpoint is `POST /__jet_canvas/command`, `POST /canvas/command`,
or `/panel/command`. It accepts only whitelisted Canvas command actions:
`run`, `check`, `test`, `build`, and `service.start`. Requests may include
`source_id`; the checked revision, diagnostics, and receipt then refer to that
selected project file. `run` passes selected `output` and `target` values as
exact CLI arguments. `test`, `build`, and `service.start` require
`confirmed:true`; `service.start` runs the real `jet services up` supervisor
path. The endpoint does not accept arbitrary argv, and a long-running `dev`
command is not advertised as a Canvas action.

```json
{"schema_version":1,"action_id":"canvas.command:check","revision":"sha256-...","source_text":"run: fn() -> Int {\n    missing\n}\n"}
```

A receipt records the checked command and its result:

```json
{"protocol":"jet.canvas.command_receipt","schema_version":1,"ok":true,"action_id":"canvas.command:check","title":"Check project","revision":"sha256-...","checked_revision":"sha256-...","command":["jet","check","main.jet"],"writes":"none","success":false,"exit_code":1,"elapsed_ms":42,"stdout":"","stderr":"Error: Jet.UnknownName: ...","diagnostics":[{"code":"E0107","severity":"error","what":"nothing named `missing` exists here","why":"only names that have been defined can be used","fix":"define `missing` before this line","message":"nothing named `missing` exists here","rendered":"Error: Jet.UnknownName: ...\n Why: ...\n Fix: ...\n","source_span":{"start":15,"end":22,"line":2,"column":5},"source_path":"/repo/main.jet"}]}
```

For Check, `source_text` is optional. When present, Canvas checks the open
buffer through the same front end without writing it to disk. The
`checked_revision` tags diagnostics so later checks and projections clear stale
rows and bubbles. Execution receipts are `missing` until an approved command
runs for the exact source revision. A future external adapter requests extra
authority before any tool, file, network, cache, or unsafe access.

## Function and callback views

Every function graph carries source-backed metadata. The signature spelling in
metadata follows current Jet syntax:

```json
{"function":{"name":"on_start","signature":"on_start: fn(limit: Int{<default@31-32>}) -> Int","visibility":"public","docs":"Starts the scene.","pure":false,"unsafe":false,"returns":"Int","params":[{"name":"limit","type":"Int","default":true,"default_source":"1"}],"meta":{"category":"Movement","tunable":true},"edit_affordances":["rename_function","edit_function_signature","create_function","source_jump"]}}
```

`#Meta(category: "...", tunable)` projects source-backed `meta` facts on
annotated function and binding nodes. Unannotated items use `meta: null`. The
field is read-only in the graph; edits go through source transactions.

`facts.enum_variants` supplies unit-variant choices such as
`{"name":"Fast","source":"Mode.Fast"}`. Details uses these records for enum
fields and same-type binding facts for reference fields. Scalar, enum, and
reference controls submit `edit_inline_expr` or `edit_function_signature`, so
revision checks, semantic validation, formatting, source spans, undo, and reload
remain one path.

Function edits are ordinary source transactions:

```json
[
  {"schema_version":1,"op":"edit_function_signature","revision":"sha256-...","graph_id":"fn:main.jet.on_start@25-33","signature":"on_start: fn(limit: Int{1}) -> Int"},
  {"schema_version":1,"op":"rename_function","revision":"sha256-...","from":"on_start","to":"on_begin"},
  {"schema_version":1,"op":"create_function","revision":"sha256-...","name":"helper","params":"value: Int","ret_type":"Int"}
]
```

Event views remain views over ordinary callback-shaped functions under the
callback boundary. A function such as `on_start` can project:

```json
{"event_views":[{"kind":"callback_event","title":"start","function":"on_start","semantics":"ordinary_jet_function","dispatch":"framework_callback","pending_first_class_events":"#286"}]}
```

The callback view does not create an event sidecar or alter saved Jet text.

## Doc comments

The `///` doc comment above a declaration travels with its view. A function
graph carries it as `function.docs`. The declaration node of each type and
trait view in `declarations` carries it as `meta.docs`, next to
`meta.pin_type`, the type name a pin of that type shows:

```json
{"view_id":"type:main.jet:Point","kind":"type","title":"struct Point","decl_node":"type:main.jet:Point:decl","nodes":[{"node_id":"type:main.jet:Point:decl","title":"struct Point","meta":{"form":"Struct","declaration_span":{"start":26,"end":58},"pin_type":"Point","docs":"A point on the plane.","trait_methods":[]}}]}
```

The page shows these as tooltips. Hovering a call node shows the callee's
docs. Hovering a pin shows its name, its type and the docs of that type,
when the source declares the type. In Details, a pin whose type is declared
in the source links to that declaration. The text is read-only here; edits
to a doc comment are source edits.

## Source control

`GET /__jet_canvas/source-control`, `GET /canvas/source-control`, and
`/panel/source-control` return `jet.canvas.source_control`. Git text is the
source-control truth. The response reports project dirty state, recent entry-file
history, and per-file status/diff for the package/workspace source set. Canvas
never creates a graph lock, checkout state, or binary asset source of truth.

```json
{"protocol":"jet.canvas.source_control","schema_version":1,"ok":true,"revision":"sha256-...","project_revision":"sha256-...","project_root":"/repo","available":true,"dirty":true,"dirty_files":2,"status":"M packages/app/main.jet\n?? packages/app/helper.jet","diff":"","history":["abc123 initial"],"files":[{"path":"packages/app/main.jet","revision":"sha256-...","kind":"source","available":true,"dirty":true,"status":"M packages/app/main.jet","diff":"diff --git ...","semantic_ops":[{"kind":"rename","from":"report","to":"summarize"}]}]}
```

## Review Lens M3

The Review lens reads this response with the **text diff first**. Git already
defines file and hunk additions and deletions, so Canvas does not need a custom
binary-asset diff model. A current added or modified hunk may link to a source
span and graph node when the current graph exposes an overlapping span. When
`semantic_ops` contains a checkpoint-matching receipt, Review shows the recorded
operation and targets; it does not infer a rename from similar text.

Deleted text is marked deleted because it has no current source span. Other
changes without a matching node remain text-only. These labels keep source truth
visible without fabricating graph history. Refresh reads source-control and the
current graph again. Review actions do not write Jet source or Git state.

A semantic receipt is metadata about a source transaction. `semantic sidecars`
are not semantic truth or a replacement for source text; stale or missing
receipts leave the text diff unchanged.

## Proof

`GET /__jet_canvas/proof`, `GET /canvas/proof`, and `/panel/proof` report what is
known for the selected source revision: front-end check state, Git text state,
debug persistence, and whether a command-authority receipt exists. Optional
`source_id` selects a project-relative source. Proof never manufactures
build/run evidence.

Until a real Canvas command runs for the exact source revision,
`command_receipts.state` and `proof.state` are `missing`. After a whitelisted
command returns, the proof rail embeds the receipt and marks that revision
current.

```json
{"protocol":"jet.canvas.proof","schema_version":1,"ok":true,"source_id":"helper.jet","source_path":"/repo/helper.jet","revision":"sha256-...","check":{"state":"ok","diagnostics_count":0,"message":"front end check passed"},"source_control":{"truth":"git-text","available":true,"dirty":false,"status":""},"debug":{"state":"local-only","persistence":"local-source-span"},"command_receipts":{"state":"missing","reason":"no Canvas command authority receipt has run for this source revision"},"proof":{"state":"missing","stale":true,"reasons":["no check/build/run receipt for this source revision"]}}
```
