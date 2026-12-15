# `#Secret` taint sinks on implicit formatting: design review (2026-12-14)

Card G6 #6557 (id `c017cddb`, parent #6552 web-framework parity), "Web build:
Secrets can never reach browser code, responses, or logs (D-SECRETEDGE1)",
P1, phase planning, tags `web-framework-parity, adversarial-review-required,
owner-paused`. This is a pre-build design review of criterion c6 only
(added 2026-12-14). It is **not** the c1 audit: c1 requires attacking every
claimed strength of D-SECRETEDGE1, and this review leaves the response and
browser-partition strengths unprobed (A5, K9, K10). Its subject is c6:

> Compile-time `#Secret` taint sinks on implicit formatting: derived `Debug`,
> `assert` operand capture, panic payloads, and replay capture reject
> unredacted `#Secret` values at compile time (`Jet.SecretExposure` /
> `E0721`–`E0722`), with a padding-safe equality/hashing regression test for
> `BuildTypes.jet`.

Evidence base, stated so it can be weighed:

- Source read in the review worktree at dev `743ace5c7a0` ("dev: Batch-21 …").
- Probes ran with the installed compiler `jet a0.0.47 (b818104241,
  2026-12-06, alpha)`, which is **not** a build of `743ace5c7a0`. Probes p1
  and p2 were then re-run on a dev Batch-21 build (`jet@a0.0.47#c2e7ddaf…`)
  and gave the same output; the other probes ran on a0.0.47 only. Each
  a0.0.47-only probe result is a fact about that compiler, and the source
  reading is a fact about HEAD. Where they agree, the finding is strong.
  Re-run the probes on the batch compiler before closing anything (scratch
  probe files, not committed).
- Tower was read only (`tower.mjs` card and ballot reads). Peer sources: the
  React taint page and the `secrecy` crate docs were fetched this session;
  the other peer citations are standard published references, cited but not
  re-fetched.
- Ratified terms this review honors: D-SECRETEDGE1 = A (ratified
  2026-09-28, `ballotMode: short`, `shortAuthorizedBy: null`). Option A:
  "the `Secret` policy gains Browser/Response/Log sinks; `#Scrub(Secret)`
  releases deliberately and the release is listed for review".

---

## 0. Scope and authority conflicts (read first)

| # | Conflict | Authority that wins | Consequence |
|---|---|---|---|
| A1 | The card is `owner-paused`. The 2026-11-14 owner order removed paused cards from the goals (the card was G9 and is now G6). | (1) owner's latest instruction | **No implementation starts until the owner unpauses.** This review may land; the worker briefs in §8 stay parked. |
| A2 | c6 names `Jet.SecretExposure`, which is not registered anywhere (repo grep: zero hits), and E0722. In `Compiler/Prelude/Diagnostics.jet` 8469-8490, E0722 is `CredentialValueDenied`, which is Credential-only. | I4 ("never reuse a code for a new meaning") | As worded, c6 cannot be satisfied without breaking I4. E0721 `TaggedValueDenied` (8444-8467: "A tagged value reaches a destination denied by that tag declaration") has exactly the needed meaning. The owner must reword c6 (ballot B2). Workers must not narrow or reword it themselves. |
| A3 | c6 says "replay capture … at compile time". Replay records host inputs at run time, before any user code tags them (§3, claim K5). | (3) spec / code reality | That sub-claim fails as stated. It is redesigned as an artifact policy (R5). The defect and its policy ballot are carded once, by the replay-bundle review (`2026-12-14-replay-bundle-review.md`, G5 and B8); this review cites that card and does not card the defect again. |
| A4 | The D-SECRETEDGE1 ballot's sample `#Secret api_key: String` is not valid Jet. Probe p9 gives `Jet.UnknownAppliedRule`: `Secret` sites are `[.TypeUse, .Expression]` (`Compiler/Prelude/Markers.jet` 986-995), so the valid form is `api_key: #Secret String`. Its technical text also cites `Taint.rs`, which is now `Taint.jet`. | (3) registry | The docs, examples and the eventual web golden use the registered form. No new syntax is proposed anywhere in this review. |
| A5 | c1's proof is `git ls-files "Docs/Audits/*secretedge1*"`, and c1's text requires attacking *every* claimed strength of D-SECRETEDGE1. The proposal's headline strengths are responses and the browser partition (`Docs/Proposals/memory-model-foundations-2026-09-27.md` L417, "never reach the browser partition or a response body"), and this review marks both out of c6 and unprobed (K9, K10). | c1 text | This audit covers c6 only and **does not meet c1**. It is therefore deliberately not named `*secretedge1*`: that name would let c1's `git ls-files` proof pass on a file that does not meet c1's text. The c1 audit is a separate file that probes and attacks K9 and K10, and only it takes a `secretedge1` name. |
| A6 | c2 filters `--filter Web/SecretEdge` (golden) and `--filter Web/secret_edge` (ui) match nothing at HEAD: there is no `Examples/Web/` and no `Tests/UI/Web/secret_edge*`. | c2 text | These are the c2 build's own outputs. The folder names must pass `Tests/Guards/AcronymPathCase` and `Tests/Guards/example_names.jet`. |
| A7 | D-SECRETEDGE1 was ratified in short mode with `shortAuthorizedBy: null`. | (2) ratified decision | It is treated as binding. The null authorizer is noted so the owner can confirm in B1 that adding `!Log` to `Secret` is covered. |

---

## 1. Grounded current state

### 1.1 Two planes exist; only one sees struct containment

The sema taint plane lives in `Compiler/JetSema/Source/Sema/Taint.jet`
(4110 lines).

**The deny plane (E0721/E0722).**

- `sema_taint_type_tags` (511-531) gives the tags a type carries. It
  recurses through Tagged, List, Option, Shared, FixedList, the Map value,
  the Result **ok** payload and Tuple fields. It returns `[]` for `.Named`,
  `.Union`, `.Case` and for the Result **error** payload.
- Destinations:
  - `sema_taint_call_destinations` (1361-1376) maps the bare calls `print`
    and `eprint` to `Log`. A user or Core callable gets `Log` when its row
    names `Log`/`IO` or it serializes (`sema_taint_leaks_credential`
    544-551, `sema_taint_serializes` 556-562).
  - There is no destination for `debug`, `panic`, `assert`, `assert_eq`, or
    for the implicit call of a `Display`/`Debug` impl.
- The check happens at call sites in `sema_taint_check_expr` (3156-3208).
  E0722 fires for Credential at a Log sink, E0721 for everything else.

**The fixed-timing plane (E0737/E0738/E0739).**

- `Secret` is always `.Fixed` (`sema_taint_fixed_tags` 1865).
- This plane does see struct containment (`sema_taint_struct_fixed`, about
  2613). Probe p11: a struct with a Secret field used as a map key gives
  `Jet.FixedTimingSteer … decides an index`.

**The marker policies (`Compiler/Prelude/Markers.jet`).**

- `Secret`, 986-995: `#FX(!DB, !Exec, !Net)` with `timing: .Fixed`. It has
  **no `!Log`**, although D-SECRETEDGE1=A ratified a Log sink.
