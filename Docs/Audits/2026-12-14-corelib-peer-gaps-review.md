# Design review: #3559, Core libraries of Python, Rust, C, Zig and Go against Jet's Core domains

Date: 2026-12-14. Tree: `dev` tip `743ace5c7a08c40b662265d48e33d8ec6d4a6b70`
("dev: Batch-21 …"). That is 38 commits past the tree of the previous audit
(`f73530c55ea`) and 28 commits past the a0.0.47 release build (`b818104241`).
Installed compiler used for the executed evidence:
`jet a0.0.47 (b818104241, 2026-12-06, alpha)`.

The review was read-only: no repository file and no Tower record was changed.
Every command that ran is listed in §1.4. Anything not run is marked
**[not run]** and anything not confirmed is marked **[unverified]**.

Card criteria, quoted exactly:

- **c1** "Python, Rust, C, Zig, and Go core-library comparisons cover each applicable Jet Core domain with pinned official sources, same-program examples, declared exclusions, and current executable Jet evidence; unknowns remain explicit."
- **c2** "Every justified missing or weak API/domain has a selected Jet-style contract, safe beginner and explicit expert paths, an owning implementation card or ratifiable Tower ballot, and a named focused example/golden/tier proof; do not copy peer API spelling blindly."
- **c3** "Selected CoreLib breadth/depth gaps are integrated and proved on applicable execution tiers; matched required peer performance cells and metrics meet the strict gate or remain explicitly failing with an owning card. Static inventory or source inspection alone never closes this criterion."

This review takes `Docs/Audits/2026-12-05-corelib-peer-audit.md` (the "prior
audit") as its baseline and attacks it claim by claim. Where a claim holds, the
review keeps it with corrected evidence. Where it does not, the claim is
withdrawn.

---

## 0. Why every criterion is still open

1. **c1 has no executed Jet evidence.** The prior audit says so itself:
   "Nothing in this audit was executed by its author". It never ran the Core
   `#Test` sweep at O0/O1/O2 (the `core` profile, `Compiler/test.jet:767-838`).
   Its peer pins are already behind: Python 3.15.3 and Go 1.27.5 shipped after
   the 3.15.2 and 1.27.4 it pinned. Two of its four exclusions or unknowns are
   wrong (§4, rows A6 and A7).
2. **c2's gap routing points at closed cards.** The gaps were routed to
   #3548/#3549/#3550/#3551 and the examples to #3547. All five are **done**, and
   AGENTS.md forbids reopening a closed card. That leaves G1 and G2 with no
   owner and no ballot. G3 (mail) is not a gap at all: the owner retired
   every email ruling on 2026-10-30 ("Jet ships no email support", §1.3).
   Two open cards conflict with that retirement, #6874 (placement of mail and
   MIME parsing) and #6826 (outgoing app/auth mail); the conflict goes to the
   owner, not into a new Core API.
3. **c3 has no current measurement and no live owners.** The only perf numbers
   are in `Tools/Gauntlet/status.json`, generated 2026-09-03T01:09:28Z, which is
   historical. The loss owners in `Tools/Gauntlet/measurement-manifest.json`
   (`loss_owners`) name 11 cards: #2057, #2253, #2254, #2255, #2256, #2261,
   #2265, #2270, #2530, #2778 and #5086. `tower card show` reports **all 11 as
   done**. Under c3's own wording ("remain explicitly failing with an owning
   card"), every recorded loss currently has no owner.

---

## 1. Current state, grounded

### 1.1 Pipeline

The source-derived comparison mechanism already exists, and the prior audit did
not use it:

- `Tools/Agent/CoreSurfaceLedger.jet` reads the compiler's Core tables
  (`jet inspect structure --core --json`) and the recorded peer surfaces.
- It writes `.jet/reports/core-surface-ledger.json`, and `--check` rebuilds that
  report.
- Its header says: "The ledger is a report … coverage is a number it prints
  rather than a gate."

Recorded peer surfaces:

| Surface | Pinned at | Gap against #3559's pins |
|---|---|---|
| `Docs/Spec/Reference/python-surface.json` | `pythonVersion` **3.14.6** (its `generator` field names `Tools/Agent/python-surface-snapshot.py`, a path that was never tracked; the script lived at `scripts/agent/python-surface-snapshot.py` and was deleted in `2efc938b3db`, 2026-09-20) | one minor release behind 3.15.3 |
| `Docs/Spec/Reference/Surfaces/rust-surface.json` | rust-src **1.95.0** (2026-04-14) | 5 releases behind 1.100.1 |
| `Docs/Spec/Reference/Surfaces/go-surface.json` | **go1.26.4** | one minor release behind 1.27.5 |
| C (C23 + POSIX) | **none** | missing |
| Zig | **none** | missing |

`SURFACE_FILES` (`CoreSurfaceLedger.jet:192-203`) lists Rust, Go, Swift, Kotlin,
C#, TypeScript, Ruby, Elixir, Julia and R. C and Zig are not in it.

The scope rule maps peer packages to Jet containers, and some of those maps are
too narrow to see #3559's gaps:

- Go's `core.archive` container reads only `archive/zip`, `archive/tar`,
  `compress/gzip` and `compress/flate`. `compress/bzip2` and `compress/lzw`
  never enter the ledger.
- Go's `core.crypto` reads only `crypto`, `crypto/sha256`, `crypto/hmac` and
  `crypto/aes`. `crypto/mlkem`, `crypto/mldsa` and `crypto/hpke` never enter
  it.
- Go's `core.net.tls` reads `crypto/tls` and `crypto/x509`.

So the existing ledger cannot show G1 or G2 even in the peers it covers.

**Verdict for the pipeline (binding, §5):** c1's comparison lives in the ledger,
which is source-derived and re-checkable. A dated hand-written table cannot be
it. The audit document records findings only. Following I8 (one mechanism),
this review does not propose a second inventory format.

### 1.2 Domain census at HEAD (corrected)

Sources: `Compiler/Prelude/Core.rows`, which has 156 `module` rows, plus `rg`
over `Core/` and `Examples/`.

