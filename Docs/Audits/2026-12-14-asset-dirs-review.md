# Asset folders as types (`#Dir`): whole-mechanism design review

Date: 2026-12-14
Card: #7025, criterion c1 (proposal item P30 of the 2026-11-24 greenfield-language proposal, and attack C43 of that proposal's review; both are uncommitted local proposal notes, not files in the tree)
Checkout read: `dev` at `743ace5c7a0` ("Batch-21 …"), with no uncommitted changes
Basis: static reading. Each claim cites a file and line read at this checkout. The only executed evidence is the two `$program`/`#program` probes in §4 row 27, run with a dev Batch-21 build (`a0.0.47-dev`) as `jet run -` from stdin. Peer facts come from the cited public documentation, which was not re-fetched for this review.
Earlier reviews: `Docs/Audits/2026-12-05-asset-dir-values-design-review.md`, `2026-12-11-dir-assets-design-review.md` and `2026-12-12-dir-asset-folders-design-review.md`. The 12-12 review gave a PASS at `13794c6afef` with hardening items H1–H5 and ballots B1–B4.

## 0. Why c1 is still open, and what this review changes

Criterion c1 asks for four things: an audit that attacks the whole mechanism, names every place the same fact lives, gives the cutover list and the copies it deletes, and passes. It also requires that **every gap becomes a row on the card or a ballot**. The 12-12 review found gaps H1–H5 and B1–B4. None of them became a card row or a Tower decision: the card holds only c1–c4, and no decision links to it. So c1 fails on that clause, not on its analysis.

`git diff 13794c6afef 743ace5c7a0` shows no change to `AssetDirs.jet`, `BuildAdapter.jet`, driver `ComptimeInputs.jet`, `InspectBuild.jet`, `BuildWeb.jet`, `Request.jet` or sema `Calls/ComptimeInputs.jet`. H1 and H2 therefore remain live. The 12-12 review also missed six defects, covered in §4:

- an identifier law that differs from the lexer's, and depends on the OS;
- an example that teaches a brittle pattern;
- an O(N²) collision scan;
- a stat race with editors;
- a wall of names in E0302;
- a second, unregistered spelling.

This review replaces the 12-12 one as the c1 audit of record. Its §5 gives the rows and ballots to file.

## 1. Current state, grounded

### 1.1 The pipeline

