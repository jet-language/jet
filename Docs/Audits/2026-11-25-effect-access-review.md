# Adversarial review: effect access (Reads, Adds, Replaces), repeatable operations and irreversible

Date: 2026-11-25. Card: #7035, criterion 1.

Subject: owner ballot D-EFFECT-CLASS1 (greenfield proposal item P7). The
owner direction of 2026-11-25 is binding. In MCP-style wording, every effect
operation states what it does to existing data (Reads, Adds or Replaces).
A separate fact says whether it is repeatable, and the existing
`irreversible()` flag stays its own fact. Downsides must be engineered away,
with friction in proportion to how often a thing is done, and Jet must be
able to do everything other languages can as an end result. The draft
proposed access on effect leaves, a split of `FS.Write`, `DB.Write` and the
bare `Net` root, a `#Repeatable` marker, a rule that a constant argument
narrows a call to a smaller leaf, and new route and retry checks. Sites were
read at dev `8f4309b5023` (`.agent-worktrees/Main-dev-collectall`). Probes ran
on the installed `jet a0.0.46`, from single files in a scratch directory that
was deleted afterwards. Decisions and cards were read with
`node Tools/Tower/tower.mjs decision show` and `card show`. A fresh agent made
this review and repaired the ballot in place; each verdict below is for the
repaired text, and the finding that forced each repair is stated.

## The strongest existing solutions, at their best

- **MCP tool annotations** (specification 2025-06-18, "Tools",
  https://modelcontextprotocol.io/specification/2025-06-18/server/tools, and
  `schema.ts` for 2025-06-18 in the modelcontextprotocol GitHub repository).
  `ToolAnnotations` has `readOnlyHint` (default false), `destructiveHint`
  (default true; "If false, the tool performs only additive updates";
  meaningful only when `readOnlyHint` is false), `idempotentHint` (default
  false) and `openWorldHint` (default true). The specification says clients
  must treat annotations as untrusted unless they come from trusted servers.
  This is the owner's vocabulary, and its defaults are pessimistic. Its
  weakness is that every hint is written by hand and nothing checks it.