| Jet domain (module) | Exports (my count) | Core `#Test`s in the directory | Status vs prior audit |
|---|---|---|---|
| `core.compress` (`Core.rows:68`) | 0 (namespace) | Compress: 1 | — |
| `core.compress.gzip` (`:70`) | 15 | ″ | holds |
| `core.compress.zstd` (`:72`) | 12 | ″ | holds |
| `core.archive` (`:44`) | 28; `ArchiveError` = Malformed, Unsupported, Checksum, NotFound, Limit | Archive: 1 | holds |
| `core.crypto` / `.expert` (`:78`, `:80`) | 63 / 14 | Crypto: 187 | holds; **correction:** a private RFC 8554 LMS signature part exists (`Core/Crypto/LMS.jet:1-14`), not exported |
| `core.net.tls` (`Core/Net/TLS.jet`) | inside `core.net` (107) | Net: 99 | holds; lines moved (§1.3) |
| `core.files` (`:166`) | 161, including `MappedFile`, `MappedWrite`, `Advice`, `MapKind`, `FileLock` | Files: 42 | **prior mmap exclusion is false** |
| `core.context` (`:41`) | 0 (`exports { }`) | — | **prior "unknown" answered:** a namespace for `context.*` reads, ratified on #5025 (c12 verified) |
| `core.events` | — | — | prior audit wrote `core.event` |
| `core.sync` | SyncText/SyncMap (CRDT) | Sync: 0 | prior audit treated it as concurrency primitives; wrong |
| `core.mod` | **does not exist** | — | prior audit row withdrawn |
| `core.regex` | 29 | Regex: 9 | Pike VM, linear time (`Core/Regex/Regex.jet:23-33,50`); holds |
| `core.time` | — | — | host leaves only (`Core/Time/Time.jet:21-22`); bundled tzdb under `Core/Time/Tzdb/`; holds |
| `core.image` | 11 | Image: 18 | prior "still being proved" is stale; the golden matched on 3 tiers (§1.4) |
| `core.plugin` | — | Plugin: 0 | no Core `#Test`s, but package goldens exist under `Examples/Modules/Packages/`: `PluginDynamic.{out,case}`, `PluginFailure.{out,case}`, `SandboxMathKit.{out,case}`, plus `LibraryLoadable.out` and `LibraryLoadableCpp.out` (no `.case`); not run here, tiers **[unverified]** |

Other export counts (±1 drift from the prior audit): text 44, text.fmt 26,
args 70, collections 59, testing 37, db 39, term 51, data 111, process 54,
sys 120, http 154, watcher 22. Core `#Test` directories with **0** tests: Sync,
Reflect, Meta, Actor, Plugin. Those domains get no evidence from the `core`
profile on any tier; Plugin has package goldens instead (row above).

**Module names.** All new spellings below follow the ratified Core module map
in #6880 c3: `collections→collection`, `files→file`, `jobs→job`,
`tasks→task`, `units→unit`, `testing→test`, `args→cli`, `sync→replica`,
`tui→term.ui`. The compress, archive, crypto and net names are unchanged.

### 1.3 The three gaps, re-grounded

**G1: xz/LZMA (and bzip2) decode.**

- No Core source implements LZMA, LZMA2, xz or bzip2. `rg -i 'lzma|xz|bzip2' Core`
  matches only SPDX names and unrelated strings.
- **First-party demand exists, which the prior audit missed.** Jetpack's Nix
  binary-cache client parses all four Nix compressions
  (`Jetpack/Store/Source/Nar/NarInfo.jet:188-213`, `NixCompression` =
  Plain | Zstd | Xz | Bzip2). An absent `Compression:` field defaults to
  **bzip2** (`:198`).
- The client then refuses two of the four at
  `Jetpack/Store/Source/NixCache/NixClosureAdmission.jet:233-235`:
  `if compression == .Xz || compression == .Bzip2 { return Err(… .UnsupportedCompression, "Nix cache compression is not enabled for this admission path") }`.
- `Jetpack/Store/Tests/NixCache.jet:273-276` parses a narinfo whose URL is
  `nar/tool.nar.xz` and which has no `Compression:` field, and asserts it reads
  as bzip2, the format default.
- So Jet's own package manager already contains the same-program example c1
  asks for.
- Peers: Python ships `lzma` and `bz2`. Go ships `compress/bzip2` (decode
  only), with no xz. Zig 0.17.1 ships `std/compress/{lzma,lzma2,xz}`, with no
  bzip2. Rust std ships none.

**G1 corollary: the whole-buffer calls are bounded; the streaming doors are
not.** Two current rulings already fix the whole-buffer shape:
D-CORE-ARCHIVE-BOUND1=A (2026-09-24) gives `archive.decompress_bounded(…,
max_output_bytes:)` with a 67108864 cap and `ArchiveError.Limit`, while plain
`decompress` keeps `Unsupported`; D-CORE-CODECSTREAM1=A (2026-09-28) says "the
whole-buffer decompress calls keep their names, 64 MiB cap, and error enums…
one decoder serves both doors". The tree matches:

- `archive.decompress_bounded(data, max_output_bytes:)` is public
  (`Core/Archive/Archive.jet:208`).
- `gzip.decompress` is bounded: `priv C_OUTPUT_MAX: 67108864`
  (`Core/Compress/Gzip.jet:57`), and the member loop enforces "the remaining
  64 MiB decoded-output budget", returning `GzipFileError.Unsupported`
  (`:163-176`). `gzip.decoder()` is unbounded: it is `bounded_decoder(-1)`
  (`:361`, `:383-385`).
- `zstd.decompress` is bounded the same way (`bounded_decoder(C_OUTPUT_MAX,
  C_WINDOW_MAX)`, overflow → `ZstdFileError.Unsupported`,
  `Core/Compress/Zstd.jet:957-978`). The public streaming door exposes only a
  `max_window` parameter (`:1147,1221`) over `priv bounded_decoder(limit,
  max_window)` (`:1134`), so it has no output budget.

The real residue a new codec must not copy is therefore narrow: (a) the
streaming `decoder()`/`reader()` doors carry no output budget, and (b) an
exceeded budget is `Limit` in `core.archive` but `Unsupported` in the codecs.

**G2: post-quantum key exchange and signatures.**

- There is no ML-KEM, Kyber or ML-DSA code in `Core/` or `Compiler/JetRuntime/`.
- The TLS group policy is classical only. `Core/Net/TLS.jet:1530-1533`
  `policy_groups` returns `{wire.GROUP_X25519, wire.GROUP_SECP256R1, wire.GROUP_SECP384R1}`,
  and the constants are at `Core/Net/TLS/Wire.jet:153-155`. The prior audit's
  `TLS.jet:1226-1227` is stale.
- `TLSPeerIdentity` (`TLS.jet:182-188`) has **no negotiated-group field**, so
  the prior audit's "the peer-identity receipt reports the negotiated group" is
  **new public API, not existing behavior**.
- No group-selection API (`with_groups` or similar) exists on `ClientConfig`
  (`TLS.jet:46-61`). The prior audit's option "opt-in through a group list"
  therefore also invents surface.