- `Credential`, 997-1005: `#FX(!DB, !Exec, !Net, !Log)`.
- `Redact`, 515-521 (field marker): "hides its value from the auto-derived
  `Debug` form".

### 1.2 Rendering is type-directed and redacts only `#Redact`, only under Debug

`Compiler/JetIR/Source/BuildTypes.jet` (6693 lines):

- `IRRender` is Display / Show / Debug / Print (2325-2330).
- `ir_render_record` (5202-5239) writes `[redacted]` only when
  `mode == .Debug && member.redact` (5228-5231).
- `IRMember.redact` comes from `TField.redact`, which is
  `field.redact` (`#Redact`) only:
  - `Compiler/JetSema/Source/Sema/Registration/Checked.jet` 2258;
  - variant fields are hard-coded `redact: false` at 2273;
  - IR picks it up in `BuildTypes.jet` 2993 and `BuildRows.jet` 120.
- Assert lowering is in `Compiler/JetIR/Source/BuildAssert.jet`:
  - the power-assert diagram renders every capture with `IRRender.Debug`
    (`ir_assert_build_diagram` 428-477, render at 454 and 464);
  - the `assert_eq` structural diff walks members in `ir_diff_members`
    (671-681) **without consulting `member.redact`**, and renders leaves
    Debug (624, 631, 647, 662) or hands Strings whole to
    `jet_rt_assert_diff_text` (689-691).

### 1.3 Probe matrix (a0.0.47; p1 and p2 also reproduced on a dev Batch-21 build)

| Probe | Program shape | Result | Reading |
|---|---|---|---|
| p1 | `Account{id, token: #Secret String, #Redact pin: Int}`; `print(a)`, `"{a}"`, `"{a:Debug}"` | `token: s3cr3t-token, pin: 9999` under Print; `token: "s3cr3t-token", pin: [redacted]` under Debug. **Same output on O0, O1 and O2.** | Secret leaks in every mode; `#Redact` leaks under Print. Consistent across tiers (I9 holds; the leak is uniform). Web not run. |
| p2 | `k: #Secret String`; `print(k)`, `"key={k}"` | plaintext, exit 0 | Secret does not deny Log today. |
| p3 | `panic("bad key {k}")` | `Stop: Jet.Panic: panic: bad key s3cr3t-panic`, exit 70 | Panic payload leaks. |
| p4 | `assert(a.id == 2 && a.token.len() > 0)` | the diagram prints `Account { id: 1, token: "s3cr3t-assert" }` | Assert capture leaks; no E0737 for branching on a Secret-derived length (consistent with constant-time.md 19-20, "length is public"). |
| p5 | `assert_eq` on a struct with a `#Redact` password and a `#Secret` token | the summary redacts the password, but the diff prints `password (at char 8): expected "hunter2-right", got "hunter2-left"` and the token | **A defect in an existing feature:** `#Redact` is bypassed by the diff. |
| p6 | `keys: [#Secret String]`, `maybe: (#Secret String)?` under `#Codable` | `Jet.NotSerializable` | Fails closed, but it is friction (§5, false positives). |
| p7 / p7b | `print(s.cookie)` (Credential) / `print(s)`, `"{s:Debug}"` on a struct holding a `#Credential` field | E0722 / **plaintext `cookie-cred`, exit 0** | The struct-containment hole already defeats Credential's ratified `!Log`. |
| p8 | `debug(k)`, `eprint("e={k}")`, `print(k.len())`, `log.info("l={k}")` | `debug` and `eprint` leak; the length prints; `log.info` is rejected only by `Jet.FixedTimingSteer` (the log internals branch) | `log.*` is stopped by accident, not by design. |
| p9 | ballot spelling `#Secret api_key: String` | `Jet.UnknownAppliedRule` | A4. |
| p10 | nested `#Codable` `Wrapper{Account{api_key: #Secret String}}` → JSON | `{"account":{"email":"a@b"},"note":"x"}` | The JSON wire drops the secret (`CodecTraits.jet` `sema_field_wire_secret` 70-75). |
| p11 | a struct with a Secret field as a map key | E0737 | The fixed plane sees containment. |
| p12 | a secret returned through an untagged `-> String`, wrapped by interpolation, read out of a struct, put in a list | all print (Secret has no `!Log`) | Baseline for p13. |
| p13 | user tag `#FX(!Log) Hush`; return through an untagged `-> String`; struct literal built from a tagged local; `k.len()` | **all E0721** | The deny plane follows value flow through calls, returns, struct literals and derived lengths. The engine is sound for flow that starts at a tagged value. |
| p14 | user `Hush` tag on a **field type**; struct made from a literal; `print(h)`, `"{h:Debug}"`, `assert(h.id == 2)` | only `print(h.token)` is E0721; `print(h)`, Debug and the assert diagram all print `lit-hush` | **Root defect:** a declared-type tag on a member does not reach any rendering of the whole value. |
| p15 | `jet run --record r1` of `env.get("PROBE_TOKEN")` | artifact mode 0600 with `"capture":{"mode":"safe","roots":["Time"]}`; `strings` found no plaintext token | On a0.0.47, `env.get` reads the startup snapshot, not the `REPLAY_ENV` leaf. **Not proven to leak**; see K5. |
| p16 | `Hush`: `debug(k)`, `eprint`, `assert(…, "bad {k}")`, `assert_eq(k, "x")`, `panic("bad key {k}")` | **only `eprint` is E0721** | `debug`, assert messages, `assert_eq` operands and panic payloads are not sinks for any Log-denying tag. |
| p17 | `Hush` field with a custom `impl Display { "vault:{self.token}" }` / `impl Debug` | `vault:hush-impl`, `dbg:hush-impl`, exit 0 | A custom render impl launders a Log-denied value; the implicit hook call is not a sema call site. |

**Net:** the c6 gap is not specific to Secret. Every tag that denies `Log`
(Credential today, and any package tag) is defeated by three things:

1. whole-value rendering of a struct or variant with a tagged member
   (p7b, p14);
2. the bare builtins `debug`, `panic`, `assert` and `assert_eq` (p16);
3. custom `Display`/`Debug` impls (p17).

These are soundness defects of a shipped, ratified feature. Card them now,
whatever c6's fate (§7).

### 1.4 Existing strengths to credit (do not rebuild)

- Crash dumps redact and zero `#Secret` locals with owner-only 0600 files
  (`Tests/Cases/Debug/crash_dump_opens_typed.case`).
- The native `Secret` handle registry is wiped at process end and fatal
  signal (`Compiler/JetRuntime/Source/Secret.jet` 1-78; `Alloc.jet` 4611;
  `Fault.jet` 169-171; `Main.jet` 362-363), with one volatile wipe,
  `rt_wipe_bytes` (Secret.jet 9-19).
- Log field redaction exists: `jet_rt_record_get_log_field_redacted`
  (`RouteALog.jet` 940), with a parity fixture in
  `Tests/Cases/Log/RedactionViewsAndTelemetryParity.fixture/run.jet`.