- **HTTP method semantics** (RFC 9110 §9.2,
  https://www.rfc-editor.org/rfc/rfc9110#section-9.2). §9.2.1: GET, HEAD,
  OPTIONS and TRACE are safe. A safe request may still have side effects such
  as access logs or ad charging, and a resource owner who lets `page?do=delete`
  run on GET breaks the contract. §9.2.2: PUT, DELETE and the safe methods are
  idempotent. "A server is free to log each request separately". A client
  SHOULD NOT automatically retry a request that isn't idempotent unless it
  knows otherwise, and a proxy MUST NOT. Thirty years of deployment back this
  split. Its weakness is that it is a promise the server makes, and no
  framework checks it.
- **Stripe idempotency keys** (https://docs.stripe.com/api/idempotent_requests).
  Every v1 POST accepts an `Idempotency-Key`. The server saves the status code
  and body of the first request with that key, including 500 errors, and
  answers retries with them. A retry with different parameters is an error,
  and keys may be pruned after 24 hours. GET and DELETE are idempotent by
  definition. This is the standard way to make an Add repeatable.
- **Terraform plan** (https://developer.hashicorp.com/terraform/cli/commands/plan).
  `Plan: 2 to add, 1 to change, 2 to destroy.` A plan without `-out` is
  speculative; one saved with `-out` is what `apply` performs. These are the
  three counts a preview needs, and card #7007 owns Jet's run modes.
- **Koka** (std/core/types, https://koka-lang.github.io/koka/doc/std_core_types.html).
  `alias st<h> = <read<h>, write<h>, alloc<h>>`: "Stateful functions can
  manipulate heap h using allocations, reads and writes." Koka infers these
  rows like any effect, so a function that only reads a reference carries
  `read<h>`. This is the closest precedent for A: a read/add/write split on
  inferred effect leaves. Koka has no repeatable fact.
- **Effekt and Unison** (reviewer knowledge, not fetched for this review;
  unverified). Both track which effects or abilities a function uses and give
  meaning through handlers. Neither is known to split access by what a call
  does to data. They show the inference A relies on, not the split.
- **Haskell `ST`** (Control.Monad.ST,
  https://hackage.haskell.org/package/base/docs/Control-Monad-ST.html).
  `runST :: (forall s. ST s a) -> a`. "The forall ensures that the internal
  state used by the ST computation is inaccessible to the rest of the
  program." State that nobody else can see is not an effect. A's rule that
  process memory is not kept data, so Mem Reads, is the same idea.
- **Rust** (`std::fs::File::create_new`,
  https://doc.rust-lang.org/std/fs/struct.File.html#method.create_new).
  "Creates a new file in read-write mode; error if the file exists", and it is
  atomic. Rust gives the add-only case its own function rather than a flag
  that changes the meaning. This is the shape the repair uses in place of
  "a constant argument narrows the leaf".

## What was settled before this ballot

An effect is a type that implements `Effect` (D-DECL-TYPES1=A), and a root
covers its leaves (D-EFFTREE1=A). Irreversible is a declared fact the checker
reads (D-RIGHTS1=C), and E0746 refuses it inside `#Transact` (D-BOUND-UNDO1=A,
D-UNDOKW1=A). A durable send needs a typed key, and at-least-once is the only
retry path (D-SERVICE-DELIVERY1=D). D-HTTP-CLIENT2=A: "Automatic retries
default only for stale pooled connection before request bytes and idempotent
methods with replayable bodies, max one; no status retry." Effect scopes come
from constant arguments (D-EFFECT-ARGS1=A). A marker setting is already named
`repeatable` (D-MARK-REPEAT1, ratified). Card #7007 (run modes) says that until
P7 is settled, every write effect counts as destructive.

## Claim 1: the three facts are separate questions

Attack. If any fact followed from another, the owner's wording would
duplicate (I8). Counterexamples from one program show they don't. Sending an
email Adds, is not repeatable and is irreversible. Deleting a database row
Replaces, is repeatable and is rolled back. Overwriting a file Replaces, is
repeatable and is irreversible. Appending to a file Adds, is neither
repeatable nor reversible. The MCP mapping is direct: Reads to
`readOnlyHint`, Adds to `destructiveHint: false`, and repeatable to
`idempotentHint`. The draft left `openWorldHint` out. It is now derived from
the row: a row that reaches Net, Browser, Exec or FFI is open-world.

Verdict: **holds.**

## Claim 2: access is a fact on the effect leaf, beside irreversible

Attack.

- The draft said `irreversible` is the only fact an effect states. False:
  `Core/Compiler/Meta.jet:27` states `expert`, and effects may name a
  `parent:` (spec.md:3031). The scanner in
  `Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet:264-462`
  accepts only a one-line body of `true`, `false`, `self == .Case` or an `||`
  of those, and refuses anything else (E3010). A three-valued answer needs a
  new form there.
- The draft's body form, a one-line `if self == { .Read -> .Reads; ... }`
  match, does not parse. A match with `else` on a closed enum is refused
  (`Jet.ClosedSetElse`). The chain
  `if self == .Read -> .Reads else if self == .Add -> .Adds else -> .Replaces`
  checks.
- Meta was unassigned. `Meta.Host` is "reaching the host while compiling";
  host work keeps its own machine effects, so it Reads. Generate and the
  Code leaves add or rewrite the program.
- `Exec{Exit, Args}` is irreversible in every case, so reading
  `process.args()` inside `#Transact` is refused today (probe). Under the
  repair, Exec's fact becomes `self == .Exit`.
- IO and Log write output. The draft called them Reads without a rule. The
  repair states the rule from RFC 9110 §9.2.1: logs record the run and are
  not data the program keeps.
- Mem, GPU, Unsafe and Panic touch only process memory. They Read under the
  stated definition of kept data, which is Haskell `ST`'s point.

Repair. The access fact sits beside `irreversible` and `expert`, and a
`parent:` passes its access down as it passes irreversibility. The scanner
learns the one chain, E0633's text names access, and each leaf's assignment
is stated with its rule.

Verdict: **failed in the draft; holds after repair.**

## Claim 3: the leaf split and its cutover are complete

Attack. The draft retired the bare `Net` root and rewrote every bare `Net`
row. That is not needed: a root covers its leaves (D-EFFTREE1=A), so a bare
`Net`, `FS`, `DB` or `Env` row stays valid and means Replaces. Only the leaves
deleted by the split, `FS.Write` and `DB.Write`, need rewriting. Counted over
git-tracked files, with `Docs/Audits` (history) and `Tools/Tower` (board data)
left out: `FS.Write` 736 hits in about 372 files (Tests/Cases 333,
Tools/AgentEval 49, Examples 62, Core/Files 57, Compiler 132, Docs 43, the
rest under 25 each), and `DB.Write` 121 hits in about 59 files. The draft's
cutover missed several kinds of site:

- the hand table of Core calls and its FS.Write leaf list in
  `Compiler/JetFoundation/Source/CoreDeclarations/Calls.jet:421-532`, and
  the irreversible-roots assertion in `CoreDeclarations/Declarations.jet:823-851`;
- the second irreversible reader in
  `Compiler/JetSema/Source/Sema/Effects/Checks.jet:6871-6883`;
- runtime grants and keys: `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet:136-170`,
  `Compiler/JetRuntime/Source/Public/Files.jet:37-154`, the fault-injection
  key in `Compiler/JetRuntime/Source/FilesStreams.jet:7-10`, `PluginHost.jet`,
  `ProcessGrants.jet` and `ProcessExecutionAuthority.jet`, plus
  `Compiler/JetRuntime/Tests/AuthorityWitness.c` and
  `CompilerRoutesParity.tsv`;
- `Policy/EffectScope.jet` and its tests, `Evidence/EvidenceIO.jet`,
  `Record/JetLib.jet`, Sema `Calls/Methods.jet`, `Perf/BrowserCapture.jet`,
  `MarkerRegistryCoverage.jet`, the Canvas inspector script,
  `Compiler/Migrations/SigArrow1.jet`, and the syntax registry rows in
  `Compiler/JetFoundation/Data/Syntax/Spellings.jet` and `EffectsSurface.jet`;
- `Core/Sys/Sys.jet:64-92`, where get, set, unset, vars and environment all
  record bare `Env`;
- the files operations that record bare `FS` (copy, remove_all, truncate),
  `CreateIfExists` (9 hits in 5 files) and `create(if_exists: .Refuse)`
  (84 hits in 57 files).

Repair. The cutover has 23 numbered items naming each site and what it
deletes. Bare roots stay valid and are not rewritten, and the hand table in
`Calls.jet` is replaced by rows that `Tools/Agent/CoreSourceRows.jet`
generates from Core's declared rows. The losses state the count.

Verdict: **failed in the draft; holds after repair.**

## Claim 4: a constant argument narrows the leaf

Attack. The draft let `client.request("GET", ...)` and
`files.create(..., if_exists: .Refuse)` record a smaller leaf when the
argument was a constant. That is a new mechanism that maps values to leaves.
It is not D-EFFECT-ARGS1's scope rule (spec.md:3207-3217), which narrows where
an effect reaches, not which effect it is. It fails for `request`, which only
builds a value: the network is reached at `send`, and by then the method is a
run-time field. It also makes a call's row depend on how its arguments are
written, so a refactor that hoists a constant into a variable changes the
row.

Repair. Dropped. An operation whose argument chooses between adding and
replacing records Replaces, and the add-only case gets its own function, as in
Rust: `files.create_new` records FS.Add and `files.create` records FS.Replace,
with `CreateIfExists` deleted. The client gets one function per method: get,
head and options record Net.Read, post records Net.Add, and put, patch and
delete record Net.Replace. `send` of a built request records bare `Net`.

Verdict: **failed in the draft; replaced by split operations, which hold.**

## Claim 5: repeatable lives on operations, and claims are refuted, not proved

Attack. `save(load(n) + 1)` calls two repeatable operations and is not
repeatable, so repeatable can't be a leaf fact or a join over calls. Option C
shows the failure. Sema can refuse a claim that reaches a call that is not
repeatable, keyed or deferred, but it can never prove a claim true. The draft
said so, which is honest. A key must be the same on every try. The draft
didn't say what makes a key stable. Under the repair, a key built only from
the body's parameters and constants counts, and one built from Rand or Time
is refused. Repeatable is defined over kept data, not over the returned value:
RFC 9110 §9.2.2 lets a second DELETE answer differently.

Repair. The stable-key rule and the definition were added. The claim is
named as refute-only in the losses, beside `#Undo(inverse)`, the same kind of
trusted promise Jet already has.

Verdict: **holds within limits** (refute-only, stated).

## Claim 6: access survives composition, generics, dynamic dispatch, FFI and partial failure

Attack.

- Composition: a function's access is the largest in its row, which sema
  already holds. A package effect declared with `#FX(...)` is a new name over
  kernel effects. Its access can't be computed from those effects without
  losing the package's meaning (Core's DB is `#FX(Net, FS)` yet is
  reversible). So the access a package declares is its own statement, like an
  MCP hint from a trusted server. The draft didn't say this.
- Generics: an open row takes each instance's leaves and is checked per
  instance, as rows are today. This holds.
- Dynamic dispatch: a function value's type carries its row, so its access is
  known. Its repeatable fact is not, so it counts as not repeatable unless the
  row only Reads. This holds.
- FFI: every FFI leaf Replaces and is irreversible. A binding may add
  `#Repeatable`. This holds, at the cost of precision.
- Partial failure: `write` truncates and rewrites, so a retry fixes a
  half-written file; `append_all` can't. Repeatable is defined over a failed
  or lost first call, which covers this.
- Add-only grants: `--deny=FS.Replace` holds for every call Jet makes. A child
  process is not held, because the kernel confinement Jet sets up today covers
  reads only (`Compiler/JetBackend/Source/Image/Loader.jet:1958-1990`). An
  agent that is meant to only add must also be denied Exec and FFI. The draft
  claimed the grant without this limit.

Repair. Package access is declared, bounded by the package's authority grant
(which the runtime enforces), and `jet inspect rights` prints it beside the
kernel effects reached. The add-only example now denies `Exec` and `FFI` and
names the kernel limit.

Verdict: **holds within limits** (package access is stated, not proved;
add-only covers Jet calls, not child processes).

## Claim 7: route checks refuse GET routes that change data

Attack.

- RFC 9110 §9.2.1 allows a safe request to log, count or charge. A GET rule
  of "Reads only" refuses any route that logs to a file or records a view,
  which are common and allowed.
- The draft checked only marked methods. Probe: a `#Server.Get` method and a
  `mux.get` closure that both call `files.remove` pass `jet check` today. The
  check must read the handler's row, so closures and mounted values are
  covered. `Core/Web/Web.jet:527` and `Core/HTTP/Server.jet:219` type route
  handlers `-[Net, FS.Read]>`, yet the closure that removes a file is
  accepted. This review did not trace which path `mux.get` takes, so that
  bound is not counted on.
- In-memory state: a write through a `Shared` handle is not an effect, so no
  row shows it. A module-variable write becomes visible once D-GLOBAL-SAFE1's
  touch fact (card #6859) lands.

Repair. Log Reads, so logging needs nothing. A route that records a side row
writes one field, `#Server.Get("/ads/:id", side_adds: true)`. It may then
reach Adds that aren't repeatable, but a GET never reaches Replaces. A PUT or
DELETE handler must be repeatable. The check reads the handler's row. The
`Shared` gap is listed as an edge case and a gap below.

Verdict: **failed in the draft; holds after repair** (Shared writes unseen,
stated).

## Claim 8: retry checks make reruns harmless

Attack. Core reruns bodies in four places:

- `#App.Job` after a failure, 5 tries by default (`Core/App/App.jet:140-153`);
- App endpoint and webhook bodies while the store is busy
  (`Core/Web/Web.jet:3087-3107`, `app_transacted`). The draft missed this
  site;
- core.jobs workers (`Core/Jobs/Jobs.jet`: AtLeastOnce at 31-33, claim at
  200, acknowledge or fail at 219-227, `__enqueue(..., key:)` at 400). No
  handler function is registered, so there is no body to check;
- workflow activities (`Core/Service/Service.jet:725`), named by a String,
  so they can't be checked either.

The draft's rule refuses
`Tests/Cases/WebApp/AssigneePushIsSentAfterCommitOnly.fixture/main.jet:75`,
an `#App.Job(retries: 3)` that sends a push through `app.__notify`, which
records bare `Net` (`App.jet:3122`). Sending a push at least once is a
legitimate choice, and the draft gave it no way to say so. Database work in
the App store is rolled back with each try. Only irreversible calls matter.

Repair. The check covers `#App.Job` and endpoint and webhook reruns. In those
bodies every irreversible call must be repeatable, keyed with a stable key,
or deferred with `app.enqueue`. A job that accepts doing its work twice
writes `#App.Job(retries: 3, at_least_once: true)`, using the delivery name
Jobs.jet and D-SERVICE-DELIVERY1 already use, and the fixture gets that
field. Workers and activities are named as unchecked on their reference
pages, and D-SERVICE-DELIVERY1's typed key stays their guard. The cutover
runs the check over all 89 `#App.Job` hits in 34 files.

Verdict: **failed in the draft; holds after repair** (workers and activities
unchecked, stated).

## Claim 9: irreversible keeps its meaning and its one rule

Attack. Two readers of the fact exist (`Checks.jet:1095-1127` and
`6871-6883`), and `Calls.jet` keeps a hand list. Under the split, FS.Read and
Net.Read become reversible, so E0746 stops refusing reads, which is a fix.
Probe: E0746 refuses an irreversible call inside an `on_commit` closure in
`#Transact` ("`send_it` has the `Net` effect, which can't be rolled back
inside a `#Transact` block"), although its own fix text recommends
`on_commit`. This is a bug that existed before this ballot. The draft's
example relied on `on_commit`.

Repair. One reader. The example calls `welcome` after the block. The
`on_commit` bug is named in the Today block as outside this ballot and needs
its own card.

Verdict: **holds after repair** (the on_commit bug is a separate card).

## Claim 10: "repeatable" can name the new fact without a clash (I8)

Attack. The draft said no view shows both meanings. False: "repeatable"
already names a marker setting (D-MARK-REPEAT1, ratified;
`Compiler/Prelude/Markers.jet:12`; `MarkerInfo.repeatable` in Sema
`Comptime/Reflection.jet:727, 739`), CLI flag help text, and D-HONEST-SIG2=A's
labels. Those labels mean replay: `ProveReport.jet:753` prints "is
replayable" for `#Replayable`. `#Memo` (cache by arguments) and `#Replayable`
(same result on replay, E0725) are different facts from repeatable (kept data
unchanged by a second call). They are not one mechanism, so I8 is not broken.
The words must not cross, though.

Repair. D-HONEST-SIG2's labels become "replayable" and "not replayable". The
marker setting keeps its word: both meanings say doing it twice is fine, they
live on different reflection types, and hover names which one it shows.

Verdict: **failed in the draft; holds after repair.**

## Claim 11: the example and surface code parse and check

Attack. Probes on `jet a0.0.46` against the draft's code:

- `?? {}` gives `Jet.InvalidStatement` ("A `??` fallback block needs a final
  value or exit").
- `fn(...) -> IOError!` is refused: "A unit-fallible signature has no `->`".
- A bare trailing `?` gives `Jet.BareQuestionMark`.
- `Table<String, Note>` without `db.` resolves to another `Table`, which has
  no `put`.
- A PUT handler input `text: String` gives `Jet.InvalidRoute` (unbound
  non-GET input). The fix is `request: HTTPRequest` with
  `request.json<NoteText>()`.
- The one-line `;` match does not parse, and a match with `else` gives
  `Jet.ClosedSetElse`.
- `#App.Job` needs `use { app }` and a fallible return such as
  `-> Int IOError!`.

Repair. Every option's code was rewritten. The notes program in option A,
without `#Repeatable` and the two reflect lines (the new spellings), passes
`jet check`. So do option E's code and option C's `bump`. Preview and error
line numbers match the program.

Verdict: **failed in the draft; holds after repair.**

## Claim 12: the MCP, HTTP, Stripe and Terraform mappings are accurate

Attack. Each was checked against its source (above). The draft left out MCP's
defaults and `openWorldHint`, and HTTP's allowance for side effects. Both are
added, and Koka, Haskell `ST` and Rust `create_new` are added as precedents.

Verdict: **holds after repair.**

## Claim 13: compile-time cost is small

Attack. Access is a maximum over a row the checker already holds. The claim,
route and retry checks walk call edges the effect solver already built, once
per marked body. Nothing is emitted into built programs. This was not
measured.

Repair. The edge cases say the build card measures check time on
`Tests/Cases` before and after (AGENTS.md performance gate).

Verdict: **holds within limits** (unmeasured).

## Claim 14: the options are fair and none is missing

Attack. B (facts beside the row) can't give add-only grants, and every reader
of rows needs a second plane. C (a leaf per kind of change) has the strongest
grants, but rows grow long and its leaf-level repeatable is wrong for
read-then-write code. D (hand-written hints) is MCP's own model and the
cheapest, but nothing checks it. E (today) leaves card #7007's preview blind.
Each option's code was fixed so its strongest case is shown fairly. No
missing option was found. A model where only boundaries are checked and
hints are inferred is A restricted to boundaries, and Koka's precedent
supports inferring on leaves. Owner direction is met as an end result: every
behaviour other languages offer (MCP hints, HTTP retries, Stripe keys,
Terraform plans, add-only grants) is reachable, and the friction falls on
rare cases only (`side_adds`, `at_least_once`, `#Repeatable(key:)`).

Verdict: **holds.**

## Gaps

1. E0746 refuses irreversible calls inside an `on_commit` closure, the place
   its own fix text recommends (probe on `jet a0.0.46`). A bug that existed
   before this ballot; it needs its own card.
2. Writes through `Shared` handles are not effects, so route and retry checks
   don't see them. Module-variable writes become visible with card #6859.
3. A package's declared access is not proved. It is bounded by its authority
   grant and shown beside the kernel effects in `jet inspect rights`.
4. core.jobs worker bodies and workflow activities are not checked: no body
   is registered.
5. Add-only grants hold for Jet calls only. Child processes need `Exec` denied,
   since kernel confinement covers reads only today.
6. Browser stays one leaf, Replaces.
7. Effekt and Unison were not fetched; their entry is reviewer knowledge.
8. Compile-time cost is unmeasured.
9. How many of the 89 `#App.Job` sites the retry check refuses is unknown
   until it is built. The cutover fixes each refusal.
10. Route handler types at `Core/Web/Web.jet:527` and `Core/HTTP/Server.jet:219`
    say `-[Net, FS.Read]>`, yet a `mux.get` closure that removes a file
    passes. Which path `mux.get` takes was not traced.
11. This audit must move to `Docs/Audits/` for card #7035 criterion 1.

## Cutover owned by this ballot

The Prelude effects and `EffectAccess`; Core's DB, Log, Secret and Meta
access; the parser, formatter, AST, codec and E0907/E0633 texts; the
vocabulary scanner and its assertion; the generated Core call rows that
replace the hand table in `Calls.jet`; one fact reader in Sema with the
route, retry and claim checks; the `Repeatable` marker struct, `at_least_once`
and `side_adds`; Files (`create_new`, `CreateIfExists` deleted, precise
leaves and marks); DB (`execute` Replaces, Table add Adds); the HTTP client
(one function per method, one method table, `RetryPolicy` read or deleted);
the Web GET and cache rule; App Job and UploadCheck; Jobs and Service marks
and reference pages; Sys `Env.Read` and `Env.Replace`; Live's subscribe rule;
Authority wording; runtime grants and keys; scope, evidence, record, CLI,
Canvas and migration sites; the syntax registry; InspectRights and
ProveReport; reflection and the MCP tool builder; one language rewrite of
`FS.Write` and `DB.Write` with no alias; and the spec, reference pages,
editor grammars and examples. The ballot's cutover lists each with paths and
line ranges.

## Summary

The draft had the right core: access as an inferred leaf fact, repeatable as
an operation fact, and irreversible unchanged. But it shipped code that
doesn't parse or check, and invented a value-to-leaf mechanism. Its route and
retry checks had false positives and missed sites, and it overstated
composition, add-only grants and the "only fact" claim. Its cutover missed
the compiler's hand tables, the runtime, grants and the registry. All of it is
repaired in the ballot, which now lints with both gap lists empty. A stays
recommended: it is the only option where user code writes nothing, grants can
add without replacing, and routes, retries, previews and agent tools read one
checked fact. The ballot is ready to post once this audit lands in
`Docs/Audits/`.

---

## Addendum (2026-12-03): Post-Wave-4 status, Claims 6/8 bounds & remaining leaf-split cutover

This audit has been ported verbatim from `master` to `dev` (closing Gap 11). Since 2026-11-25, owner ballot **`D-EFFECT-CLASS1=A`** ("Read / Add / Replace leaves + checked `#Repeatable`") was ratified and four implementation commits (Waves 1–4) landed on `dev`. This addendum records live post-Wave-4 state, reaffirms Claims 6 & 8 scope bounds, logs two live Wave 1–4 defects caught during audit, details `#7035 #8` (`Core/DB/DB.jet` narrowing), and specifies the exact remaining `#7035 #2` leaf-split cutover.

### A.1 Waves 1–4 landed on `dev`

| Wave / Commit | Date | Landed scope |
|---|---|---|
| **Wave 1a** `63b45e2bcd4` | 2026-11-26 | `EffectAccess` enum (`Reads`, `Adds`, `Replaces`), `#Repeatable` marker, and `Effect.access` parser & vocabulary scanner (`EffectVocabulary.jet`). |
| **Wave 1b** `f6fcb14be45` | 2026-11-26 | Sema enforcement of `#Repeatable` (`E0778` `RepeatableReachesNonRepeatable`, `E0779` `RepeatableKeyUnstable`), `#App.Job` retries (`E0780` `RetryReachesUnkeyedIrreversible`), single `EffectAccess` reader, and comptime reflection. |
| **Wave 1c** `91a5e4b89c1` | 2026-11-26 | `jet run --preview` (text, colored, `--json`), MCP `ToolAnnotations` (`readOnlyHint`, `destructiveHint`, `idempotentHint`, `openWorldHint`) in `jet inspect rights --json`, `Docs/Spec/spec.md`, golden `Examples/Basics/EffectAccess.{jet,out}`, `Tests/Cases/Effects/effect_access_and_tool_annotations_run.case`, and `Compiler/JetCLI/Tests/RunPreviewAndToolAnnotations.jet`. |
| **Wave 2 (4th commit)** `a35f8d4ba42` | 2026-11-26 | HTTP `GET`/`HEAD` route effect bounds and `E0781` (`Jet.GetRouteReachesMutation`) in `Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet` and `Sema/Effects/Checks.jet`; 6 UI snapshots under `Tests/UI/Effects/`; fixed `E0746` `#Transact` `on_commit` (closing `#7035 #6` verified, Gap 1); fixed `mux.get` handler bound enforcement (closing `#7035 #7` verified, Gap 10); narrowed `Core/HTTP/Server.jet` `static_file*`; updated editor grammars and reference docs. |

### A.2 Claims 6 & 8 scope bounds (reaffirmed post-Wave-4)

- **Claim 6 (package access & OS confinement bounds):** A package-declared library effect's `EffectAccess` remains a declared contract bounded by the package's authority grant — it is not mechanically inferred from underlying kernel effects (e.g., `DB` wraps `#FX(Net, FS)` yet is reversible). Similarly, add-only grants (`--deny=FS.Replace`) constrain Jet-compiled calls only; confining child processes still requires denying `Exec` and `FFI` because kernel confinement enforces read-only boundaries today.
- **Claim 8 (retry-checking bounds):** Static retry verification (`E0780`) covers `#App.Job` bodies (with explicit `#App.Job(at_least_once: true)` opt-in) and transacted App endpoint/webhook reruns. `core.jobs` workers (no registered handler function) and `core.service` string-named workflow activities remain statically unchecked and rely on `D-SERVICE-DELIVERY1` typed idempotency keys, documented on their reference pages.

### A.3 Two live defects caught in Waves 1–4 (must fix before close)

1. **Library `EffectAccess` preview bug (`Compiler/JetCLI/Source/CLI/InspectRights.jet:506-526`):**
   - `jet_cli_rights_effect_access` (`InspectRights.jet:506-515`) and `jet_cli_rights_effect_irreversible` (`:517-526`) look up effects *exclusively* in the static `EFFECT_VOCABULARY_ROWS` table (Prelude/Core built-ins) and fall back to `EffectAccess.Reads` (`^family: EffectAccess.Reads` at `:509`) and `false` (`:520`) for every unknown effect name.
   - Unlike Sema (`Effects/Checks.jet`, which reads package library rows via `rare.library_rows`), `jet run --preview` and `jet inspect rights --json` silently classify any custom package/library effect declaring `access: .Adds` or `access: .Replaces` as `EffectAccess.Reads`, omitting it from `--preview` and emitting a false `readOnlyHint: true`.
   - **Required fix:** Thread package library effect rows from the semantic index into `jet_cli_rights_effect_access` and `jet_cli_rights_effect_irreversible`, and add a CLI regression test covering a custom library effect with `access: .Adds` and `access: .Replaces`.
2. **`.case` step-label bug (`Tests/Cases/Effects/effect_access_and_tool_annotations_run.case:6,9,12`):**
   - Lines 6, 9, and 12 write `stdout: == ../../../Examples/Basics/EffectAccess.out` on three unlabeled `step:` entries. In `JetTestKit` (`Compiler/JetTestKit/Source/Steps.jet`), `stdout: == <label>` compares against a *previous named step's label* (whereas `stdout: = <file>` compares against a golden file).
   - **Required fix:** Label `step o0:` / `step o1:` / `step o2:` and compare `o0` against the expected output file with `stdout: = ...` (or fixture snapshot) and `o1`/`o2` with `stdout: == o0`, then verify `effect_access_and_tool_annotations_run.case` executes and passes under `jet test`.

### A.4 Criterion `#8` — `Core/DB/DB.jet` `DB.Read` narrowing (live `dev` lines)

`Tests/known-failing.tsv:233` currently marks `Tests/Run/WebBuild/Battery` under `#7035` because read-only `GET` routes that open a database, apply a row policy, read, and close trigger `E0781` (`GetRouteReachesMutation`). Live `Core/DB/DB.jet` still annotates these functions with the bare `DB` root (whose class is `.Replaces`):

- `Core/DB/DB.jet:1005` — `policy: fn(table: String, expression: String) -[DB]> RowPolicy DBError!`
- `Core/DB/DB.jet:1565` — `with_policy: fn(self, policy: RowPolicy, user: String) -[DB]> DBScope`
- `Core/DB/DB.jet:1576`, `:1681`, `:4600` — `close: fn(self) -[DB]> ...`
- `Core/DB/DB.jet:2809` — `open: fn(path: String) -[DB]> Store`
- `Core/DB/DB.jet:2811` — `open_memory: fn() -[DB]> Store`

Narrowing these signatures to `DB.Read` (the exact leaf their work reaches) enables `Tests/Run/WebBuild/Battery` to pass on O0/O1/O2 and removes `Tests/known-failing.tsv:233`, while a UI snapshot confirms `GET` routes that insert/mutate are still refused with `E0781`.

### A.5 Exact remaining `#7035 #2` leaf-split cutover list

Waves 1–4 added `EffectAccess` and checks on top of the pre-split leaves; the leaf splits ratified in `D-EFFECT-CLASS1=A` remain to be cut over in one coordinated pass:

1. **`FS.Write` → `FS.Add` + `FS.Replace`** (`FS.Write` currently has 238 hits in `Compiler/`+`Core/` on `dev`):
   - `Compiler/Prelude/Effects.jet`: replace `FS.Write` with `FS.Add` (`access: .Adds`, `irreversible: true`) and `FS.Replace` (`access: .Replaces`, `irreversible: true`); keep `FS.Read` (`access: .Reads`, `irreversible: false`).
   - `Core/Files/Files.jet`: add `create_new` (`-[FS.Add]>`), move `append_all` / `create_dir*` to `FS.Add`, move `create` / `write` / `remove` / `rename` / `truncate` / `copy` / `remove_all` to `FS.Replace`, delete `CreateIfExists` (`create(if_exists: .Refuse)`), and mark idempotent overwrite primitives with `#Repeatable(...)`.
2. **`DB.Write` → `DB.Add` + `DB.Replace`** (`DB.Write` currently has 20 hits in `Compiler/`+`Core/` on `dev`):
   - `Core/Effects/Effects.jet`: replace `DB.Write` with `DB.Add` (`access: .Adds`, `irreversible: false`) and `DB.Replace` (`access: .Replaces`, `irreversible: false`); keep `DB.Read` (`access: .Reads`) and `DB.Schema` (`access: .Replaces`).
   - `Core/DB/DB.jet`: assign `Table.add` / insert-only paths to `DB.Add`, `Table.put` / `Table.delete` / `execute` / `migrate` to `DB.Replace`, and narrow `open`/`open_memory`/`policy`/`with_policy`/`close` to `DB.Read` (§A.4).
3. **`Net` → `Net.Read` / `Net.Add` / `Net.Replace`** (bare `Net` root stays valid and means `Replaces`; 1,350 `Net` lines in `Compiler/`+`Core/` to audit for leaf narrowing):
   - `Compiler/Prelude/Effects.jet`: convert `Net` to enum with `Read` (`access: .Reads`, `irreversible: false`), `Add` (`access: .Adds`, `irreversible: true`), and `Replace` (`access: .Replaces`, `irreversible: true`).
   - `Core/HTTP/Client.jet`: expose per-method functions — `get`/`head`/`options` (`Net.Read`), `post` (`Net.Add`), `put`/`patch`/`delete` (`Net.Replace`); keep `send` of a dynamically built request on bare `Net`.
4. **`Env` → `Env.Read` / `Env.Replace`** (bare `Env` root stays valid and means `Replaces`; 1,343 `Env` lines in `Compiler/`+`Core/` to audit):
   - `Compiler/Prelude/Effects.jet`: convert `Env` to enum with `Read` (`access: .Reads`, `irreversible: false`) and `Replace` (`access: .Replaces`, `irreversible: true`).
   - `Core/Sys/Sys.jet:64-92`: narrow `get`/`vars`/`environment` to `Env.Read` and `set`/`unset` to `Env.Replace`.
5. **Single-pass cutover & guards:**
   - Replace hand-kept Core call rows in `Compiler/JetFoundation/Source/CoreDeclarations/Calls.jet` with rows generated by `Tools/Agent/CoreSourceRows.jet` (`CoreDeclarations/Declarations.jet` assertions updated).
   - Update runtime grant/key sites (`RuntimeInterface.jet`, `Public/Files.jet`, `FilesStreams.jet`, `PluginHost.jet`, `ProcessGrants.jet`, `ProcessExecutionAuthority.jet`, `AuthorityWitness.c`, `CompilerRoutesParity.tsv`), `Policy/EffectScope.jet`, `Syntax/Spellings.jet`, `EffectsSurface.jet`, `InspectRights.jet` (§A.3.1), and `ProveReport.jet`.
   - Ship one `LANGUAGE_REWRITES` / `jet fix` migration rewriting every `FS.Write` and `DB.Write` repo-wide (no permanent alias), fix `effect_access_and_tool_annotations_run.case` (§A.3.2), regenerate docs/reference/grammars, and verify O0/O1/O2/UI/CLI + targeted close gate.