| Stage | Where | What it does |
|---|---|---|
| Marker registry | `Compiler/Prelude/Markers.jet:616-630` | `Dir: struct { path: String, impl Marker { sites: [.Expression] } }`. The doc comment says the path is read from this file's directory. |
| Name constant | `Compiler/JetFoundation/Source/Policy/MarkerNames.jet:32` | `MARKER_DIR: "Dir"` |
| Refusal tag | `Compiler/JetFoundation/Source/AST/Expressions.jet:15` | `AST_TAG_DIR_REFUSED: "__jet_dir_refused"` |
| Parse | `Compiler/JetParser/Source/Parser/Expressions.jet:1535-1543` | A special arm keyed on the spelled name `"Dir"`. When `(` follows, it builds `ast_add_expr_tainted(inner, "Dir")`. Unlike the generic marker path at :1548, it does not require `(` to be adjacent. |
| Format | `Compiler/JetParser/Source/Formatter/Expressions.jet:2386-2396` | `joined: fact == MARKER_DIR && … == .Paren`, so it prints `#Dir(` joined to the name |
| Load order | `Compiler/JetDriver/Source/Driver/Loader.jet:353-365` | `jet_driver_attach_app_missing_assets` runs at :353, then `fill_line_starts`, `collect_source_files` and `expand_imported_marker_groups`, then `jet_driver_expand_asset_dirs` at :363-365 (failed stage Load) |
| Site scan | `Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet:58-84` | Scans every `.Tainted` expression row tagged `MARKER_DIR` in each module. The base is `jet_driver_parent_path(jet_driver_comptime_physical_file(request, unit.path))`. |
| Argument law | `AssetDirs.jet:92-116` | A non-literal is E0957. The path law runs through `sema_comptime_input_named` / `sema_comptime_input_path_law`. `toolchain:` is E0957, and so are the glob characters `* ? [ ] { }`. `""` and `"."` both mean the whole folder (`**`). |
| Resolve | `AssetDirs.jet:121-138` | `jet_driver_build_checked_path`. A missing folder records an empty-digest glob and gives E0955. **`.Err` gives E0955 and records nothing.** A file target records `[folder]` and gives E0955. |
| Walk | `AssetDirs.jet:139-149` → `Compiler/JetDriver/Source/Driver/BuildAdapter.jet:1164-1197` | Sorted, never follows links, skips dotfiles, depth 64, at most 65,536 entries (`BuildAdapter.jet:1038-1044`). **A walk failure returns and records nothing.** On success the walk sorts and calls `jet_driver_comptime_glob_record`. |
| Host listing | `Compiler/JetCLI/Source/CLI/Request.jet:2569-2577` | `list_dir`, then `stat` on each entry. A symlink or special file counts as neither a file nor a folder. **Any stat error on any entry fails the whole listing.** |
| Value build | `AssetDirs.jet:153-234` | Builds a nested named tuple. Each leaf is the `String` literal `"{prefix}{member}"`, marked `AST_NODE_GENERATED` (:209-210). Collisions are found by a linear scan over `taken` (:221-227). An empty folder is E0458. The site is replaced with `ast_replace_expr`. |
| Field names | `AssetDirs.jet:241-275` | An ASCII fold. A non-ASCII scalar acts as a separator. Words split at lower or digit → upper, are lowercased and joined with `_`. The name is refused when empty, when it starts with a digit, or when it is in `KEYWORD_NAMES`. |
| Sema leftovers | `Compiler/JetSema/Source/Sema/Expressions.jet:760-775`, `Statements.jet:1570-1579`, `Registration/UserTemplates.jet:2060` | Three special cases: the refused tag gives None, an unexpanded Dir gives E0955 ("can't read its folder here", in two copies), and templates skip both tags |
| Missing member | `Compiler/JetSema/Source/Sema/Expressions/Places.jet:398-411` | E0302. It does a linear lookup and lists **every** member (`declared.join(", ")`). There is no suggestion and no `#Dir` provenance. |
| Typing | `Compiler/JetSema/Source/Sema/TypeRelations.jet:1097-1127` | Records convert only when they have the same member set; reordering is allowed. There is no width subtyping. |
| Input record | `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:163-180, 312-315` | The members digest is sha256 of the sorted names joined by `\n`. The glob row is `"{base_dir}/{glob}"`, and its membership comes from `jet_driver_build_find` (`BuildAdapter.jet:1199-1266`), which applies the same dotfile and missing/file rules. |
| Lock | `Compiler/JetCLI/Source/CLI/InspectBuild.jet:1082-1094`, `Jetpack/PackageModel/Source/Lock/Verify.jet:199-231` | `jet_cli_lock_comptime_inputs` returns early `if locked`. Under `--locked`, `pkg_lock_record_generated_inputs_given_presence` checks only the `.jet/generated/` rows: "the rows of the files a compile read are the compile's own". **`--locked` never checks `#Dir`, `embed_*` or `find` rows.** |
| Dev watch | `Compiler/JetCLI/Source/CLI/Host.jet:6424-6453, 6524-6576, 6833-6898`; `BuildWeb.jet:210-299` | The watch re-walks every recorded glob on each tick. `read` is replaced by each build's inputs. Web dev ends the session when the first build fails (`BuildWeb.jet:214`). |
| Example | `Examples/Metaprogramming/Comptime/AssetDirs.jet` (+ `.out`, `Assets/{Hero.txt,Levels/{Intro,BossFight}.json}`) | Prints the leaves and calls `show_levels(levels: {boss_fight: String, intro: String})`. Lines 14-15 say "A function names the files it needs in its parameter's type". |
| Tests | `Tests/UI/AssetDirs/{dir_dotdot,dir_field_collision,dir_glob_character,dir_missing_file_is_unknown_field,dir_missing_folder}`, `Tests/Cases/AssetDirs/dev_rebuilds_when_a_dir_folder_changes.case` | 5 snapshots and 1 native dev case |
| Spec | `Docs/Spec/spec.md:909-927`, `Docs/Spec/Reference/metaprogramming.md:281, 292-323` | `#Dir` is listed in Tier 1. Tier-1 inputs are described as "ordinary effect-governed calls" carrying `FS.Read.Include`, but only embed and find are named. Nothing says what a leaf string means at run time. |

### 1.2 Census: every place the same fact or operation lives

There are two facts: **"a path names an asset file, relative to some base"** and **"list this folder's members"**.