- `jet prove --capture-sensitive` requires typed TTY consent and refuses
  non-interactive runs (E3627). It also refuses a Secret-reading target that
  makes HTTP requests (`Compiler/JetCLI/Source/CLI/ProveReplay.jet`
  1534-1543, 1490).
- Deliberate release is reviewable: `jet inspect gates` has a `taint_scrub`
  gate kind (`InspectGates.jet` 263), and the prove report lists each
  `#Scrub` (`ProveReport.jet` 880-881).
- The constant-time plane carries an IR lint (`ir_lint_timing`,
  `Compiler/JetIR/Source/Lint.jet:883`) and a machine-code check
  (`Compiler/JetTimingCheck/Source/`, Facts/IRRule/Wasm32Table/X64Table,
  with SeededMutation tests).

### 1.5 Padding: the structure is already safe; nothing pins it

- Equality is member-wise (`ir_equal_into` 3808-4019, `ir_equal_members`
  4033-4042).
- The only memcmp path is `ir_bytes_equal_row` (4021-4031). It is taken
  only for a plain Word, Bool or Char whose size equals its stride, so never
  for padded elements, Float, an inline Option or a big Int.
- Hashing hashes only Int, word, uword and String keys:
  - `ir_map_hashed` (`BuildMaps.jet` 85-87) and `ir_map_tag` (207-217): word
    keys are zero-extended from their width;
  - `ir_core_hash_key` (`BuildSentry.jet` 366-420) stores zero, then the
    key, into an 8-byte cell.
- Struct keys never hash raw bytes.

"Padding-safe" therefore **holds structurally**. The c6 ask is a
regression pin, which is correct and cheap: nothing today stops a future
"memcmp the whole struct" optimization. That optimization would leak stale
bytes (possibly secret residue) through timing and make equality
nondeterministic.

---

## 2. Strongest existing solutions