- Peers:
  - Go 1.27.5 ships `crypto/mlkem`, `crypto/mldsa` and `crypto/hpke`. Its
    `crypto/tls/defaults.go` `curvePreferenceOrder` lists X25519MLKEM768,
    SecP256r1MLKEM768, SecP384r1MLKEM1024 and MLKEM1024 ahead of the classical
    groups. X25519MLKEM768 is on by default unless `GODEBUG=tlsmlkem=0`.
  - Zig 0.17.1 ships `std/crypto/{ml_kem,ml_dsa,hybrid_kem}.zig`. Its
    `tls/Client.zig:230-234` sends `x25519_ml_kem768` first in
    supported_groups.
  - Python's `ssl` gets the hybrid only through the linked OpenSSL (3.5+
    defaults) **[unverified on a 3.15.3 build]**.
  - Rust std ships none.
  - C23/POSIX: n/a.

**G3: mail (SMTP/MIME) is not a gap; it is a retired domain.** SMTP appears
only in port tables: `Core/Net/Net.jet:2494-2528,2857`, `Core/Net/URL.jet:876`,
`Core/Net/Syntax/URL.jet:133`. There is no `core.*mail*` module row, and
`Core/App` has no mail transport. That is the intended state, not a missing
API:

- D-EMAIL1, D-EMAIL-SMTP-SURFACE1, D-EMAIL-SMTP-CONFIG1 and
  D-EMAIL-DKIM-CONFIG1 once chose a native `core.email`. The owner **retired**
  all four on 2026-10-30. The pre-distillation spec records it
  (`git show 20be9d938a5:Docs/Spec/syntax-decisions.md`, lines 5794-5798):
  "Jet ships no email support… neither Core nor the runtime provides SMTP
  submission, MIME message composition, or DKIM signing."
- Commit `09d9a10da65` deleted the last email source, `Core/Email/Email.jet`
  (a seed-only bootstrap input), consistent with that ruling.
- The archived records are not visible to `tower decision list`, which reads
  only live decisions; `decision show ID` and `why.sqlite` reach them. An
  archived ruling binds until a successor or an explicit owner retirement
  replaces it, and here the owner retirement is itself the binding ruling.
- #6874 (placement of mail and MIME parsing) and #6826 (outgoing app/auth
  mail) both conflict with that retirement. The conflict is an owner question,
  routed through the #6874 review (`Docs/Audits/2026-12-14-mail-mime-parsing-review.md`,
  its Q1), not a placement choice this review can make.

### 1.4 Executed evidence (this session)

All runs used the installed a0.0.47 release.
Each example was a0.0.47's own copy (`git show b818104241:<path>`), run in
scratch with `jet run -O0|-O1|-O2 <file>` and its stdout compared byte-for-byte
with the `.out` golden.

| Example (a0.0.47 path) | O0 | O1 | O2 |
|---|---|---|---|
| Image golden (`core.image`) | match | match | match |
| Compress golden (gzip) | match | match | match |
| `Examples/Systems/Files/FilesMapViews.jet` | match | match | match |
| Archive golden | match | match | match |
| CompressZstdStream golden | match | match | match |
| CryptoSuite golden | match | match | match |
| Hash golden | match | match | match |
| DateTime golden | match | match | match |
| `Examples/Concurrency/DeadlineContext.jet` | rc=70, stdout and `.err.out` match | not run | rc=70, match |

Negative witnesses, run with `jet run - < probe` on a0.0.47:

| Probe | Result | Verdict |
|---|---|---|
| `use xz: core.compress.xz` | `Jet.UnknownCoreModule` (E1001). Why-text: "`core` is compiler-known in M10, and only the frozen core modules exist" | gap confirmed; **defect D2**: a milestone name leaks into user text. Still at HEAD in `CoreUnits.jet:291`, `Tests/UI/core_unknown_module.stderr:15` and `Tests/UI/StringSourceOwnership/private_string_source_path_is_not_importable.stderr:6`. The same label appears as ratification history in syntax-registry comments (note below) |
| `expert.mlkem768_keygen()` outside `#Unsafe` | E0510 `Jet.CryptoExpertNotAllowed` "requires an audited `#Unsafe` region" | **defect D1**: E0510 fires for an item that does not exist |
| the same inside `#Unsafe("crypto expert: probe")` | `Jet.UnknownCoreItem: core.crypto.expert has no item mlkem768_keygen` | gap confirmed |
| `expert.no_such_thing()` outside `#Unsafe` | E0510 | D1 confirmed for any name |