| # | Copy | Base it resolves against | When it is checked | Effect and authority | Source |
|---|---|---|---|---|---|
| A | `#Dir` leaves | the calling file's folder (build host) | Load (membership) | none recorded; path law plus root containment | `AssetDirs.jet` |
| B | `embed_bytes` / `embed_file` | the calling file's folder | comptime | `FS.Read.Include`, E0956 when reached at run time | `Calls/ComptimeInputs.jet:121-136, 166-175` |
| C | `find` (folder membership) | the calling file's folder | comptime | `FS.Read.Include` | `ComptimeInputs.jet:286-308`, `BuildAdapter.jet:1199-1266` |
| D | `ui.asset(path)` → `UIAsset{path}` | the calling file's folder | Load-time probe → E2822 at Compile | none; the probe **reads full bytes** through `host.comptime_input("embed_bytes", …)` | `Core/UI/UI.jet:808-822`; `Loader/AppEntry.jet:299-379`; `Calls/ComptimeInputs.jet:211-231`; `Prelude/Diagnostics.jet:22067-22092` |
| E | `scene.assets.image/sound(path)` | the game root `.` (process working directory) at run time | run time only | `FS` | `JetRuntime/Source/Game.jet:254-352`; `Sema/Calls/Game.jet:296-315` |
| F | `App.assets(path)` | the working directory at run time, served at `/assets/*` | run time only | `FS.Read` | `Core/Web/Web.jet:788-800, 1511, 2039`; `Core/HTTP/Server.jet:1204-1209` |
| G | `web.image(src)` | the working directory at run time | run time only | `FS.Read` | `Core/Web/Web.jet:2470, 2638-2642` |
| H | `#Dir` leaf used at run time (`core.files.read(assets.hero)`) | the **process working directory** | never | `FS.Read` | follows from A, because a leaf is a plain `String` |
| I | Path-law copies | `\`→`/`, drive prefix, `..`, absolute | — | — | `ComptimeInputs.jet:73-107` (shared). `AssetDirs.jet:104-113` adds its own `toolchain:` and glob refusals. `Game.jet:254-328` has its own `..`/absolute refusal. |
| J | Identifier law | XID + NFC (lexer, `Docs/Spec/spec.md:47-50`) **versus** an ASCII fold (`AssetDirs.jet:241-275`) | — | — | two laws for "what is a name" |
| K | Unexpanded/refused `#Dir` | 3 sema sites, 2 copies of the E0955 text | — | — | §1.1 |

So the fact "this asset path is good" is checked in three different ways and resolved against three different bases:

- the build-time file folder (A–D);
- the run-time working directory (E–H);
- a URL prefix (F).

A `#Dir` leaf handed to E, F, G or H means a different file than the one the compiler checked whenever the working directory is not the declaring file's folder. A `#Dir` constant exported from module `m` and passed to `embed_bytes` in another file resolves against *that* file's folder. That is the wrong-file class that E0458's own `safety_reason` exists to prevent (`Diagnostics.jet:14149`).

## 2. The strongest existing solutions