| System | Mechanism | What Jet should take | What Jet already beats |
|---|---|---|---|
| Rust `secrecy` ([docs.rs/secrecy](https://docs.rs/secrecy/latest/secrecy/), fetched) | `SecretBox<T>`; access through `ExposeSecret`; `Debug` prints a redaction; **no `Serialize` by default** (opt-in `SerializableSecret`); zeroize on drop | **Redact, don't reject, on implicit formatting.** The dominant industry answer for derived `Debug` is a placeholder, not a compile error, so containing types stay debuggable. | It is a library newtype that only works at the wrapper. A `String` copied out by `expose_secret()` is untracked. Jet's flow plane follows it (p13). |
| Rust `zeroize` ([docs.rs/zeroize](https://docs.rs/zeroize)) | Volatile writes plus a compiler fence; `#[derive(Zeroize, ZeroizeOnDrop)]` | One volatile wipe primitive. Jet has it (`rt_wipe_bytes`). | — |
| FaCT (Cauligi et al., PLDI 2019, doi:10.1145/3314221.3314605) | `secret`/`public` labels; rejects secret-dependent branches and indexes unless they can be made branch-free; explicit `declassify` | Implicit flows on secrets are refused at the type level. Jet's E0737 plus masking is the same design. | — |
| CT-Wasm (Watt et al., POPL 2019, doi:10.1145/3290390) | Secret value types in Wasm validation; no secret-dependent control flow or memory index; a `declassify` instruction | The web tier gets the same CT meaning (I9). `Wasm32Table.jet` is the analog. | — |
| Jasmin (Almeida et al., CCS 2017; "The Last Mile", S&P 2020) | CT checked on source, then preserved and checked through compilation | The check runs on the emitted code, not only on the source. Jet's `JetTimingCheck` X64/Wasm32 tables are this. | — |
| Clang/LLVM and C | Clang `-ftrivial-auto-var-init=zero` zeroes uninitialized automatics, padding included. GCC 11's `__builtin_clear_padding`. C11 6.2.6.1p6: padding bytes take unspecified values on a store. C23 `memset_explicit`, BSD `explicit_bzero`. Dead-store elimination may delete a plain `memset` before `free`. | **Never let equality or hashing read padding.** Zeroing padding is not enough, because stores leave it unspecified. Jet's member-wise equality is the robust choice; c6's regression pins it. | — |
| Next.js `server-only` ([npm server-only](https://www.npmjs.com/package/server-only)); React `experimental_taintUniqueValue` / `taintObjectReference` ([react.dev](https://react.dev/reference/react/experimental_taintUniqueValue), fetched) | A build error if a server module is imported into a client module. A runtime registry of tainted values or object identities that throws when one is passed to a Client Component. React documents that **derived values (uppercased, concatenated, base64, substring) are not tainted**, and warns that low-entropy values can be enumerated. | A module or partition boundary as a coarse backstop (D-WASM1 partition). | React's taint is identity-based and misses derived values. Jet's flow taint covers derivations (p13: `k.len()` and interpolation stay tagged). |
| SvelteKit `$env/static/private`, `$lib/server` ([svelte.dev/docs/kit/$env-static-private](https://svelte.dev/docs/kit/$env-static-private)) | The build fails if client code imports a private env module | Source-level placement of secrets is a compile fact. | — |
| Remix `.server` modules ([remix.run/docs/en/main/file-conventions/-server](https://remix.run/docs/en/main/file-conventions/-server)) | The compiler refuses a `.server` module in the client bundle | The same partition fact. | — |
| Framework log scrubbing: Rails `config.filter_parameters`, Django `@sensitive_variables` / `sensitive_post_parameters`, pino `redact`, Sentry data scrubbing | A runtime denylist by key name or path; `[FILTERED]` placeholders in logs and error reports | The placeholder is shown **in error reports and stack traces** (Django's technical 500 page). That is exactly the assert and panic case. | Name-based scrubbing misses renamed fields. Jet's is type-directed. |

Synthesis: peers split by sink kind.

- **Explicit writes** of a secret are refused: server-only, `.server`,
  CT typing.
- **Implicit rendering** of a value that *contains* a secret is redacted:
  secrecy, Django, pino, Rails.

Rejecting implicit rendering is the minority choice, because it makes every
containing type undebuggable, which pushes users to strip the tag. This
split drives the verdicts below.

---

## 3. Claim-by-claim verdicts

Verdict scale: **holds** / **holds within stated limits** / **fails**.
"Today" means a0.0.47 behavior plus HEAD source. "Redesign" means §4.

| ID | Claim (from c6, the card title and the ballot) | Today | After redesign | Evidence |
|---|---|---|---|---|
| K1 | Derived `Debug` rejects unredacted `#Secret` values at compile time | **fails** (p1, p14, p7b) | **holds within stated limits**: derived Debug, Print and Show **redact** Log-denied members in every mode, and a directly tagged value at an explicit sink is E0721. Limit: no rejection on implicit rendering (§4 R2). | BuildTypes 5228-5231; Checked 2258/2273 |
| K2 | `assert` operand capture rejects unredacted `#Secret` | **fails** (p4, p5, p16) | **holds within stated limits**: assert *messages* and directly tagged `assert_eq` operands are E0721; the condition diagram and the struct diff redact. Limit: a redacted capture still reveals that the assertion failed (one bit, inherent to any assert). | BuildAssert 428-477, 671-692 |
| K3 | Panic payloads reject unredacted `#Secret` | **fails** (p3, p16) | **holds**: a `panic` argument is a Log destination (E0721). A value rendered inside the payload redacts through K1. | Taint.jet 1374 (no panic entry) |
| K4 | `debug()` is covered (implied by "implicit formatting") | **fails** (p8, p16) | **holds**: `debug` is a Log destination. It is dev-only already (E3405 in release, `CoreSurface.jet` 248), but dev logs are still logs. | CoreSurface 248 |
| K5 | Replay capture rejects `#Secret` at compile time | **fails as stated**: category error. `RecordReplay.jet` records host inputs (`replay_text` 579-596 for env, `replay_bytes` 550-569 for entropy and reads) below the tag layer. `jet run --record` marks the run `sensitive: false, roots: ["Time"]` (`ProveReplay.jet` 1174-1184) and passes no consent preflight (`Host.jet` 3417-3450). p15 did not show a plaintext leak on a0.0.47, because `env.get` read the startup snapshot there; the leak path is shown by reading the source, not by running it. | **holds within stated limits** as an artifact policy (§4 R5): a record-specific predicate over the run's reachable sites. Raw-value roots (Rand, Env, IO, Secret) need consent or get E3627; every other site records as today. Limit: decided by reachability, not by value. The defect is carded once, as the replay-bundle review's G5. | ProveReplay 1145-1186, 1534-1563 |
| K6 | Errors use `Jet.SecretExposure` / E0721–E0722 | **fails** (A2) | **holds** using E0721 only, with no new code. E0722 stays Credential-only. | Diagnostics 8444-8490 |
| K7 | Padding-safe equality/hashing for `BuildTypes.jet` | **holds structurally**; not pinned | **holds** once the regression test lands on O0/O1/O2/web | §1.5 |
| K8 | Secrets never reach logs (card title) | **fails** (p2, p7b, p17) | **holds within stated limits**. Limits: (a) no implicit flows for non-`.Fixed` tags (§5.2), (b) DB round-trip laundering (§5.4), (c) FFI (§5.3). | Markers 989 |
| K9 | Secrets never reach responses | not probed beyond JSON. The `#Codable` wire drops a Secret member (p10), but a handler's return into a response body is not a sema call site. | **out of c6 and not attacked here**; it belongs to c2/c3 and to the web App graph. Needs its own probe in the c1 audit. Because this claim is unattacked, this review does not meet c1 (A5). | CodecTraits 64-80 |
| K10 | Secrets never reach browser code | not probed; no `Browser` destination exists (`sema_taint_known_destination` 709-712 knows only effect names and `Html`) | **out of c6 and not attacked here**. Needs the D-WASM1 partition fact and its own probe in the c1 audit (A5). The destination spelling is an owner gate (B6). | Taint.jet 709-723 |
| K11 | "`#Scrub(Secret)` releases deliberately and the release is listed for review" | **holds**: `taint_scrub` gate kind and prove facts | holds | InspectGates 263; ProveReport 880 |
| K12 | One mechanism (I8) | at risk if c6 is read as a new "secret exposure" checker | **holds**: the existing tag deny plane with its own rows decides everything. Secret changes only in its `#FX` row. No Secret special case in any checker. | — |
| K13 | One meaning across tiers (I9) | the leak is uniform on O0/O1/O2 (p1); web not run | **holds** if redaction is decided in sema and lowered in shared IR rendering. No backend or runtime branch. | BuildTypes is shared |

---

## 4. Redesign (the binding mechanism)

**R1. Secret gains `!Log`.** In `Markers.jet` 989, change
`#FX(!DB, !Exec, !Net)` to `#FX(!DB, !Exec, !Net, !Log)` and update the doc
comment. This is the ratified Log sink of D-SECRETEDGE1=A. It is a policy
row, not new syntax. Confirm with the owner because of A7 (B1). Effect:
`print(k)`, `eprint`, `log.*` and serializing calls become E0721 by design
(p8's accidental FixedTimingSteer goes away as the reason).

**R2. One rule, two sink kinds, one predicate.** The predicate is "the tags
of this value include a tag whose `#FX` row denies `Log`". It is answered
by the existing catalog rows (`sema_taint_denied_tag` 1836-1846).

- **Explicit sinks: E0721.** These are arguments the program itself hands
  to a Log writer:
  - `print` and `eprint`;
  - `debug`;
  - the `panic` payload;
  - the `assert` message (argument 2 and later);
  - each `assert_eq` operand that is itself tagged;
  - any callable whose row names Log or IO (already handled).

  Also, **the return value of an authored `impl Display`, `Debug` or `Show`
  method**. Its result is a Log write by construction, which closes p17.
- **Implicit rendering: redaction.** Every derived rendering of a value
  *containing* a Log-denied member writes `[redacted]` for that member:
  - derived Debug, Print and Show of struct members and of named variant
    payload fields;
  - power-assert diagram captures;
  - `assert_eq` struct-diff leaves.

  Sema decides this. The IR lowers it (I3). Which derived modes redact,
  and what a non-Log destination of a derived Print or Display does, is
  ballot B2 (see the cost below).
- **Why not reject implicit rendering?** Rejecting `print(user)` because
  `User` has a token member makes every containing type unprintable,
  undebuggable and un-assertable. Users would strip the tag, which is the
  bypass this review must prevent (§5.5). Peers agree (§2).
- **Cost of redaction: silent data change outside logs.** Derived Print and
  Display are not only log renders. With redaction in every mode,
  `files.write(path, "{config}")`, a DB column, or a wire string built by
  interpolating a value that contains a Log-denied member would hold
  `[redacted]` with no diagnostic. That swaps a compile error for a silent
  change of data, which is worse than either. The choice goes on ballot B2
  with this edge case:
  - **B2-i:** redact under Debug only (assert diagrams, `assert_eq` diffs,
    `"{x:Debug}"`, crash and debugger views). A derived Print or Display of
    a containing value redacts when it reaches a Log destination and is
    E0721 at every other destination. Cost: the rendered `String` must
    carry a flow fact so sema knows where it ends, and a file, DB or wire
    write of such a container becomes a compile error that the author
    resolves with a `#Scrub(Secret)` function or by rendering only the
    fields that are meant to leave.
  - **B2-ii:** redact in every derived mode, as above, and emit a note at
    each interpolation or derived render that redacts, so the data change
    is never silent. Cost: the note needs its own registered code and UI
    snapshot (I4), which this redesign otherwise avoids; it fires at every
    log line that renders a container; and the data change still happens.

**R3. Facts.** All three are decided by sema; the IR only lowers them.

- `TField.redact` becomes "withheld from derived rendering". It is true for
  `#Redact` **or** when the field's declared type carries a Log-denied tag
  (`Checked.jet` 2247-2260). Variant fields get the same predicate instead
  of `false` (2262-2275).
- `FnBody` gains `redacted: [Span]`. It lists the spans of assert captures
  whose **flow** tags deny Log, for values whose static type is untagged,
  such as `k.len()` or a value from a `from:` source. It follows the
  `FnBody.masked` precedent (`Body.jet` 795-803), and the Taint walk fills
  it like `masked` (`Finalize.jet` 1408-1435).
- The IR redacts a capture whose span is in `FnBody.redacted`
  (`BuildAssert.jet` 446-473) and a member whose `redact` bit is set, in
  **every** `IRRender` mode that derives a form (`BuildTypes.jet`
  5228-5231) and in the diff (`BuildAssert.jet` 671-681).

**R4. `#Redact` under Print.** Today `#Redact` is Debug-only by its
documented meaning (Markers.jet 515-516), and p1 shows a `#Redact` pin
printing under Print.

- Recommended: one bit, redacted in every derived form. That changes a
  documented marker meaning, so it is an owner gate (B4).
- If the owner keeps Debug-only, the cost is a second IR bit
  (`withhold`, every mode) beside `redact` (Debug only): two mechanisms for
  nearly one meaning, an I8 cost recorded here.
- Independently, **the p5 diff bypass is a bug either way.** The diff renders
  under Debug, where `#Redact` must already hide the value.

**R5. Replay is an artifact policy, not a sink.**

- `jet run --record` and `jet debug --record` gain a **record-specific**
  predicate over the run's reachable sites (`jet_cli_replay_sites`):
  - a site that reaches a raw-value root (Rand, Env, IO, or a Log-denied
    tag such as Secret) must be recorded with consent, and a run that
    cannot get consent is refused with E3627 and nothing run;
  - every other site records exactly as today.
- **Not** the `jet prove` preflight wholesale. `jet_cli_replay_capture_preflight`
  (1534-1563) models only Rand, terminal IO and Net over Core's HTTP client.
  Any FS, Exec, non-terminal IO or non-HTTP Net site, and Env, which is not
  in its list, ends in E3625 "replay capture cannot model …" (1558-1561,
  through `jet_cli_replay_unmodeled` at 1566), even with consent. Routing
  the recorder through it would refuse nearly every real program, and
  `jet debug --replay` would stop working for any program that reads a
  file.
- E3627 already means "replay capture refused sensitive data", so this is
  the same meaning and needs no new code.
- The index row must not say `capture: "safe"` for a run whose sync log
  carries raw input bytes (`ProveReplay.jet` 1121-1123 vs 1174-1184).
- **One card, one ballot.** This recorder defect is not specific to
  `#Secret`, and the replay-bundle review
  (`2026-12-14-replay-bundle-review.md`) found the same one. It is carded
  once, as that review's G5 (a new defect card, because #6012 is done), and
  its policy choice is that review's ballot B8, with these alternatives
  merged into it: consent via E3627; exclude `REPLAY_ENV`/`REPLAY_ENTROPY`
  payloads (replay then diverges); encrypt. This review does not card it
  again; B3 below points to that ballot.
- First step: a probe test that proves whether `REPLAY_ENV` and
  `REPLAY_ENTROPY` bytes land in the RunSync frames. p15 did not see them
  for `env.get`, because on a0.0.47 `env.get` read the startup snapshot;
  the leak is shown by reading the source, not yet by running it.

**R6. Padding.** Add the regression pin (K7) and change nothing else.

**What is deliberately not built:**

- a parallel "secret exposure" checker;
- a new diagnostic code;
- any new marker, keyword or sigil;
- a runtime string scanner;
- whole-struct tagging in the deny plane. That would turn R2's redaction
  into rejection and contradict D-SECRETEDGE1's "release is deliberate"
  intent.

---

## 5. Attack points

### 5.1 Derived values (hashes, lengths, error text)

- **Hashes and other derivations:** the deny plane follows call and return
  flow (p13: `reveal(k)`, interpolation, `k.len()` all stay tagged), so
  `sha256(k)` stays tagged. This beats React's identity taint. Verdict:
  **holds**.
- **Lengths:** the deny plane tags lengths (p13), while the timing plane
  declares lengths public (`constant-time.md` 19-20). That is coherent,
  because timing and disclosure are different questions, but the spec does
  not say so. A logged password length is a real disclosure, so keep it
  tagged. A spec sentence is needed (B5). Verdict: **holds within stated
  limits**.
- **Error text:** `sema_taint_type_tags` (523) follows only the Result
  `ok` payload. An `Err` built from a tagged input (a parse error quoting
  its input) is **untagged**. Verdict: **fails**. Gap G-ERR: the Err payload
  must carry the input's tags when its constructor reads one. This needs its
  own probe, because it was not probed this session.

### 5.2 Implicit flows

- For `Secret`, a branch on the value is E0737, so the FaCT/CT-Wasm
  discipline covers implicit flow. Verdict: **holds**.
- For non-`.Fixed` Log-denying tags (Credential, package tags),
  `if cred == x { print("yes") }` leaks one bit per branch and is not
  checked. The deny plane is explicit-flow only, as in most practical taint
  systems. Verdict: **holds within stated limits**. Document it in the spec
  (B5); it does not gate c6.

### 5.3 Foreign calls and serialization

- **JSON wire:** drops `#Secret` members (p10). **Holds.**
- **Nested containers** (`[#Secret String]`, `(#Secret String)?`):
  `Jet.NotSerializable` (p6). This fails closed, which is a false-positive
  cost. The mitigation is out of scope: extend `sema_field_wire_secret`
  (CodecTraits 70-75) to drop container-of-Secret members the same way.
  Gap G-WIRE, owned by a new criterion on #6557 (§7).
- **Storage codec:** writes the Secret to the DB on purpose
  (`Examples/Data/TableSecretField.jet`), against `!DB`. This is a
  documented carve-out, but a raw `SQL{SELECT jet_row …}` read returns it
  **untagged** and the example prints it (lines 25, 38, 44). Verdict:
  **fails** (laundering through storage). Gap G-STORE: a raw read of a
  table whose row type has a Secret column carries the tag.
- **FFI:** `sema_taint_add_extern_callable` (880) takes the extern's
  declared effects. An extern with no `Log`/`Net` row accepts a Secret. FFI
  is `#Unsafe`/vetted territory (I1). Verdict: **holds within stated
  limits**. Gap G-FFI: an extern parameter receiving a deny-tagged value
  needs an explicit `#Scrub` or a declared row. Owned by a new criterion on
  #6557 (§7).

### 5.4 Logging libraries

- Core `log.*` rows name `Log`, so with R1 every level is E0721. The
  pattern exists already for Credential
  (`Tests/UI/Taint/credential_is_denied_at_every_log_level.jet`).
- Structured log fields go through Dyn serialization
  (`sema_taint_serializes`), and the runtime redacts flagged fields
  (RouteALog 940). A third-party logging package inherits the rule from its
  rows.

Verdict: **holds** after R1.

### 5.5 Deliberate declassification and bypass pressure

- `#Scrub(Secret)` functions are the only release, and they are listed
  (K11).
- The bypass risk is false positives:
  - **(a) Whole-struct rejection** would be the largest. R2 removes it by
    redacting.
  - **(b) Lengths** (`"key is {k.len()} bytes"`) become E0721. The cost is
    real. The mitigation is that the fix text names `#Scrub(Secret)` with
    the review listing. The redesign does not exempt lengths, because of
    §5.1.
  - **(c) Test code** asserting on secrets: messages are E0721, but
    conditions redact rather than reject. That removes the dominant test
    friction.
  - **(d) Container-of-Secret wire**: G-WIRE.
- The sweep (W5) measures the actual count. At HEAD, `#Secret` appears on
  138 lines (163 occurrences) in 43 `.jet` files.

### 5.6 Side channels

- Timing is covered by E0737–E0739, masking, the IR timing lint and the
  machine-code check on X64 and Wasm32 (§1.4). This is stronger than every
  web peer. **Holds.**
- Cache, power and speculative execution are not covered, the same as in
  FaCT and CT-Wasm. **Holds within stated limits.**
- **Memory residue:** the native `Secret` handle registry is wiped. I found
  no path that registers a `#Secret`-tagged ordinary `String` for wipe at
  free. That is a code-reading claim, made against Rust `zeroize` /
  `ZeroizeOnDrop`. Gap G-ZERO is out of c6. Wiping tagged values at free
  is a runtime cost and a new guarantee, so it goes to the owner as ballot
  B7 (§7).
- **Padding residue:** cannot reach equality or hashing (§1.5). The
  regression pins it.

### 5.7 Debugger and REPL render surfaces (not attacked; rows for the build)

Crash dumps are covered (§1.4). The debugger, the REPL and notebooks also
render live values, and none was probed in this review. Each row states
what passes and what fails.

| Surface | Code | Attack | Pass | Fail |
|---|---|---|---|---|
| `jet debug` DAP `variables` and `evaluate` responses | `Compiler/JetCLI/Source/CLI/DebugDap.jet` (the `"variables"` request handler, about 313) | stop in a frame holding `a: Account` (with a `token: #Secret String` member) and a local `k: #Secret String`; expand `a`; `evaluate` `k` and `"{a}"` | each Secret value and member shows `[redacted]`, the same rule as crash dumps, in every response body the adapter writes | any plaintext token in a DAP response or in a `jet debug --record` artifact |
| `jet debug` DAP `readMemory` | same file, request list about 777 | read the bytes behind `k` | the request is refused for a region holding a Log-denied value, or the debugger's raw-memory view is named as a trusted boundary in the spec with the owner's sign-off | raw secret bytes returned with no refusal and no stated boundary |
| REPL echo | `Compiler/JetCLI/Source/CLI/Repl.jet` | a `jet repl` turn that evaluates `k`, then `a` | the echo goes through the same derived render, so the value and member print `[redacted]`, and an explicit `print(k)` turn is E0721 | plaintext in the echo; plaintext in the persisted `repl-history` file beyond the submitted source text |
| Notebook cell output | `Compiler/JetCLI/Source/CLI/Notebook.jet` (shares the REPL record path) | the same two cells | as REPL echo | as REPL echo |

Gap G-DEBUGVIEW: these rows become tests with a new criterion on #6557
(§7).

---

## 6. Re-review (c5: each downside removed, or its cost and mitigation)

| Downside of the redesign | Status |
|---|---|
| Rejecting implicit rendering would push users to strip tags | **Removed**: R2 redacts implicit rendering |
| A parallel checker would break I8 | **Removed**: K12 |
| A new code, or reusing E0722, would break I4 | **Removed**: E0721 only (K6) |
| Lengths become unloggable | **Cost** named in §5.5(b). **Mitigation:** `#Scrub` with gate listing; a spec sentence (B5) |
| Redaction reveals that a field differs in an `assert_eq` diff | **Cost**: one bit, inherent to a failing assertion. **Mitigation:** the diff prints `path: [redacted] (differs)` with no lengths or positions (the p5 output prints `at char 8`, which must go) |
| `#Redact` Print behavior changes meaning | **Cost**: a documented meaning changes. **Mitigation:** owner gate B4; the fallback is a two-bit form with a named I8 cost (R4) |
| Struct literals built from a *flow*-tagged local are still E0721 at `print(h)` (p13), while a literal-built struct redacts (p14) | **Cost**: the same type gives two outcomes depending on provenance. **Mitigation:** the error is sound and its fix text points to the field. Making flow tags on member positions resolve to redaction is follow-up G-FLOWMEMBER, not gated by c6 |
| Replay consent adds friction to `jet run --record` | **Cost**: an interactive consent for raw-input programs. **Mitigation:** the record-specific predicate (R5) leaves every non-raw site recording as today; the policy alternatives sit on the one ballot, the replay-bundle review's B8; Time-only programs are unaffected |
| Redacting derived Print/Display silently changes data written to files, DB columns or wire strings (R2) | **Cost**: a compile error is swapped for a silent change of data. **Mitigation:** ballot B2 chooses between Debug-only redaction with E0721 for a container at a non-Log destination (B2-i) and every-mode redaction with a registered note at each redacting render (B2-ii); neither leaves the change silent |
| Debugger and REPL views of a Secret are unattacked | **Open**: the §5.7 rows, carded as G-DEBUGVIEW |
| Secret gains `!Log`, breaking existing code | **Cost**: the W5 sweep. **Mitigation:** greenfield cutover in the same batch, with collect-all `--keep-going` |
| Web not probed | **Open**: every W-brief proof runs `--target web` as well |

**Overall verdict:** the c6 *intent* is sound and is ratified by
D-SECRETEDGE1=A. As worded, c6 **fails** on three points:

1. it names a nonexistent code and an I4-violating reuse of E0722 (A2);
2. it puts replay in the compile-time plane (K5);
3. it asks for rejection where the strongest peers and the bypass analysis
   call for redaction (K1, K2).

The redesign in §4 **holds within the stated limits**. It reuses the tag
deny plane, adds one sema fact and one policy row, invents no syntax, and
fixes three existing soundness defects (p7b/p14, p16, p17) plus one
`#Redact` bug (p5) that hurt Credential today. Implementation is blocked
until the owner unpauses the card (A1) and decides B1–B4. This review
covers c6 only; c1 still needs its own audit that attacks K9 and K10 (A5).

---

## 7. Owner gates and cards (the orchestrator files these; workers never write Tower)

**Ballots:**

- **B1:** confirm that `!Log` on `Secret` is covered by D-SECRETEDGE1=A
  (short mode, null authorizer).
- **B2:** reword c6 to "E0721 `Jet.TaggedValueDenied`; implicit rendering
  redacts; replay per the replay-bundle review's B8". Drop
  `Jet.SecretExposure` and E0722. The same ballot chooses the redaction
  modes, with the silent-data-change edge case of R2: B2-i (redact Debug
  only; a derived Print or Display of a containing value redacts at a Log
  destination and is E0721 at any other) or B2-ii (redact every derived
  mode, with a registered note at each redacting render). Decide it
  together with B4, because both set which modes hide a member.
- **B3:** the replay artifact policy. Not a separate ballot: it is the
  replay-bundle review's B8, filed once with that review's G5 card, with
  these alternatives merged into it: A: consent via E3627 under the
  record-specific predicate (R5). B: exclude input payloads. C: encrypt.
- **B4:** `#Redact` in every derived form. A: one bit, every mode
  (recommended). B: keep Debug-only and add a second bit.
- **B5:** spec text: lengths are public for timing but carry the tag for
  disclosure; the deny plane does not cover implicit flows for non-`.Fixed`
  tags.
- **B6:** the destination spelling for the browser and response sinks
  (c2/c3, not c6).
- **B7:** memory residue of tagged values (G-ZERO). A: every heap value
  whose static type carries `#Secret` is wiped at free with `rt_wipe_bytes`
  (cost: one wipe per such free, and copies made by moves or growth must be
  wiped too). B: keep the wipe to the native `Secret` handle and state the
  residue limit in the spec. Edge cases: a list that grows and leaves the
  old buffer, a `String` copied out through `#Scrub(Secret)`, and the web
  tier's linear memory.

**Defect cards.** These are existing features; file them regardless of the
pause:

- **D1:** a member's declared-type tag does not reach whole-value rendering
  (p7b, p14). Credential's `!Log` is bypassed.
- **D2:** `debug`, `panic`, `assert` and `assert_eq` are not Log
  destinations (p16).
- **D3:** a custom `impl Display`/`Debug` launders deny-tagged values (p17).
- **D4:** the `assert_eq` diff bypasses `#Redact` (p5).
- **D5:** the Result `Err` payload is untagged (G-ERR).
- **D6:** a raw DB read launders a stored Secret (G-STORE).
- **Not carded here:** the `jet run --record` / `jet debug --record`
  raw-input defect (K5, R5). It is carded once, as the replay-bundle
  review's G5; this review cites that card.

**Follow-up gaps** (not c6). Each has a named owner, as c1 requires:

| Gap | Owner | Proposed criterion or ballot |
|---|---|---|
| G-WIRE | new criterion on #6557 | "A `#Codable` wire drops a container-of-Secret member (`[#Secret String]`, `(#Secret String)?`) the way it drops a plain Secret member, instead of `Jet.NotSerializable`." |
| G-FFI | new criterion on #6557 | "An extern parameter that receives a deny-tagged value is E0721 unless the extern declares the denied row or the value passes a `#Scrub` function." |
| G-ZERO | ballot B7 | as B7 |
| G-FLOWMEMBER | new criterion on #6557 | "A struct literal built from a flow-tagged local redacts that member under derived rendering, the same as a literal-built struct whose field type carries the tag (p13 versus p14)." |
| G-DEBUGVIEW | new criterion on #6557 | "The §5.7 rows pass: DAP `variables`/`evaluate`, REPL echo and notebook output show `[redacted]` for every Log-denied value and member, and DAP `readMemory` follows the owner's answer on the raw-memory boundary." |

---

## 8. Binding cutover and worker briefs (parked until A1 and B1–B4 clear)

The paths are disjoint. Line ranges are at `743ace5c7a0`; re-read before
editing. Order:

- **W1 and W1b** in parallel, one build;
- **W2** after the W1b interface (the field names below) is fixed;
- **W3** is no brief here; the replay-bundle review's G5 card carries it;
- **W4** writes the tests, with expectations from this review;
- **W5** sweeps after W1 lands.

At most 3 run at once. Zero per-worker compiler builds. The proof runs on
the batch compiler with `--target web` included.

### W1: sema deny plane (Secret row, explicit sinks, render-impl returns, capture facts)

Files, owned exclusively:

- `Compiler/Prelude/Markers.jet` 986-995;
- `Compiler/JetSema/Source/Sema/Taint.jet` 1361-1376, 3156-3208,
  3635-3640, 3929-3949, 3997-4009, 4095-4105 (`SemaTaintWalked`);
- `Compiler/JetSema/Source/Sema/Finalize.jet` 1408-1435 and 1583;
- `Compiler/JetFoundation/Source/Facts/Body.jet` 795-803.

Steps:

1. **Secret row.** `#FX(!DB, !Exec, !Net, !Log)`; doc comment: "…a
   database, a subprocess, the network or a log…".
2. **Bare-call destinations** (1366-1376). `debug` and `panic` (all
   arguments), and `assert` and `assert_eq` (see below), send to `Log`.
   Take the names from the registry rows (`CoreSurface.jet` 248,
   `MathLayout.jet` 775/800/802); do not use string literals that drift.
   - For `assert`, check only arguments at index ≥ 1 (the message).
     Argument 0's captured subexpressions whose tags deny Log go to
     `frames[top].redacted`.
   - For `assert_eq`, check both operands. A `.Named` operand has no tags
     (511-531), so a struct with tagged members passes here and W2 redacts
     it.
3. **Render-impl returns.** In the trait-impl loop (4004-4009), for an
   authored (non-`compiler_generated`) impl of `Display`, `Debug` or `Show`,
   mark the frame so that its `.Return` (3635-3640) and block tail count as
   a `Log` destination. A deny-tagged value there is E0721 at the return
   span, with destination text `Debug`, `Display` or `Show`.
4. **Fact.** Add `redacted: [Span]{[Span]{}}` to `FnBody` beside `masked`,
   with a comment in that style. Carry it through `SemaTaintWalked` and
   publish it in `sema_mark_masked_branches` (or a sibling), as `masked` is.
5. **Codes.** E0721 only. E0722 stays Credential-only. Diagnostics.jet
   needs no edit.

Negative tests (W4 writes them; W1 runs them):

- `print(k)` / `"{k}"` / `eprint` / `log.info` with `k: #Secret String`:
  E0721, not E0737;
- `debug(k)`: E0721;
- `panic("bad {k}")`: E0721 (**panic formatting**);
- `assert(c, "msg {k}")`: E0721;
- `assert(k.len() == 3)`: compiles (redacted, W2);
- `assert_eq(k, "x")`: E0721;
- `impl Debug { debug: fn(self) -> String { "{self.token}" } }` with a
  `#Secret` token: E0721 (**derived `Debug`** laundering);
- `Credential` keeps E0722 (regression);
- `#Scrub(Secret)` output passes;
- `jet inspect gates --kind taint_scrub` lists it.

### W1b: member redaction predicate

Files, owned exclusively:

- `Compiler/JetSema/Source/Sema/Registration/Checked.jet` 2247-2275;
- the callers of `sema_checked_field` and `sema_checked_variant_field`
  (locate them with grep; edit only the parameter threading).

Steps:

1. `TField.redact = field.redact || type_denies_log(ty)`. Here
   `type_denies_log` walks the type like `sema_taint_type_tags` (Tagged,
   then into List, Option, Map value, Tuple) and asks whether any tag's
   declared `#FX` row denies `Log`. Builtin rows come from
   `SEMA_PRELUDE_TAGS`; package tags come from their `TagDef`.
2. Apply the same rule to variant named fields (replace the `false` at
   2273).
3. Do not touch `TField`'s shape
   (`Compiler/JetFoundation/Source/Facts/Declarations.jet:235`) unless B4=B.

Negative tests:

- a struct and an enum variant with a `#Secret` and a `#Credential` member,
  and a package tag `#FX(!Log)` member, each `[redacted]` under
  `print(x)`, `"{x}"` and `"{x:Debug}"`;
- a member of `[#Secret String]` redacted whole;
- a tag that denies only `Net` is **not** redacted.

### W2: IR lowering of redaction

Files, owned exclusively:

- `Compiler/JetIR/Source/BuildTypes.jet` 5200-5239 (and the comment at
  5200-5201);
- `Compiler/JetIR/Source/BuildAssert.jet` 426-477, 613-692;
- `Compiler/JetIR/Source/BuildTests.jet` 420-452 (the property-test
  minimized-input report).

This brief is the **one owner** of rendering redaction for `#Secret`
values, including the property-test report that the replay-bundle review
raised as its G6. That review consumes this mechanism with its own proof
case and adds no redaction of its own.

Steps:

1. `ir_render_record`: redact on `member.redact` in the modes that ballots
   B2 and B4 choose (every mode under B2-ii with B4=A). Under B4=B, use the
   new `withhold` bit and keep `redact` under Debug only.
2. `ir_assert_build_diagram`: a capture whose source span is in
   `FnBody.redacted`, read through the builder's body the way
   `BuildMask.jet` reads `masked`, renders the static `[redacted]` instead
   of `ir_render(… Debug …)` at 454 and 464.
3. `ir_diff_members` (671-681): for a `member.redact` member, compare it
   (the equality is needed for the verdict) and on a difference emit only
   `  path: [redacted] (differs)`. Never call `ir_diff_push` or
   `jet_rt_assert_diff_text` on it, so there is no char offset or length.
4. The property-test report (`BuildTests.jet` 425-452) renders generated
   inputs with `IRRender.Debug` over `ir_untag`ged types. Render a
   parameter whose own type carries a Log-denied tag as the static
   `[redacted]`, decided by the same sema predicate as W1b, and let member
   redaction reach containing values through step 1. The keep file stores
   choice words, not renders, so it needs no change.
5. No runtime change and no backend change (I2, I3, I9).

Negative tests (**assert**, **derived `Debug`**):

- p5 shape: the diff contains neither `hunter2` nor `tok-` and no
  `at char`;
- p4 shape: the diagram shows `Account { id: 1, token: [redacted] }`;
- p14 shape with a package tag;
- a property test over a `#Secret String` parameter and over a struct
  with a `#Secret` member: the `minimized_inputs:` report shows
  `[redacted]` for both;
- each on O0, O1, O2 and `--target web`, with byte-identical stderr goldens
  (I9).

### W3: replay artifact policy (no brief here; owned by the G5 card)

The `jet run --record` / `jet debug --record` fix is carded once, as the
replay-bundle review's G5, and its brief is that review's W2 step 2 (files
`Compiler/JetCLI/Source/CLI/ProveReplay.jet` 1127-1186,
`Compiler/JetRuntime/Source/RecordReplay.jet`,
`Docs/Spec/Reference/environment.md` 313). This review adds no second
brief on those files. It contributes the following to that card.

Requirements for the fix:

1. First, a probe test that records a program reading the env through the
   `REPLAY_ENV` leaf (`EnvironmentLeaves.jet` 4-5), reading a host secret
   through `HostSecret.read`, and drawing entropy (`CryptoEntropy.jet`
   131-132), and scans the artifact for the planted bytes. It records
   which inputs actually land.
2. Then apply the policy that ballot B8 (of that review) chooses, through
   the record-specific predicate of R5, never through
   `jet_cli_replay_capture_preflight` wholesale:
   - raw-value roots (Rand, Env, IO, Secret) need consent or get E3627,
     and every other site records as today;
   - the index row's `capture` reflects the run's real roots;
   - a non-interactive run that needs consent is E3627 with nothing run.

Negative tests (**replay bundles**):

- a planted `PROBE_TOKEN` value, a planted `HostSecret` value and planted
  entropy never appear in a `capture: "safe"` artifact;
- a non-TTY `jet run --record` of an entropy-reading target is E3627;
- a program that reads a file (FS) still records and replays with
  `jet debug --replay` (regression against the wholesale preflight);
- a Time-only program records unchanged (regression);
- the artifact mode stays 0600.

### W4: tests, snapshots, padding pin, examples

Files, owned exclusively (all new):

- `Tests/UI/Taint/secret_*.jet` and `.stderr`;
- `Compiler/JetIR/Tests/PowerAssert.jet` (append-only cases);
- `Compiler/JetIR/Tests/PaddingSafeEquality.jet`;
- `Tests/Cases/` (a new `Layout/` or `Equality/` case with `.case` and
  `.stdout.expected`);
- the c2 example folder (named per the guards).

Steps:

1. The UI snapshots for every W1/W1b/W2 negative test above.
2. **Padding pin** (K7):
   - a unit test that `ir_bytes_equal_row` is false for a `{a: U8, b: U64}`
     row and for Float, inline Option and big Int rows;
   - a run case that writes differing bytes into the padding of two equal
     `{a: U8, b: U64}` values through a test-local
     `#Unsafe("test: plant stale padding")` raw store, then asserts `==`,
     equal `Set` membership, the same `Map` key slot (not hashed, so a
     linear probe), and equal `List` comparison of `[{U8,U64}]`;
   - expected output is identical on O0, O1, O2 and web.
3. The c2 golden and UI shapes from the card's Mia scenario, with the field
   spelled `api_key: #Secret String` (A4).

### W5: greenfield sweep (after W1 lands)

Scope: every `#Secret` use (138 lines, 163 occurrences, in 43 `.jet` files
at HEAD), plus `.case` fixtures. The files touched are disjoint from W1–W4: Core,
Examples and Tests sources outside the W4 list.

Steps:

1. Run a collect-all `jet check --keep-going`.
2. Fix each new E0721 with a `#Scrub(Secret)` function or by removing the
   log.
3. Re-bless only goldens whose change is redaction (`[redacted]`), with the
   reason checked against §4.
4. `Examples/Data/TableSecretField.jet` prints the stored row at 38 and 44,
   which is G-STORE. Leave it, and do not bless the laundering as intended:
   add a criterion to D6.

### Close gate (per AGENTS.md)

On the batch compiler:

- the feature proof (W1–W4 tests on every tier above);
- repo-wide `jet check --keep-going`;
- `jet test Tests/Guards`, including
  `Tests/Guards/diagnostics_coverage.jet`, `decisions.jet` (no decision IDs
  in source comments) and `card_citations.jet` (no card numbers in tests);
- zero new failures against the last full-suite baseline.

Record the command, the compiler identity and the result.