D2 is wider than user text. I7 forbids ratification history in source and
registries, and three registry comments carry the same milestone label:
`Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:183` ("M10: foreign
spellings…"), `Compiler/JetFoundation/Data/Syntax/MathLayout.jet:542` and
`Compiler/JetFoundation/Source/Registry/SyntaxRegistry.jet:77` (both "S51
(ratified M10): …"). W2 removes all of them in one change.

D1's root cause at HEAD:

- `sema_call_core_crypto_expert_gate` (`Compiler/JetSema/Source/Sema/Calls/Core.jet:252-269`)
  carries the comment "The call already resolved through the module's import,
  so the region is the remaining gate". That is false.
- Both callers run the gate *before* route resolution:
  `Sema/Expressions/CoreModuleMethods.jet:212` (the route is at `:230`) and
  `Sema/Calls/Direct.jet:1368` (the route is at `:1382`).
- As a result, a typo inside `core.crypto.expert` or `core.crypto.vault`
  produces a misleading "wrap it in `#Unsafe`" fix. If the user follows that
  fix, a later error shows the name was wrong all along.

**What this evidence does not prove:**

- These are release-compiler runs, not batch-compiler runs at HEAD. Since a47,
  `Core/Compress/Gzip.jet`, `Zstd.jet` and `Core/Image/Image.jet` changed by
  +513/−143 lines (`git diff --shortstat b818104241 HEAD -- <the three files>`).
- No dev compiler for HEAD was found, and building one is a heavy job that a
  read-only review must not start.
- The `core` profile, the golden profile, the ledger `--check` and every
  gauntlet cell are **[not run]**.
- c1's "current executable Jet evidence" is therefore *partially* met: release
  evidence exists for 9 domains on the tiers above, and HEAD evidence for none.

---

## 2. Strongest existing solutions (pinned 2026-12-14)

Pins: **Python 3.15.3** (2026-12-08), **Rust 1.100.1** (rustc 20ddd0171,
2026-11-25), **C23** (N3220) **+ POSIX.1-2024**, **Zig 0.17.1**, **Go 1.27.5**.
The prior audit's pins are superseded: Python 3.15.2 and Go 1.27.4.

| Domain | Strongest solution | Source | Takeaway for Jet |
|---|---|---|---|
| Bounded decompression | Go `compress/*`: every decoder is an `io.Reader`, so the caller bounds it with `io.LimitReader`. Python `lzma.LZMADecompressor.decompress(data, max_length)` plus `needs_input`. Zig `std.compress.xz.Decompress` over `std.Io.Reader`, with the caller-owned buffer giving the limit | https://pkg.go.dev/compress/bzip2 ; https://docs.python.org/3.15/library/lzma.html ; https://github.com/ziglang/zig/tree/0.17.1/lib/std/compress | The streaming-reader-with-limit shape is universal. Python's `max_length` matches Jet's existing `read_bytes(limit)` (`Gzip.jet:234`). Bomb safety belongs in **one** shared output budget, not in each codec |
| xz container | Tukaani xz file format 1.2.1 (CRC32/CRC64/SHA-256 checks, LZMA2 filter, BCJ filters) | https://tukaani.org/xz/xz-file-format.txt | Decode LZMA2 plus the integrity checks. BCJ and delta filters → `Unsupported` (Zig makes the same cut) |
| PQ KEM | FIPS 203 ML-KEM; Go `crypto/mlkem` (768/1024, `GenerateKey768`, `Encapsulate`/`Decapsulate`) | https://csrc.nist.gov/pubs/fips/203/final ; https://pkg.go.dev/crypto/mlkem | KAT vectors exist; a constant-time implementation is mandatory |
| PQ TLS | Go `crypto/tls` default X25519MLKEM768 with a GODEBUG off switch; Zig client sends it first | https://github.com/golang/go/blob/go1.27.5/src/crypto/tls/defaults.go ; https://github.com/ziglang/zig/blob/0.17.1/lib/std/crypto/tls/Client.zig ; draft-ietf-tls-ecdhe-mlkem | **Default-on with no API** is the strongest beginner path, because the hybrid can only add security. The expert path is a policy switch, not a primitive |
| PQ signatures | FIPS 204 ML-DSA (Go, Zig); RFC 8554 / SP 800-208 LMS (stateful) | https://csrc.nist.gov/pubs/fips/204/final ; RFC 8554 | Jet already has a private LMS part; a public ML-DSA is a separate API ballot |
| Memory-mapped files | Python `mmap`; Rust has none in std; Go has none in std | https://docs.python.org/3.15/library/mmap.html | Jet already ships `files.map` with typed windows. Not a gap |
| Deadlines/cancellation | Go `context.WithDeadline` | https://pkg.go.dev/context | Jet `#Deadline(1s) { … }` plus the `core.context` namespace already covers this |
| Mail | Python `smtplib`/`email`; Go `net/smtp` (frozen) | https://docs.python.org/3.15/library/smtplib.html ; https://pkg.go.dev/net/smtp | Comparison only. The owner retired Jet email support on 2026-10-30 (§1.3), so nothing is copied |

No peer API spelling is adopted. Every Jet contract in §3 uses shapes Jet
already ships (`decompress`/`decoder`/`reader`, `read_bytes(limit)`,
`ArchiveError`-style enums, the gated `core.crypto.expert` tier).

---

## 3. Unified architecture against I1–I9

### 3.1 G1: xz/LZMA decode (bzip2 secondary)

**Selected contract (ballot B-G1; new public modules):**

- `core.compress.xz` mirrors `core.compress.zstd`'s trio: `decompress(data)`,
  `decoder()` and `reader(input)` (a `Reader`), plus `decompress_file(src, dst)`
  and `decompress_text`. The error enum is shaped like `ZstdFileError`:
  Read | Write | Malformed | Unsupported | Checksum, plus `Limit` only if
  B-G0 residue (b) is ratified. That residue amends D-CORE-CODECSTREAM1's
  "keep their error enums"; without the amendment, an exceeded budget is
  `Unsupported`, as in gzip and zstd today.
- The prior audit's `Corrupt` spelling is rejected because Jet's vocabulary is
  `Malformed`.
- Decode only. An encoder is a separate ballot that nothing yet asks for: no
  same-program demand was found, and Nix publishes zstd.
- `core.compress.bzip2` uses the same shape, decode only, and is justified by
  the Nix default (`NarInfo.jet:198`). It is a separate option on the same
  ballot so the owner can take xz without bzip2.

**Precondition ballot B-G0: the streaming output budget and the overflow
error.** This is I8 and has to come before any new codec. It does **not**
re-open the whole-buffer shape, which two current rulings settle:
D-CORE-ARCHIVE-BOUND1=A (`decompress_bounded(…, max_output_bytes:)`, a
67108864 cap, `ArchiveError.Limit`; plain `decompress` keeps `Unsupported`)
and D-CORE-CODECSTREAM1=A ("the whole-buffer decompress calls keep their
names, 64 MiB cap, and error enums… one decoder serves both doors"). Every
codec, xz and bzip2 included, inherits that shape. The ballot covers only the
residue from §1.3:

- **(a) An output budget on the streaming doors.**
  - Option A (recommended): every codec's `decoder()` and `reader()` accept
    the same optional output budget, spelled like the existing
    `max_output_bytes:`. The private `bounded_decoder(limit)` that already
    serves the whole-buffer door becomes reachable; this carries out "one
    decoder serves both doors" rather than adding a mechanism.
  - Option B: no streaming budget; streaming callers bound with
    `read_bytes(limit)` as they do today. This matches Go and Python. The
    one-call `decompress` stays bounded at 64 MiB under either option.
- **(b) One overflow error variant.** Today an exceeded budget is
  `ArchiveError.Limit` in `core.archive` but `Unsupported` in gzip and zstd.
  - Option A: the codecs gain `Limit`, so the overflow reads the same
    everywhere. This **amends** D-CORE-CODECSTREAM1's "keep their error
    enums" and must be balloted as an amendment of that ruling.
  - Option B: keep `Unsupported` in the codecs, as ruled; xz and bzip2
    follow it.
- Edge cases the ballot must decide:
  - Whether the streaming budget has a default, and its value.
  - Whether `max_window` (zstd) stays a separate knob. It bounds memory, not
    output, so the recommendation is to keep it.

**Beginner path:** `xz.decompress(bytes)` returns `Ok(bytes)` or a typed error.
**Expert path:** `xz.reader(^input, max_output_bytes: n)` streams under an
explicit budget.

Invariants:

- **I1:** safe Jet only. There is no FFI to liblzma (I6 forbids an external
  dependency without an owner decision anyway).
- **I9:** one implementation in Core, run on O0/O1/O2/web by the same `#Test`s.

**First dogfood:** delete the `.Xz` arm of the refusal at
`NixClosureAdmission.jet:233-235`, and the `.Bzip2` arm if bzip2 lands, then
route `store_nix_read_nar` through the new reader.

### 3.2 G2: post-quantum hybrid key exchange in TLS

**Ballot B-G2.** The direction is already ruled. D-PQCRYPTO1=A (2026-06-28,
current): "Agility seam now, PQ algorithms later… opaque algorithm tier rather
than exposing raw algorithm names… ML-KEM slots in when ready. User call sites
never change." Option A carries out that ruling, so the ballot covers only its
two new public surfaces (the negotiated-group field and the off switch);
Option B is an amendment of the ruling.

- **Option A (recommended, minimal under I8, carries out D-PQCRYPTO1): hybrid
  by default, no new primitive API.**
  - `policy_groups` puts X25519MLKEM768 ahead of the classical groups and keeps
    those groups as fallback.
  - ML-KEM-768 lives in a private Core source part, the same pattern as
    `Core/Crypto/LMS.jet`.
  - `TLSPeerIdentity` gains a read-only negotiated-group field so programs and
    tests can observe which group was used. That field and the off switch
    below are the only new public surface, and the only part of Option A that
    needs the ballot.
- **Option B:** Option A plus `core.crypto.expert` `mlkem768_*` (KEM) and
  `mldsa65_*` (signature). Exposing raw algorithm names **amends**
  D-PQCRYPTO1, and the option must say so on the ballot. Its gate is not
  settled here: D-UNSAFE-SCOPE1=A (ratified 2026-12-14) renames Unsafe to Raw
  and deletes the function-site marker, and what gates `core.crypto.expert`
  is the open question of the drafted ballot D-CRYPTO-EXPERT-GATE1. Option B
  waits for that ballot. It is justified only if a same-program workload needs
  raw KEM, such as HPKE or MLS. None was found.
- **Option C:** opt-in only through a new `ClientConfig` policy field. This
  weakens the beginner default and adds a knob, so it is rejected unless
  interoperability evidence demands it.
- Every option needs an off switch for broken middleboxes. In Option A, a
  `ClientConfig` policy value, analogous to Go's `tlsmlkem=0`, is itself new
  API and must be on the same ballot.

Attack points the implementation must carry as criteria:

1. The ClientHello grows by about 1.2 KB of key share. It must survive a
   HelloRetryRequest and a server that knows only classical groups. Fixtures:
   server-forced HRR, classical-only server, and a server that knows only the
   hybrid group.
2. Decapsulation must be constant-time, following `Docs/Spec/Reference/constant-time.md`.
   Implicit rejection is required by FIPS 203 §6.3.
3. FIPS 203 known-answer vectors as Core `#Test`s, run on all tiers.
4. A handshake perf cell against Go (`crypto/tls`, hybrid default) and Rust
   (rustls is not std, so a declared exclusion or a non-std peer row is an
   owner choice). The cell either stays under the gate or is recorded as
   failing with an open owner (§5.4).
5. DTLS (`Core/Net/DTLS.jet`) is declared out of scope or included
   explicitly. The review cannot see which, so this is an open question for
   the ballot.

### 3.3 G3: mail

There is no new card, no new ballot and no new Core API from this review. The
owner retired Jet email support on 2026-10-30 (§1.3). #6874 and #6826 conflict
with that retirement; the #6874 review
(`Docs/Audits/2026-12-14-mail-mime-parsing-review.md`) routes the conflict to
the owner. This review only adds the c1 comparison rows (Python
`smtplib`/`email`, Go `net/smtp`) as declared exclusions under that ruling.

### 3.4 Comparison mechanism (c1)

Extend the existing ledger instead of the audit table:

- Add `Surfaces/c-surface.json` (C23 N3220 headers plus POSIX.1-2024 function
  index) and `Surfaces/zig-surface.json` (Zig 0.17.1 `lib/std` public decls).
- Refresh Go to 1.27.5, Rust to 1.100.1 and Python to 3.15.3.
- Widen container package maps so `compress/bzip2`, `compress/lzw`,
  `crypto/mlkem`, `crypto/mldsa` and `crypto/hpke` are counted: either mapped
  to a container or put in `excludedDeclarations` with a reason.

A new peer surface in the ledger is tooling, not public Jet API, so no owner
gate is needed. It needs a Jet tool owner card filed by the orchestrator.

---

## 4. Attack matrix (prior-audit claims and this review's own)

| # | Claim | Attack | Result |
|---|---|---|---|
| A1 | G1: Jet lacks xz/LZMA/bzip2 decode | `rg` over Core finds no codec; the E1001 probe confirms | **Kept.** Strengthened by the Jetpack refusal (`NixClosureAdmission.jet:233`) |
| A2 | G1 fix: an `XzError` with `Corrupt`/`Limit` | Jet's codec enums use `Malformed`; whole-buffer `decompress` is already capped at 64 MiB with `Unsupported` (D-CORE-CODECSTREAM1=A), only the streaming doors are unbounded, and `Limit` exists only in `ArchiveError` | **Corrected.** Contract in §3.1; `Limit` in a codec enum needs B-G0 (b), an amendment; B-G0 comes first |
| A3 | G2: no PQ KEM or signature in Jet | Private LMS exists (`LMS.jet`) | **Corrected.** No public PQ, and no ML-KEM anywhere |
| A4 | G2: Go/Zig default hybrid "[unverified]" | Read `defaults.go` and `Client.zig:230-234` at the pinned tags | **Resolved: true** |
| A5 | G2: "receipt reports the negotiated group"; "opt-in via group list" | `TLSPeerIdentity` (`:182-188`) and `ClientConfig` (`:46-61`) have neither | **Withdrawn as current state.** Both are new API, ballot B-G2 |
| A6 | Exclusion: mmap not offered | `core.files` exports `MappedFile`/`MappedWrite`/`Advice`/`MapKind`; three goldens dated 2026-12-04 | **Withdrawn.** Jet covers it; the FilesMapViews golden matched on 3 tiers |
| A7 | Unknown: Go `context` equivalent | `#Deadline`, `core.context` (#5025 c12), `Examples/Concurrency/Context/` | **Resolved** |
| A8 | Exclusions: frozendict/sentinel, difflib, tkinter, Annex K | No same-program Jet demand found; tkinter is covered by `core.ui`/`term`; Annex K is C-only bounds-checked API that safe Jet makes unnecessary | **Kept as declared exclusions**, re-dated to the 3.15.3 pin |
| A9 | Exclusion: SIMD | Go `simd` is still `goexperiment.simd`; Jet SIMD shipped through #2261 (done) | **Kept, with a corrected reason** (peer side is experimental, not "absent") |
| A10 | Modules `core.mod`, `core.event`; `core.sync` = concurrency | No `core.mod` row; the module is `core.events`; `core.sync` is a CRDT | **Withdrawn / corrected** |
| A11 | Regex is linear-time | `Regex.jet:23-33,50` Pike VM | **Kept** |
| A12 | `Int` never overflows | `spec.md:4893-4895`; `Tests/Cases/DefinedBehavior/int_never_overflows.case` | **Kept** (it covers C23 `<stdckdint.h>`) |
| A13 | Proof: `--profile golden --filter <Domain>/` | That profile exists, but the per-tier Core proof is the `core` profile (`test.jet:767-838`) | **Corrected.** Both are required (§5.3) |
| A14 | Perf table | `status.json` dated 2026-09-03; all 11 `loss_owners` cards are closed | **Withdrawn as evidence**; re-measure and re-own (§5.4) |
| A15 | Gaps routed to #3548–#3551 | All done; closed cards cannot be reopened | **Withdrawn.** Re-route per §5.4/§5.5 |
| A16 | This review: "the ledger is the comparison" | The ledger prints coverage and is not a gate; C and Zig are absent; scope maps hide G1/G2 | **Holds with conditions.** c1 closes only once the ledger includes all five peers at the pins and `--check` passes on a batch compiler |
| A17 | This review: "default-on hybrid is safe" | Middlebox and HRR failure risk; the cost to the classical-only path is one extra round trip | **Holds with conditions.** Needs an off switch on the ballot and the fixtures in §3.2.1 |
| A18 | This review: "bzip2 is justified" | Only by the Nix narinfo default; modern Nix caches publish zstd/xz **[unverified: share of bzip2 objects on cache.nixos.org]** | **Weak.** Separate ballot option so it can be dropped |
| A19 | AGENTS.md's close gate names a `guards` profile of `jet test Compiler` | `Compiler/package.jet:108-162` has no `guards` profile; `Tools/Agent/Land.jet:57` runs `jet test Tests/Guards` | **Contract/doc mismatch.** Owner card (AGENTS.md is owner text); this review uses `jet test Tests/Guards` |
| A20 | Domains with 0 Core `#Test`s (Sync, Reflect, Meta, Actor, Plugin) have tier evidence | The `core` profile gives them nothing. `core.plugin` does have package goldens (`PluginDynamic`, `PluginFailure` and `SandboxMathKit` with `.out` and `.case`; `LibraryLoadable` and `LibraryLoadableCpp` with `.out` only), but none was run here | **Open.** Plugin tiers unverified; Sync, Reflect, Meta and Actor have no evidence. c1 unknowns, listed in §5.6 |

---

## 5. Verdict and binding cutover

**Verdict:**

- **c1 stays open.** It closes when the ledger includes all five peers at the
  §2 pins, widened per §3.4, and the §5.3 runs pass on a batch compiler.
- **c2 stays open.** It needs ballots B-G0, B-G1 and B-G2 ratified and owner
  cards filed. G3 is not a gap under the 2026-10-30 email retirement; its
  conflict with #6874/#6826 goes to the owner (§3.3).
- **c3 stays open.** It needs the ratified gaps landed with proof on each
  tier, and losses re-measured with open owners.
- D1 and D2 are independent defects that can land now.

### 5.1 Files (binding, disjoint per worker)

| Worker | Files (exclusive) | Gate |
|---|---|---|
| W1 (D1) | `Compiler/JetSema/Source/Sema/Calls/Core.jet` (its `use` block plus `:252-269`); **new** `Tests/UI/crypto_expert_unknown_item.jet` and `.stderr`; **new** `Tests/UI/crypto_vault_unknown_item.jet` and `.stderr` | none, can land now; order against #6445 in §5.7 |
| W2 (D2) | `Compiler/JetDriver/Source/Driver/Loader/CoreUnits.jet:291`; `Tests/UI/core_unknown_module.stderr:15`; `Tests/UI/StringSourceOwnership/private_string_source_path_is_not_importable.stderr:6`; the comment lines `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:183`, `Compiler/JetFoundation/Data/Syntax/MathLayout.jet:542` and `Compiler/JetFoundation/Source/Registry/SyntaxRegistry.jet:77` | none |
| W3 (ledger) | `Tools/Agent/CoreSurfaceLedger.jet:188-203` (`SURFACE_FILES`) plus its container maps; **new** `Docs/Spec/Reference/Surfaces/c-surface.json`, `zig-surface.json`; refresh `Surfaces/go-surface.json`, `Surfaces/rust-surface.json`, `Docs/Spec/Reference/python-surface.json`; **new** Jet generator under `Tools/Agent/` for the Python surface (the `generator` field names `Tools/Agent/python-surface-snapshot.py`, which was never tracked; the old script at `scripts/agent/python-surface-snapshot.py` was deleted in `2efc938b3db`), with the `generator` field updated to name the new Jet tool | orchestrator files the owner card; order against #6445 in §5.7 |
| W4 (G1) | **new** `Core/Compress/Xz.jet` (and `Core/Compress/Bzip2.jet` if chosen); `Compiler/Prelude/Core.rows` (new rows after `:72`); `Compiler/Prelude/CoreSourceParts.tsv` if a private part is added; `Examples/Systems/Compress.jet` and `.out` (a new xz decode and typed-error section in the existing core.compress overview, so xz has one golden home beside gzip and zstd); **new** `Tests/Conformance/Corpus/Core/Compress/` xz rows plus a bomb fixture; the streaming-budget cutover in `Gzip.jet` and `Zstd.jet` **if** B-G0 (a) = A, and the `Limit` variant in their error enums **if** B-G0 (b) = A | after B-G0 and B-G1; order against #6445 in §5.7 |
| W5 (G1 dogfood) | `Jetpack/Store/Source/NixCache/NixClosureAdmission.jet:233-235` and `store_nix_read_nar` (`:423-`); `Jetpack/Store/Tests/NixCache.jet` | after W4 lands |
| W6 (G2) | **new** private part `Core/Crypto/MLKEM.jet` (plus a `CoreSourceParts.tsv` row); `Core/Net/TLS/Wire.jet:153-155` (hybrid group constant); `Core/Net/TLS.jet:1530-1533` (`policy_groups`), `:182-188` (`TLSPeerIdentity` field), the key-share paths in `Core/Net/TLS/Client13.jet` and `Server13.jet`; FIPS 203 KATs under `Core/Crypto/Tests/`; **new** golden `Examples/Network/` TLS hybrid example and `.out`; **new** gauntlet handshake entry under `Tools/Gauntlet/Entries/` | after B-G2 |
| W7 (perf re-own) | `Tools/Gauntlet/measurement-manifest.json` (`loss_owners` only) | after the orchestrator names open owners |

W1 and W2 share no file and can run in one worktree. W4/W5 and W6 are
disjoint. W3 is tooling-only. W7 touches a single JSON key that no other
worker touches.

### 5.2 Worker briefs

**W1: E0510 must not mask an unknown item.**

Sequencing against the drafted ballot D-CRYPTO-EXPERT-GATE1: its Option A
gates the raw algorithms by module import and drops the E0510 region rule.
Unknown-item-first is correct under every option of that ballot, so W1 lands
independently and does not wait for it. The new snapshots therefore must not
name or quote the region marker, which the Unsafe→Raw cutover of
D-UNSAFE-SCOPE1=A renames.

1. In `Compiler/JetSema/Source/Sema/Calls/Core.jet`, import
   `core_module_has_member` from JetFoundation's `CoreModules` (defined at
   `Compiler/JetFoundation/Source/Registry/CoreModules.jet:68`). Sibling
   `Calls/Static.jet:77` already imports it.
2. In `sema_call_core_crypto_expert_gate` (`:258`), after the
   `unsafe_depth` check, return `false` when
   `!core_module_has_member(module_name, member)`. Unknown items then fall
   through to the route's `UnknownCoreItem`.
3. Rewrite the comment at `:255-256` to state the real order.
4. New UI snapshots (no card numbers inside, and no region-marker spelling in
   their names or expected text):
   - `expert.no_such_thing()` called outside any gated region expects
     `Jet.UnknownCoreItem`.
   - The `vault` twin expects the same.
5. W1 must not change the existing `Tests/UI/crypto_expert_*_e0510_precedence.*`
   snapshots. The Unsafe→Raw cutover rewrites them later, under its own card.

Verify, on a batch compiler from
`jet build --profile dev Compiler -- --rebuild-core` (heavy, under the `mkdir`
lock):

- `jet test Compiler --profile ui --filter crypto_expert`
- `jet test Compiler --profile ui --filter crypto_vault`
- `jet test Compiler --profile ui --filter crypto_argon2id`
- `jet check --keep-going`
- `jet test Tests/Guards`

**W2: drop "M10" from E1001 and the registry comments.**

1. Change the Why at `CoreUnits.jet:291` to a milestone-free statement.
   Suggested: "`core` modules are compiler-known, and only the listed core
   modules exist".
2. Update both `.stderr` lines.
3. Rewrite the three registry comments (`EffectsSurface.jet:183`,
   `MathLayout.jet:542`, `SyntaxRegistry.jet:77`) to say what the rows are,
   with no milestone or ratification label (I7).
4. `git grep -n -E '(in|ratified) M10|/// M10:' -- Compiler Tests/UI` must
   print nothing. (A bare `M10` also matches SVG path data in
   `Compiler/JetCanvas` and POSIX TZ rules in `Core/Time`; those are not
   milestone labels.)

Verify: `jet test Compiler --profile ui --filter core_unknown_module`,
`jet test Compiler --profile ui --filter private_string_source_path`,
`jet check --keep-going` and `jet test Tests/Guards`.

**W3: five-peer ledger.**

1. Generate the C and Zig surfaces from primary sources: N3220 and the POSIX
   2024 index, and Zig `lib/std` at tag 0.17.1. Use the same schema keys as
   `go-surface.json`: `language`, `runtime`, `scopeRule`, `sourceKind`,
   `containers{packages, operations, present, excludedDeclarations}`,
   `totals`, `officialReferences`.
2. Re-pin Go, Rust and Python.
3. Map or explicitly exclude `compress/bzip2`, `compress/lzw`,
   `crypto/mlkem`, `crypto/mldsa`, `crypto/hpke`, `std.compress.{lzma,lzma2,xz}`
   and `std.crypto.{ml_kem,ml_dsa,hybrid_kem}`.
4. Write the Python surface generator in Jet under `Tools/Agent/`, as the
   AGENTS.md tooling rule requires, and point `python-surface.json`'s
   `generator` field at it. The field names `Tools/Agent/python-surface-snapshot.py`,
   a path that was never tracked; the script it describes lived at
   `scripts/agent/python-surface-snapshot.py` until `2efc938b3db` deleted it.
   Under the Greenfield rule, Jet tooling stays in Jet; any non-Jet helper
   needs a Jet twin (`Tools/Agent/ScriptPairing.jet`).

Verify: `jet check --keep-going`, `jet test Tests/Guards`,
`jet Tools/Agent/ScriptPairing.jet` and
`jet Tools/Agent/CoreSurfaceLedger.jet --check` (writes only under
`.jet/reports/`).

**W4: xz decode (after the ballots).**

1. Implement Tukaani format 1.2.1 decoding with the LZMA2 filter and
   CRC32/CRC64/SHA-256 checks, using the shape from §3.1. Report BCJ/delta
   filters as `Unsupported`.
2. Core `#Test`s cover:
   - empty stream
   - multi-block and multi-stream input
   - padding
   - each check type
   - truncation at every byte of a small file → `Malformed`
   - flipped check → `Checksum`
   - bomb → `Limit` if B-G0 (b) = A, otherwise `Unsupported` (the ruled
     codec overflow error)
3. The golden prints its own decoded output (I5). It is a new xz section in
   `Examples/Systems/Compress.jet`, the core.compress overview that already
   shows gzip and zstd round trips and typed errors, with the `.out`
   regenerated from the run. No separate xz example file.

Verify:

- `jet test Compiler --profile core --filter Core/Compress` (all three tiers)
- `jet test Compiler --profile golden --filter Systems/Compress`
- `jet run -O0|-O1|-O2 Examples/Systems/Compress.jet`, diffed with `.out`
- the web-tier run of the same golden, through the golden profile's web leg
- `jet check --keep-going`
- `jet test Tests/Guards`
- a gauntlet cell: xz decode against Python `lzma` and Zig `std.compress.xz`
  (the required peers that have it). It must meet the gate or be recorded as
  failing with an open owner.

**W5: Jetpack consumes it.**

1. Remove the refusal arm for each codec that landed.
2. Add a `.nar.xz` admission test with a real xz fixture.

Verify: the Jetpack engine row via
`jet test Compiler --profile packages --filter NixCache`, then
`jet check --keep-going`.

**W6: hybrid TLS (after B-G2).** Implement §3.2 with its five attack-point
criteria.

Verify:

- `jet test Compiler --profile core --filter Core/Crypto`
- `jet test Compiler --profile core --filter Core/Net`
- the TLS golden on O0/O1/O2
- the HRR / classical-only / hybrid-only fixtures
- the constant-time review per `Docs/Spec/Reference/constant-time.md`
- the handshake gauntlet cell against Go
- `jet check --keep-going`
- `jet test Tests/Guards`

**W7:** replace each closed card in `loss_owners` with the open owner the
orchestrator assigns. Verify the gauntlet publication fixtures with that
entry's checker, `jet Tools/Gauntlet/Entries/RunPublication/check.jet`
(invocation inferred from the entry layout **[not run]**).

### 5.3 Acceptance proof for #3559

Every item runs on one batch compiler, and the compiler identity is recorded.

1. `jet test Compiler --profile core` at O0/O1/O2 over every Core domain in
   §1.2.
2. `jet test Compiler --profile golden --filter <Domain>/` for each domain row
   that has goldens, including the web leg where it applies.
3. `jet Tools/Agent/CoreSurfaceLedger.jet --check` with five peers at the §2
   pins.
4. W4 and W6 feature proofs per tier, plus their gauntlet cells.
5. A one-round gauntlet re-measure of the entries behind `loss_owners`. Every
   loss names an open owner.
6. `jet check --keep-going` and `jet test Tests/Guards`, with zero new failures
   against the last full-suite baseline.

### 5.4 Rows to add to the card (orchestrator only; workers never write Tower)

- c1 evidence row: the ledger with five peers at the pins (W3) plus the §5.3
  steps 1–2 runs.
- c2 rows: B-G0, B-G1 and B-G2 ballot links; G3: a note that the 2026-10-30
  email retirement makes mail a declared exclusion, with the #6874/#6826
  conflict routed to the owner (§3.3).
- c3 rows:
  - the W4 and W6 proofs and their gauntlet cells
  - "every `measurement-manifest.json` `loss_owners` card is open" (W7)
  - the losses from the 2026-09 snapshot that have no root owner (time.script
    and notebook from Tzreport, files.script from Bulkrename,
    files.orchestration from Procpipe) → criteria on #6756 c3 (loss census by
    root), with Core speed pairs on #6957
- Side defects:
  - D1 and D2 go as new narrow cards, or as criteria on the owning
    diagnostics card the orchestrator selects.
  - A19 (the guards-profile mismatch) goes as an owner card, because AGENTS.md
    is owner text.

### 5.5 Owner ballots

| Ballot | Question | Recommended |
|---|---|---|
| B-G0 | Residue of the ruled bounded-decode shape (D-CORE-ARCHIVE-BOUND1=A, D-CORE-CODECSTREAM1=A): (a) an output budget on streaming `decoder()`/`reader()`; (b) one overflow variant, `Limit` vs `Unsupported`, where (b) A amends D-CORE-CODECSTREAM1 (§3.1) | (a) A; (b) owner choice, balloted as an amendment |
| B-G1 | New `core.compress.xz` (decode-only); separately, `core.compress.bzip2` | xz yes; bzip2 only if Nix bzip2 objects are measured as material |
| B-G2 | The two new public surfaces of D-PQCRYPTO1=A's hybrid TLS default (negotiated-group field, off switch), DTLS scope; Option B amends D-PQCRYPTO1 and waits for D-CRYPTO-EXPERT-GATE1 | A, with the off switch |

### 5.6 Explicit unknowns (c1)

- HEAD batch-compiler tier results for every domain. Only a0.0.47 was run.
- O1 for DeadlineContext was not run.
- Python 3.15.3 `ssl` hybrid-group default with its bundled OpenSSL.
- Share of xz and bzip2 objects on cache.nixos.org.
- Tier evidence for Sync, Reflect, Meta and Actor, which have zero Core
  `#Test`s and no goldens found here, and for Plugin, whose package goldens
  (§1.2) were not run.
- Whether DTLS should carry the hybrid group.
- Every perf ratio after 2026-09-03.

### 5.7 Sequencing against the web-layer move (file collisions)

The web-layer move (#6445, `Docs/Audits/2026-12-14-web-leaves-core-review.md`)
edits four paths this review's workers also own. Concurrent writers need
disjoint paths, so the orchestrator orders them:

- **W1 vs the move's W2: `Compiler/JetSema/Source/Sema/Calls/Core.jet`.**
  W1 edits the `use` block and `:252-269`; the move's W2 edits the
  `core.web` route near `:1545`. The hunks are disjoint, but the file is one
  path. **W1 lands first**: it needs no ballot, while the move waits on its
  owner ballot B-1. If the move's batch is already running, W1 waits for it
  and rebases.
- **W3 vs the move's W9 and W7: `Tools/Agent/CoreSurfaceLedger.jet` and
  `Docs/Spec/Reference/Surfaces/*.json`.** W3 edits `SURFACE_FILES`
  (`:188-203`) and the container maps, and regenerates `go-surface.json` and
  `rust-surface.json`. The move's W9 deletes the `core.web` entries in the
  same ledger file (`:292`, `:1768`, `:5776`), and its W7 removes the one
  `core.web` hit in each of the ten surface JSONs (csharp, elixir, go, js,
  julia, kotlin, r, ruby, rust, swift). **W3 lands first**, so the move
  deletes `core.web` from the regenerated files once. If the move lands
  first, W3's container maps and generators must not bring a `core.web`
  container back. Never run them concurrently.
- **W4 vs the move's W6: `Compiler/Prelude/Core.rows`.** W4 adds rows after
  `:72` (`core.compress.zstd`); the move's W6 deletes the `core.web` rows
  (`:316-341`). Never concurrently; whichever lands second rebases its row
  edits and re-runs the Core-table build.
- W2, W5 and W6 share no path with the move. No path here is shared with the
  encoding review (#6877) or the notebook review (#6922) of the same date.

### 5.8 Scratch evidence disposal

The peer HTML, `cards.json`, the Core export dump, the example copies and their
outputs were kept in scratch outside the repo. They are deleted after this file
is written, so that this file is the single record. Their results are
transcribed in §1.4 and §2.