| Peer | Mechanism | What it gets right | What Jet should not copy |
|---|---|---|---|
| Android resources (`R.drawable.hero`; developer.android.com, "App resources overview" and "Resource types") | An AAPT-generated class with one field per file in each typed resource folder. Duplicate names and invalid names (`[a-z0-9_.]` only) are build errors. | Names are checked, **and the packaged APK guarantees the file exists at run time**. Handles are typed per kind. | Integer IDs and a global namespace |
| Swift asset catalogs / Xcode 15 generated symbols (`ImageResource.hero`; Xcode 15 release notes, "Generate Swift asset symbol extensions") | Build-generated static members on a typed resource struct. Names are camel-cased, and collisions are diagnosed. | **A typed handle** (`ImageResource`, not `String`). It resolves against the bundle, never the working directory. | Xcode-only generation |
| Go `//go:embed` + `embed.FS` (pkg.go.dev/embed) | Directive with patterns. Files starting with `.` or `_` are excluded unless the pattern is prefixed with `all:`. `..` and symlinks are refused, and paths are relative to the package directory. | One base rule, an explicit `all:` opt-in, and the bytes travel with the binary | Only string lookups, so a missing file is a run-time error |
| Rust `include_dir!` / `rust-embed` (docs.rs/include_dir, docs.rs/rust-embed) + Cargo `rerun-if-changed` (doc.rust-lang.org/cargo/reference/build-scripts.html) | A proc macro embeds a directory tree. Cargo tracks it through a build-script directive or `proc_macro::tracked_path` (unstable). | Content travels with the binary | Tracking new files is a well-known gap: `include_dir` does not rebuild when a file is *added* without the nightly API. Jet's membership digest already beats this. |
| Zig `@embedFile` + `build.zig` (ziglang.org/documentation) | Only file-level embeds. Directory membership is handled by build-system install steps. | Exact, hashed build inputs | No typed directory value |
| F# type providers (learn.microsoft.com, "Type Providers") | Erased types generated from an external schema at compile time | The closest analog: **the type follows the outside world** | The well-documented costs: schema drift breaks every signature, and the editor gets slow on big schemas |
| Vite `import.meta.glob` (vite.dev/guide/features#glob-import) | Literal-only glob → a record of path → module, with hashed URLs at build | Literal-only arguments, and the bundler rewrites paths to shipped URLs | Keys are strings, so names are not checked |
| Bevy `AssetServer` / `Handle<T>` (docs.rs/bevy_asset) | Typed handles, loaded at run time against one asset root (`assets/`, overridable) | **One root for every asset API** | No compile-time checking (`bevy_asset_loader` adds derive-based lists) |
| Roc `import "file" as x : Str` (roc-lang.org tutorial, "Importing files") | A file import is typed as `Str` or `List U8` | A file is a typed import, with one base rule | No directory membership |

Lessons that bind Jet:

1. Every peer that checks names at compile time (Android, Swift) also **guarantees that the named file exists where the program runs**, through packaging. It uses a typed handle with one base, not a string resolved against the working directory. Jet checks the name and then hands back a string whose run-time meaning is undefined.
2. Go treats a leading `_` like a leading `.`, and offers `all:` to opt in. Jet hides only dotfiles, and has no opt-in for them.
3. F# type providers show that "the type is the folder" turns every exact signature into a drift trap. Peers expose *handles of one type*, and the generated container is reached by field name, never spelled as a parameter type.

## 3. Unified architecture against I1–I9

**Keep these, because the core is right.** `#Dir` is a Load-time rewrite of one literal site into an ordinary named-tuple literal. That gives it no new codegen, no interpreter and no second checker: I3, I8 and I9 hold by construction. Every tier compiles the same AST, so O0, O1, O2 and web see identical values; the verified c3 goldens show this. Folder membership is a recorded build input with a digest shared with `find` (`ComptimeInputs.jet:163-180`), so caching and dev rebuilds have one source of truth. The containment rules are good:

- the path stays under the file's folder;
- the root follows links, but the result must stay inside;
- the walk never follows links.

They match or beat Go's confinement (I1).

**Unify these, which needs an owner ballot (B-ASSET).** Make the leaf **one typed asset-path fact** in place of a `String`. It is one Core type, and its name is part of B-ASSET. It carries a **package-root-relative** normalized path, `/`-separated in NFC.

Jet rejects overloading ("Overloading is rejected; a duplicate name is E0105", `Docs/Spec/spec.md:1030`), so no consumer can gain a handle-taking overload beside its `String` form. Each consumer therefore takes one of two buildable paths:

- **Asset-only consumers change their parameter type in place**, and every caller migrates in the same batch (greenfield cutover): `ui.asset` (its `UIAsset{path}` collapses into the handle), `scene.assets.image` / `sound`, and `App.assets` / `web.image`.
- **General path consumers keep their `String` parameter**, and the handle gets its own distinctly named operations instead: `embed_bytes` / `embed_file`, and `core.files.read` through the single resolver. A grep at this checkout finds `embed_file(` or `embed_bytes(` in about 126 files under `Compiler/`, `Core/`, `Jetpack/` and `Tools/`, many with `toolchain:` or interpolated paths that no `#Dir` handle can express, so changing their parameter type in place is not buildable. A `String`-or-handle union parameter is rejected too: one argument would keep two path meanings with two bases, which is the census defect itself. The names of the handle's operations are part of B-ASSET.

The resolver maps the handle to a run-time location in one place. It resolves against the asset bundle root (`b.add_asset_bundle`, D-BUILDTARGET1) or the running program's directory (D-SCRIPT-SCRIPTDIR1's location fact, which has no working spelling at this checkout: row 27), never the working directory. Once the handle exists:

- **H dies**: a leaf means the same file everywhere.
- **The cross-module wrong file dies**: the handle is anchored to the package root, not to the caller. `embed_bytes(OTHER.hero)` stops type-checking, because a leaf is no longer a `String`; the bytes come from the handle's own operation.
- **The E2822 scanner dies (D)**: `ui.asset("x")` either becomes the handle constructor checked by the same Load rule, or is deleted in favor of `#Dir` leaves. This is ballot B1.

**Rejected: recording `FS.Read.Include` on the enclosing row.** `#Dir` reads on the build host whether or not the code ever runs, exactly like an inline `#run`-prepared constant. Adding the read to a run-time row would be false, and E0956 would then refuse the headline use. Build authority belongs on the lock row and the package's build grant, not on the function row. The spec must say this out loud. Today `metaprogramming.md:311-323` calls Tier-1 inputs "effect-governed", and `#Dir` is the unexplained exception. This is ballot B2. It is reframed here, because the 12-12 symmetry framing was the wrong question.

**Unify these without a ballot, as implementation details within approved scope:**

- the field-name law reuses the lexer's identifier predicate and NFC normalization (J);
- the three sema special cases (K) become one helper with one E0955 text;
- `#Dir`'s own `toolchain:` and glob refusals move into the shared path law in `Calls/ComptimeInputs.jet`, so game assets, if B-ASSET passes, use that law in place of the copy at `Game.jet:254-328` (I);
- the `Dir` parse arm is keyed on `MARKER_DIR`, not the spelled string.

Invariants:

