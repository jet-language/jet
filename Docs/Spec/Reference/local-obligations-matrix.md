# Local obligations: finite availability matrix

Companion reference to [semantic-index.md](semantic-index.md).

Checked local obligations (`schema: "jet.local-obligations/v1"`, `schema_version: 1`)
expose bounded, immutable snapshots captured directly from the semantic checker's
existing ownership, view, and reachability pass. They are published through:

- `jet inspect semindex --json` under `semindex.local_obligations`,
- the compiler facade `CompilerSemanticIndex.local_obligations` (`jet inspect compiler check`), and
- the LSP `jet.reasoning/v1` command response under `local_obligations`.

Every published record carries `method: "static_derivation"` and
`limits.runtime_execution: "not_observed"`.

## Guarantees and non-goals

- **No raw runtime values.** Local obligations report static checker facts only;
  they never evaluate, capture, or export runtime values.
- **No conflation of module/name liveness with statement-point liveness.** Each
  point identifies one source (`source_id`, `sha256`), one binding definition
  (`definition_id`, `name`, `definition_span`, `mutable`), and one exact statement
  edge (`byte`, `edge: "before" | "after"`, `line`, `column`).
- **Explicit coverage and freshness.** Checked empty sets (for example
  `read_views: {"coverage": "checked", "active": []}`) are always distinct from
  `unavailable`, `unsupported`, `invalid`, `stale`, and `truncated`. Absent
  local-flow records are never presented as proof that no obligation exists.
- **Clean-check publication gate.** Editor and LSP consumers publish `"current"`
  facts only from a clean check whose source SHA-256 matches the open buffer.
  Invalid editor input or post-check edits yield either `"stale"` over the last
  clean-checked snapshot or `"unavailable"`, never recovered partial checker state
  presented as fresh.

## Report coverage

A report's `freshness` and `coverage` say what its `points` stand for:

| `freshness` | `coverage` | `reason` | Meaning |
|---|---|---|---|
| `current` | `checked` | — | Clean check of the current text. `points: []` here means the checker captured no local statement edge, not that no obligation exists. |
| `current` | `truncated` | — | Clean check, but a function reached the per-function point limit (256); its points carry `limits.truncated: true` and later edges are missing. |
| `stale` | `stale` | `source_edited_since_last_clean_check` | The buffer changed after the last clean check; the points are that check's. |
| `stale` | `stale` | `invalid_input_retained_last_clean_check` | The current text fails its check; the points are the last clean check's. |
| `unavailable` | `invalid` | `invalid_input_no_clean_check` | The current text fails its check and no clean check came before it; no points. |
| `unavailable` | `unavailable` | `unchecked`, `outline`, `clean_check_required` | No checked bodies back this index; no points. |

`jet inspect semindex` publishes only a clean check: input that fails its
check exits with its diagnostics and no `semindex` member. Within a point, a
plane whose `coverage` is `unsupported` or `unavailable` is not established by
the checker there; it is not an empty fact.

## Finite 12-plane availability matrix

Every local-obligation plane belongs to one finite status category:

- `public_now` — already available as a public semantic-index fact and projected
  per selected statement point with `coverage: "checked"`.
- `checker_established` — already established by `JetSema`'s existing ownership
  and statement-checking pass (`SemaOwnershipState`, `SemaScopeTable`) and
  projected read-only where established.
- `unsupported` — not projected at local statement points; explicitly marked
  `coverage: "unsupported"` or `coverage: "unavailable"`.
- `non_applicable` — outside statement-point local-flow scope (for example item-level
  typestate graphs or task-crossing proofs).

| Plane | Status | Default coverage | Source / Boundary |
|---|---|---|---|
| `binding` | `public_now` | `checked` | Binding definition identity, declaration span, parameter flag, and mutable (`^`) vs immutable declaration. |
| `type_and_narrowing` | `public_now` | `checked` | Checked binding type from `SemaScopeTable`; branch narrowing beyond the binding type is not synthesized here. |
| `initialization` | `checker_established` | `checked` | `initialized`, `partly_initialized`, or `uninitialized` from `SemaOwnershipState.uninit`. |
| `frozen` | `checker_established` | `checked` | `mutable`, `immutable`, or `frozen` from `SemaOwnershipState.declarations`. |
| `sendability` | `unsupported` | `unsupported` | Crossing sendability proofs apply at task/actor boundaries (`Crossings`), not arbitrary statement points. |
| `origin` | `unsupported` | `unavailable` | Origin tracking applies only to `#Track` bindings and is not established for ordinary locals. |
| `ownership` | `checker_established` | `checked` | `available`, `moved`, `partly_moved` (with `moved_fields`), or `deferred_move` from `SemaOwnershipState.moved`. |
| `read_views` | `checker_established` | `checked` | Active and invalidated views/loans naming owner, carrier, access, and `lexical` (`true` for scope-bound/Fixed backing borrows, `false` for NLL last-use views). |
| `reachability` | `checker_established` | `checked` | `reachable` vs `unreachable` statement edge from the existing statement checker pass. |
| `typestate` | `unsupported` | `unsupported` | Finite state-graph transitions are published at item level in `state_graphs`, not per-local statement points. |
| `comptime_constraints` | `unsupported` | `unsupported` | Compile-time value constraints are not projected as local-flow point obligations. |
| `cleanup` | `checker_established` | `unsupported` | `checked` with `obligations` where single-use or `#Defer { close(…) }` cleanup applies; `unsupported` / non-applicable otherwise. |

Each checked record also publishes `facts.access` (`coverage: "checked"`,
`required`, `available`) to distinguish a mutable binding (`^name`) from whether
writable access is actually available at that statement edge (for example blocked
while frozen, moved, or borrowed by an active view).