| Invariant | Status |
|---|---|
| I1 | Holds for the checked file. It breaks semantically for run-time use (H) and across modules (§1.2). The handle closes both. |
| I2, I3 | Hold. Everything happens in the Loader and sema, and the backend never sees `#Dir`. |
| I4 | Partial. E0955, E0957, E0458 and E0302 are registered. Snapshots are missing for most branches (§4, row 19). |
| I5 | The example exists, but it teaches a brittle pattern (§4, row 3). |
| I6 | Holds |
| I7 | `Dir` is registered in the Prelude marker registry, which `Data/Syntax/Markers.jet:4-7` makes the single marker registry. Ratification is only the owner's chat approval of P30 (2026-11-25), recorded in the card body; no Tower decision exists for P30 or `#Dir`. I7 requires Tower ratification of every user-typable marker, so this is an open owner gate: ballot B0. The `#Dir "x"` spelling (row 17) is not ratified either. |
| I8 | Violated by census copies D–J. |
| I9 | Holds for values. Tooling diverges between native and web dev (row 10) and web shipping is missing (B4), but both are product gaps, not semantic forks. |

## 4. Attack matrix

Severity: **S** = soundness or wrong file, **C** = correctness or UX defect, **P** = performance, **D** = documentation or spec.

| # | Attack | Evidence | Holds? | Sev | Disposition |
|---|---|---|---|---|---|
| 1 | A leaf used at run time names a different file | Leaf is `String` (`AssetDirs.jet:209-210`); E–H resolve against the working directory | **Breaks** | S | Ballot B-ASSET; meanwhile a spec row says leaves are build-relative strings, valid at run time only when the working directory is the file's folder |
| 2 | A cross-module `embed_bytes(OTHER.hero)` names the caller's file | `embed_*` base is the caller's folder (`ComptimeInputs.jet:121-136`) | **Breaks** | S | B-ASSET. Until then, add criterion R1: `embed_*` of a value that came from a `#Dir` declared in another folder is refused with a registered code (provenance is known at Load, because the leaf carries `AST_NODE_GENERATED`) |
| 3 | "A function names the files it needs in its parameter's type" | `TypeRelations.jet:1097-1127` requires equal member sets, so adding `Levels/Credits.json` breaks `show_levels` | **Breaks** (teaching) | C/D | R2: rewrite the example comment and show passing the folder value inferred, or one leaf. Spec states that a `#Dir` type changes with its folder. |
| 4 | Identifier law differs from the lexer's | ASCII fold (`AssetDirs.jet:241-260`) vs XID+NFC (`spec.md:47-50`); `café.png`→`caf`, `日本語.png`→E0458 | **Breaks** | C | R3: derive fields with the lexer's predicate and NFC; snapshot the non-ASCII rows |
| 5 | Same repo, different type on macOS and Linux | Under HFS+ NFD names the byte fold gives `cafe` versus `caf` under NFC; membership digests differ too | **Breaks** | S (cross-OS) | Fixed by R3 (normalize NFC before folding and before the digest) |
| 6 | 65,536 flat entries | Collision scan is O(N²), about 2.1e9 comparisons (`AssetDirs.jet:221-227`) | **Breaks** | P | R4: a set or map keyed by field name; a timing case at the entry cap |
| 7 | Huge value at every use site | The site becomes a tuple literal and is rebuilt on each evaluation at O0 | Unproven | P | R5: measure a 4,096-leaf `#Dir` in `run` versus a module constant with `jet perf`; teach the module-constant form (`ASSETS: #Dir(…)`) in the example |
| 8 | E0302 dumps every member | `Places.jet:398-411` uses `declared.join(", ")` | **Breaks** at scale | C | R6: cap the list, suggest the nearest names, and note "`#Dir("Assets")` has no file `villain.*`" with the folder path. Snapshot `dir_missing_file_is_unknown_field` updated. |
| 9 | Watch lost on an unreadable folder or a failed walk | `AssetDirs.jet:121-132, 139-147`: `.Err` and walk failure record no glob | **Breaks** (H1 live) | C | R7: record the glob (unwalkable digest) on both branches; native and web dev cases |
| 10 | Web dev ends on a first build that fails, native survives | `BuildWeb.jet:213-214` vs Host loops | Divergent | C | R8: web dev keeps watching after a failing first build, as native does |
| 11 | `.Refused` clears `read` | Host loops reset `read` each iteration | Harmless | — | A refusal precedes the front end, so the fix is always a `.jet` edit, which the `.jet` stamp watches. The 12-12 H1 overstated this; no row. |
| 12 | Editor temp files (`4913`, `foo~`, `#foo#`, `.swp`) | Only dotfiles are skipped (`BuildAdapter.jet:1164-1197`); vim's `4913` gives E0458 (leading digit) mid-save | **Breaks** in `jet dev` | C | Ballot B3a: also exclude `_`-prefixed, `~`-suffixed and `#…#` names (the Go precedent), plus an explicit opt-in |
| 13 | An entry vanishes between `list_dir` and `stat` | `Request.jet:2573`: any stat error fails the listing → E0955 with no record (then row 9) | **Breaks** (race) | C | R9: treat `NotFound` during listing as an absent entry; the next poll's digest picks it up |
| 14 | Folder argument casing on case-insensitive file systems | `jet_cli_build_resolve` (`Request.jet:2767-2811`) keeps the written spelling; `#Dir("assets")` passes on macOS and is E0955 on Linux | **Breaks** (H3 live) | C | R10: match each written segment exactly against `list_dir` names, and on mismatch give E0955 naming the on-disk spelling |
| 15 | Symlinks inside the folder | Skipped silently (`Request.jet:2574`) | Holds (safe) | D | B3b: refuse or include in-root links; at minimum, the spec states the skip |
| 16 | `--locked` doesn't verify comptime inputs | `InspectBuild.jet:1082-1094`; `Verify.jet:202-231` checks only `.jet/generated/` | **Breaks** (H2 live) | S (reproducibility) | R11: `--locked` compares every `[[comptime_inputs]]` row (file and glob), refusing drift with E3512 or a new registered code. The rule is shared by embed and find, so moving the row to the lock owner's card is a Tower decision, not a worker's. |
| 17 | Alternate spellings `#Dir "Assets"`, `#Dir ("Assets")` | The special arm skips the adjacency check (:1535-1543). Without `(`, the generic path (:1586) treats `Dir` as a non-tag marker, so it becomes an applied rule plus a Paren, which the Loader never expands (statically traced, **not run**). | Suspect | C/I7 | R12: one spelling; the other forms are refused with a registered code and a snapshot for each |
| 18 | Unexpanded sites in `compiler.check` and eval text | `ComptimeCompiler.jet:349-358` builds a request with no `build_inputs`, so sema gives E0955 | Holds (fails closed) | — | Covered by the single-helper refactor (§3) |
| 19 | Untested branches | Snapshots exist for 5 branches. None for empty folder, leading digit, keyword, non-ASCII, file target, `toolchain:`, non-literal, drive letter, symlink escape, walk-limit overflow, alternate spelling | **Gap** | I4 | R13: one `Tests/UI/AssetDirs/` snapshot per branch |
| 20 | `#Dir(".")` lists the source folder itself | `""`/`"."` → `**` (`AssetDirs.jet:114-116`): every `.jet` file becomes a field | Holds, but odd | C | B3c: refuse `"."`/`""` or exclude `.jet` sources |
| 21 | Effects and authority (B2) | `#Dir` records no effect. `find` under `-[IO]>` is refused (`Tests/UI/comptime_input_fs_read_denied.jet`), and `#Dir` there is not. D-AUTH-NARROW1 folder grants never see `#Dir`. | Ambiguous | D | Ballot B2: (a) a build-time read like `#run` (recommended), or (b) the site carries `FS.Read.Include` |
| 22 | Web build ships no `#Dir` files | `BuildWeb.jet` copies only the build directory; a leaf names nothing a browser can fetch | **Gap** | C | Ballot B4 (folded into B-ASSET: the handle's resolver owns bundling) |
| 23 | E2822 duplicate scanner | `AppEntry.jet:299-379`: raw-text `"asset"` gate (:317); functions and script body only; matches any method named `asset`; reads **full bytes** of every asset at Load | **Breaks** I8 | C/P | Ballot B1: delete it and collapse into the `#Dir`/handle rule |
| 24 | Membership digest equals the `find` digest | `ComptimeInputs.jet:169-180` uses `jet_driver_build_find` with the same dotfile and missing/file rules | Holds | — | Keep. Any change to the filter (B3a) must change both in one place: the filter goes in `BuildAdapter.jet`, shared by both. |
| 25 | Cache invalidation (H5) | Glob rows feed the dev watch and lock. Whether the Load cache keys on them was not traced for this review. | Unproven | C | R14: a case that renames a file between two `jet build` runs with a warm cache and expects E0302 |
| 26 | Parser special arm keyed on the spelled `"Dir"` | `Parser/Expressions.jet:1535` uses a literal, the formatter uses `MARKER_DIR` | Holds | — | Use `MARKER_DIR` in the refactor, not a separate row |
| 27 | The resolver's fallback base, the running program's directory, can be written | D-SCRIPT-SCRIPTDIR1=A was ratified with the spelling `$program.dir`, but the registry says program source has no `$` words and lists `#program` as a subjectless fact root (`Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:136-142`). Probes with a dev Batch-21 build: `print($program.dir)` in `run` gives ``Jet.InvalidStatement: `$program` is not a name`` ("Jet program source has no `$` words"); `print(#program.dir)` in a `run` body gives ``Jet.UnknownName: Nothing named `#program` exists here``. | **Gap** | C | R15: the running program's directory has a working, registered spelling on every tier before B-ASSET's resolver depends on it |

## 5. Verdict and binding cutover

**Verdict: PASS WITH CONDITIONS. c1 is not met at this checkout.** It is met when every row R1–R15 below is on #7025 and every ballot below, B0 included, is on Tower and B0 is ratified.

The mechanism holds. The Load-time rewrite to a named tuple is one mechanism, and I2, I3 and I9 hold by construction. The shipped c2–c4 behavior stands.

The conditions above are binding: workers do not write Tower, so the rows and ballots are filed by whoever holds Tower rights. Rows 1, 2, 5 and 16 are soundness or reproducibility breaks. Unless B-ASSET is ratified, they must land as code before G3 closes.

### 5.1 Files: add, modify, delete

| Action | File | Change |
|---|---|---|
| Modify | `Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet` | Set-based collision check (R4); lexer identifier predicate plus NFC fold (R3); record the glob on `.Err` and walk failure (R7); move the `toolchain:` and glob refusals into the shared path law |
| Modify | `Compiler/JetCLI/Source/CLI/Request.jet:2569-2577` | `NotFound` during listing skips the entry (R9); exact-case segment check in the resolve path (R10) |
| Modify | `Compiler/JetDriver/Source/Driver/BuildAdapter.jet:1164-1266` | Single home of the member filter shared by walk and find (B3a outcome) |
| Modify | `Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet` | Gains the `toolchain:` and glob refusals; cross-folder `#Dir` provenance refusal for `embed_*` (R1, if B-ASSET is rejected) |
| Modify | `Compiler/JetSema/Source/Sema/Expressions.jet:760-775`, `Statements.jet:1570-1579`, `Registration/UserTemplates.jet:2060` | Replace the three special cases with one helper and one E0955 text |
| Modify | `Compiler/JetSema/Source/Sema/Expressions/Places.jet:398-411` | Capped list, nearest names, `#Dir` provenance note (R6) |
| Modify | `Compiler/JetParser/Source/Parser/Expressions.jet:1535-1543, 1586` | One spelling; refuse the alternate forms (R12); key on `MARKER_DIR` |
| Modify | `Compiler/JetCLI/Source/CLI/InspectBuild.jet:1082-1094`, `Jetpack/PackageModel/Source/Lock/Verify.jet:199-231` | `--locked` verifies every comptime-input row (R11) |
| Modify | `Compiler/JetCLI/Source/CLI/BuildWeb.jet:210-262` | Keep watching after a failing first build (R8) |
| Modify | `Compiler/Prelude/Diagnostics.jet` | E0458 text names the NFC/XID law; any new code for R1/R12 gets what, why, fix and a snapshot |
| Modify | `Examples/Metaprogramming/Comptime/AssetDirs.jet` (+ `.out`) | Module-constant form; drop the exact-record parameter teaching (R2, R5) |
| Modify | `Docs/Spec/spec.md:909-927`, `Docs/Spec/Reference/metaprogramming.md:292-323` | The type follows the folder; the run-time meaning of leaves; the B2 outcome; the filter set; NFC |
| Delete (if B1 = collapse) | `Loader/AppEntry.jet:299-379`, `Program.app_missing_assets` (`AST/Items.jet:47`, `SyntaxCodec.jet:151,180`, `Formatter/Structure.jet:128`, `PreludeRows.jet:7125,7344`, `ReactiveHandles.jet:700`, `hot-text.list:1606`), `sema_ui_asset_refused` (`Calls/ComptimeInputs.jet:211-231`), E2822 (`Diagnostics.jet:22067-22092`) and its snapshot | E2822 becomes the ordinary unknown-name diagnostic only after every `ui.asset` caller migrates |
| Delete (if B-ASSET passes) | `Game.jet:254-328`'s own path law; the working-directory resolution in `Core/Web/Web.jet:788-800, 2470-2642` | Replaced by the single handle resolver |

### 5.2 Bootstrap staging

- **R-rows only:** one stage. These are Driver, sema, CLI and Jetpack changes, with no Prelude type change. Rebuild with `jet build --profile dev Compiler -- --rebuild-core` and run the targeted tests below.
- **If B-ASSET passes:**
  1. Stage 1 adds the handle type to Core/Prelude together with its distinctly named operations (the embed and resolver reads named in B-ASSET). `embed_bytes`, `embed_file` and `core.files.read` keep their `String` parameter unchanged, so no compiler or Core caller moves. Rebuild Core with `jet build --profile dev Compiler -- --rebuild-core` before stage 2 uses the type.
  2. Stage 2, in one batch: switch the `AssetDirs.jet` leaves to the handle; change the parameter type of the asset-only consumers in census rows D–G (`ui.asset`, `scene.assets.image`/`sound`, `App.assets`, `web.image`) in place; migrate every caller of those consumers and every `embed_*(leaf)` use of a `#Dir` leaf to the handle's operations; delete the game and web working-directory resolution and, if B1 = collapse, E2822. Greenfield cutover requires the old forms to go in the same batch.

### 5.3 Acceptance proof

- **UI snapshots, under `Tests/UI/AssetDirs/`:**
  - `dir_empty_folder`
  - `dir_leading_digit`
  - `dir_keyword_name`
  - `dir_non_ascii_name` (NFC/XID field)
  - `dir_file_target`
  - `dir_toolchain_prefix`
  - `dir_not_a_literal`
  - `dir_drive_letter`
  - `dir_symlink_escape`
  - `dir_walk_limit`
  - `dir_alternate_spelling`
  - `dir_folder_case_mismatch`
  - an updated `dir_missing_file_is_unknown_field` (capped list and provenance)
- **Cases, under `Tests/Cases/AssetDirs/`:**
  - `dev_keeps_watching_an_unreadable_dir_folder` (native and web)
  - `web_dev_survives_a_failing_first_build`
  - `dev_ignores_an_entry_that_vanishes_mid_listing`
  - `locked_refuses_a_drifted_dir_folder`
  - `warm_cache_rebuild_sees_a_renamed_dir_file`
  - `dir_collision_scan_at_the_entry_cap` (timed bound)
- **Golden:** `Examples/Metaprogramming/Comptime/AssetDirs` re-run on O0, O1, O2 and web after the example rewrite.
- **Close gate:** repo-wide `jet check --keep-going` and `jet test Tests/Guards` on the batch compiler.

### 5.4 Rows to add to #7025

These become criterion rows on #7025:

- **R1:** cross-folder `embed_*` of a `#Dir` leaf is refused (void if B-ASSET passes).
- **R2:** the example and spec stop teaching exact-record parameter types.
- **R3:** the field law uses the lexer's identifier rule, with NFC applied before the fold and before the digest.
- **R4:** the collision check is linear.
- **R5:** a `jet perf` measurement of site versus module-constant `#Dir` is recorded.
- **R6:** E0302 on a `#Dir` value caps its list, suggests names, and gives provenance.
- **R7:** the glob is recorded on `.Err` and walk failure.
- **R8:** web dev survives a failing first build.
- **R9:** an entry that vanishes during listing is not an error.
- **R10:** the folder argument matches exact case.
- **R11:** `--locked` verifies comptime-input rows.
- **R12:** `#Dir` has one spelling.
- **R13:** one snapshot per refusal branch.
- **R14:** a warm-cache rename case.
- **R15:** the running program's directory (D-SCRIPT-SCRIPTDIR1's location fact) has a working, registered spelling on every tier (row 27).

### 5.5 Owner ballots

| Ballot | Question | Options | Recommendation |
|---|---|---|---|
| B0 | Ratify `#Dir` on Tower: the marker name and its one spelling (R12) | (a) ratify `#Dir("path")` as the only spelling, refusing the forms in row 17; (b) ratify a different name or spelling, migrating every use in one batch; (c) withdraw P30 | (a). A condition of the §5 verdict: chat approval in the card body is not Tower ratification (I7). |
| B-ASSET | Should asset paths have one typed handle with one base? | (a) a Core handle type, package-root-anchored, resolved against the asset bundle or the running program's directory (D-SCRIPT-SCRIPTDIR1's location fact; R15), taken in place by every asset-only API, with distinctly named handle operations beside the unchanged `String` forms of `embed_*` and `core.files.read` (§3); its type and operation names are part of this ballot; (b) keep `String` leaves plus R1 and a spec caveat; (c) leaves become embedded bytes (like Go and Rust) | (a). Only (a) removes census copies D–H. (c) bloats binaries and drops lazy loading. |
| B1 | What happens to `ui.asset` and E2822? | (a) delete it and use `#Dir` leaves; (b) keep `ui.asset` as the handle constructor checked by the same Load rule; (c) keep as is | (a) or (b); never (c) |
| B2 | What authority model governs `#Dir`? | (a) a build-time read like `#run`: no row effect, governed by the build grant and lock rows; (b) the site carries `FS.Read.Include` | (a), stated in `metaprogramming.md` |
| B3 | Which members are filtered or refused? | (a) also exclude `_`-prefixed, `~`-suffixed and `#…#` names, with an explicit opt-in; (b) refuse or include in-root links; (c) refuse `"."`/`""` or exclude `.jet` files | (a) plus a Go-style opt-in; (b) refuse with a code; (c) refuse |
| B4 | How does the web build ship `#Dir` files? | Folded into B-ASSET's resolver, or a separate bundling rule | Fold into B-ASSET |
