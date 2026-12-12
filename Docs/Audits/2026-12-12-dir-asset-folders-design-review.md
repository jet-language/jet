# Design Review Audit: Asset Folders as Types (`#Dir("Assets")`)

- **Date:** 2026-12-12
- **Card / Scope:** `#7025`, criterion 1 — proposal item P30 ("Asset folders as types": `assets: #Dir("Assets")`).
- **Checkout:** `dev` at `13794c6afef`.
- **Verification basis:** Direct static inspection of compiler, Core, runtime, example, test, spec, and editor-grammar files on `dev@13794c6afef`, plus live read-only checks with the batch compiler (`$JET_SCRATCH_ROOT/tmp/orch/b14-bin/jet`, `jet a0.0.47-dev`):
  - `jet check --threads 1 Examples/Metaprogramming/Comptime/AssetDirs.jet` → exit 0 (`OK: Examples/Metaprogramming/Comptime/AssetDirs.jet has no problems`).
  - `jet check --threads 1 --target web Examples/Metaprogramming/Comptime/AssetDirs.jet` → exit 0 (`OK: Examples/Metaprogramming/Comptime/AssetDirs.jet has no problems`).
  - `jet run -A Tools/Agent/AgentDocFlags.jet -- --policy-only` → exit 0 (`documentation-policy: ok`).
  - `jet test --threads 1 Tests/Guards/agents_contract.jet` → exit 0 (`8 passed, 0 failed, 0 skipped`).
  - Runtime behavior on O0/O1/O2, web/node execution, UI snapshots, and live `jet dev` watch/recovery was previously verified by `jet-reviewer` on `#7025` criteria `c2`–`c4` (`dev@c44d083bfd0`).
- **Relation to prior reviews:** Supersedes the pre-build review (`Docs/Audits/2026-12-05-asset-dir-values-design-review.md`) and the interim audit (`Docs/Audits/2026-12-11-dir-assets-design-review.md`). Between 2026-12-11 and `dev@13794c6afef`, **six concrete engineering defects** identified in the Dec 11 audit landed in the tree (§4), and re-tracing `Request.jet:3163-3170` narrows the Dec 11 `jet dev` watch finding (§5.5). This audit verifies every live `file:line` citation on `13794c6afef`, re-attacks every invariant, and states the binding cutover list and verdict.

---

## 0. Verdict

**PASS for `#7025` v1 (`c1` design review satisfied; 0 blocking gaps remain for closing `#7025`). Follow-up hardening items (`H1`–`H5`) and four owner-gate ballots (`B1`–`B4`) remain owed as tracked follow-ups.**

- **Why the v1 mechanism passes:** `#Dir("Assets")` is implemented as a single load-time AST rewrite (`Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet`) that expands the folder into an ordinary named-tuple literal of relative `String` paths, reusing the existing comptime path law (`sema_comptime_input_path_law`), bounded directory walker (`jet_driver_build_walk`), glob membership digest (`jet_driver_comptime_glob_record`), named-tuple type checker (`E0302`), IR string interning (`ir_intern_text`), `.jet/lock` `[[comptime_inputs]]` writer, and native/web `jet dev` input polling. It adds **no second type checker, no second code generator, and no generated source files**.
- **What changed since 2026-12-11:** Six real defects from the prior audit are already fixed on `dev@13794c6afef` (duplicate `find` path-law checker deleted, raw-source `"#Dir"` bypass deleted, double `checked_path` walk unified, dot-entries excluded before hashing with 64-level/65,536-entry walk bounds, Windows drive-letter prefixes rejected in `sema_comptime_input_path_law`, E0458 keyword fix text fixed, and lockfile glob `realpath` canonicalization fixed).
- **What remains open (non-blocking for v1, tracked below):**
  - **5 concrete hardening items (`H1`–`H5`, §7.3):** missing glob recording on unreadable/walk-error `#Dir` branches and `.Refused` watch preservation; `--locked` verification of `[[comptime_inputs]]` glob digests; exact on-disk directory-argument casing check for macOS/Windows→Linux portability; expanded UI snapshot + automated web execution/dev test coverage; compile-cache invalidation gate before persistent caches are enabled.
  - **4 owner-gate ballots (`B1`–`B4`, §7.4):** I8 collapse of `ui.asset` (`E2822`), `FS.Read.Include` effect/policy symmetry, ratified naming/symlink/type-position/handle contract, and `--target web` asset bundling semantics.

---

## 1. End-to-End Shipped Mechanism (`dev@13794c6afef`)

1. **Syntax & marker registration (I7):**
   - `Compiler/JetFoundation/Data/Syntax/Markers.jet:4-7, 26` pins `RULE_PREFIX: "#"` and declares `Compiler/Prelude/Markers.jet` as the single marker registry.
   - `Compiler/Prelude/Markers.jet:610-624` declares `Dir: struct { path: String, impl Marker { sites: [.Expression] } }`.
   - `Compiler/JetFoundation/Source/Policy/MarkerNames.jet:32` defines `MARKER_DIR: "Dir"`; `Compiler/JetFoundation/Source/AST/Expressions.jet:15` defines `AST_TAG_DIR_REFUSED: "__jet_dir_refused"`.
   - `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet:230` registers `Dir` in the interactive syntax dictionary with related codes `E0302`, `E0458`, `E0955`, `E0957`, `E0978`.
   - All four editor grammars list `"Dir"` in their marker-rule tables: `Tools/Editors/jet.tmGrammar:300`, `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:300`, `Tools/Editors/TreeSitter/grammar.js:24`, `Tools/Editors/Zed/languages/jet/highlights.scm:101`.
   - Documentation & surfaces: `Docs/Spec/spec.md:1172-1190`, `Docs/Spec/Reference/metaprogramming.md:281, 292-309`, `Examples/Metaprogramming/README.md:31`, `Docs/Spec/Reference/Surfaces/go-surface.json:1217, 1885`.
2. **Parser & Formatter:**
   - `Compiler/JetParser/Source/Parser/Expressions.jet:1545-1553` parses `#Dir(...)` into an `ExprKind.Tainted` node tagged with `MARKER_DIR` wrapping the parenthesized expression.
   - `Compiler/JetParser/Source/Formatter/Expressions.jet:2392-2400` special-cases `fact == MARKER_DIR && ast_over_expr_kind(tables, own, inner) == .Paren` so `#Dir("Assets")` formats without an intervening space.
3. **Load-Time Walk, Sanitization & Rewrite:**
   - `Compiler/JetDriver/Source/Driver/Loader.jet:363-365` runs `jet_driver_expand_asset_dirs` immediately after `jet_driver_expand_imported_marker_groups` (`Loader.jet:360`).
   - `Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet:58-275`:
     - Scans `ast_expr_nodes_of_kind(modules[index].program.tables, .Tainted)` directly (`AssetDirs.jet:68`), filtering `tag == MARKER_DIR`.
     - Requires one uninterpolated string literal via `jet_driver_asset_dir_literal` (`AssetDirs.jet:92-95, 165-174`; else `E0957`).
     - Enforces the shared comptime path law via `sema_comptime_input_named` and `sema_comptime_input_path_law` (`AssetDirs.jet:96-100`; `Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:73-93` rejects leading `/`, Windows drive-letter prefixes `X:`, and `..` segments with `E0957`).
     - Rejects `toolchain:` prefixes (`AssetDirs.jet:104-107`; `E0957`) and glob metacharacters `* ? [ ] { }` (`AssetDirs.jet:108-113`; `E0957`).
     - Resolves the target folder once via `jet_driver_build_checked_path` (`AssetDirs.jet:121-138`; `Compiler/JetDriver/Source/Driver/BuildAdapter.jet:1079-1090`), following symlinks up to 40 hops (`Compiler/JetCLI/Source/CLI/Request.jet:2767-2811`) and enforcing containment inside `real_root.path` via `jet_driver_build_within` (`BuildAdapter.jet:1072-1075`). Missing folders, unreadable folders, symlink escapes, and regular-file targets emit `E0955`.
     - Walks the resolved folder via `jet_driver_build_walk` (`AssetDirs.jet:144`; `BuildAdapter.jet:1169-1197`) with `skip_dotfiles: true`, max depth `JET_DRIVER_BUILD_MAX_WALK_DEPTH = 64` (`BuildAdapter.jet:1042`), max entries `JET_DRIVER_BUILD_MAX_WALK_ENTRIES = 65536` (`BuildAdapter.jet:1044`), and non-following `lstat` directory entries (`JetCLIBuildInputs.entries`, `Request.jet:2569-2577`).
     - Sorts matches (`AssetDirs.jet:148`) and records the SHA-256 membership digest under glob `<folder>/**` (or `**`) via `jet_driver_comptime_glob_record` (`AssetDirs.jet:124, 135, 149`; `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:163-165, 312-315`).
     - Projects files and subfolders into nested named-tuple literals (`AssetDirs.jet:182-234`): strips only the last `.` extension for files (`AssetDirs.jet:207`), folds ASCII `[A-Za-z0-9]` word runs to lowercase `_`-separated identifiers (`AssetDirs.jet:241-260`), omits empty subfolders (`AssetDirs.jet:203`), and rejects empty top-level folders, empty/leading-digit/keyword identifiers, and sibling field collisions with `E0458` (`AssetDirs.jet:155, 212-227, 263-275`).
     - Rewrites valid `#Dir` nodes in place via `ast_replace_expr` (`AssetDirs.jet:160`); retags refused sites to `AST_TAG_DIR_REFUSED` (`AssetDirs.jet:79`).
4. **Sema, Diagnostics & Lowering:**
   - `Compiler/JetSema/Source/Sema/Expressions.jet:756-760` ignores `AST_TAG_DIR_REFUSED` and reports `E0955` if an unexpanded `MARKER_DIR` reaches Sema.
   - Missing asset field lookups hit ordinary named-tuple checking in `Compiler/JetSema/Source/Sema/Expressions/Places.jet:408`, emitting `E0302` listing the tuple's declared member names.
   - `Compiler/JetFoundation/Source/Registry/Diagnostics.jet:87` registers `"sema/load"` in `DIAGNOSTIC_STAGES`; `Compiler/Prelude/Diagnostics.jet` registers `E0302` (line 3505), `E0955` (`stage: [.Sema, .Load]`, line 13403), `E0957` (`stage: [.Sema, .Load]`, line 13444), and `E0458` `DirFieldUnnamed` (`stage: [.Load]`, line 14147).
   - `Compiler/JetIR/Source/IR.jet:1224` (`ir_intern_text`) interns equal read-only string literals across `IRModule`; `Compiler/JetCLI/Source/CLI/BuildWeb.jet:64-69` reuses `jet_cli_native_program` so native (O0/O1/O2) and web lower the exact same IR.
5. **Watch Loops & Lockfile:**
   - `Compiler/JetCLI/Source/CLI/Request.jet:3163-3170` drains `logged` comptime inputs into `front.compile.comptime_inputs` on `JetCLIExecutableCompiled.Checked` (including compiles whose Loader/Sema failed with `inputs: None`).
   - Native `jet dev` (`Compiler/JetCLI/Source/CLI/Host.jet:6227-6239, 6322, 6352-6363, 6650-6685`) and web `jet dev` (`Compiler/JetCLI/Source/CLI/BuildWeb.jet:215, 239-250, 290-296`) poll `jet_driver_comptime_glob_membership` (`ComptimeInputs.jet:178-180`).
   - `Compiler/JetCLI/Source/CLI/InspectBuild.jet:1082-1094, 1125-1151` writes `[[comptime_inputs]]` rows into `.jet/lock` after passing builds, canonicalizing `base_path` separately from `input.glob` (`InspectBuild.jet:1132-1145`).

---

## 2. Single-Source-of-Truth Census (Every Place the Same Fact or Operation Lives Today)

| Fact or operation | Live locations on `dev@13794c6afef` | Status / I8 tension with `#Dir` |
|---|---|---|
| **Compile-time file bytes/text read** | `embed_file`, `embed_bytes` (`Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:121-175`, `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:69-83`) | Complementary (reads bytes vs names). **Tension:** `embed_file`/`embed_bytes` enforce `FS.Read.Include` and refuse runtime reachability (`E0956`); `#Dir` bypasses both (§5.3). |
| **Compile-time directory walk** | `find(glob)` (`Compiler/JetDriver/Source/Driver/BuildAdapter.jet:1204-1266`, `ComptimeInputs.jet:286-308`) and `#Dir` (`AssetDirs.jet:121-149`) | **Single-source-of-truth achieved** for walk & digest: both share `jet_driver_build_checked_path`, `jet_driver_build_walk` (depth/entry limits, `skip_dotfiles`), and `jet_driver_comptime_glob_record`. `find` returns `[String]` (runtime lookup) and reads file bytes; `#Dir` reads names only and yields typed fields. |
| **Compile-time missing-asset check** | `ui.asset("…")` + `E2822` (`Core/UI/UI.jet:810-822`, `Compiler/JetDriver/Source/Driver/Loader.jet:353`, `Compiler/JetDriver/Source/Driver/Loader/AppEntry.jet:304-371`, `Compiler/JetFoundation/Source/AST/Items.jet:52`, `Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:215-235`, `Compiler/Prelude/Diagnostics.jet:22072`) | **Direct I8 duplicate.** A second load-time AST scanner inspects literal string paths passed to `asset("…")` and attaches `Program.app_missing_assets` for Sema `E2822`. Because `AppEntry.jet:356-371` accepts only raw string literals, it cannot compose with `#Dir` fields. |
| **Static web asset directory mounting & link rewriting** | `core.web.App.assets(path)`, `app_asset_links`, `app_asset_files` (`Core/Web/Web.jet:273, 793-798, 1511-1530, 2019-2050, 2780`) | Runtime filesystem walk with no compile-time check; mounts under `/assets/<rel>`, which does not match `#Dir`'s file-relative `"Assets/<rel>"` strings. |
| **Typed game asset handles (`D-GAME-ASSET1`)** | `scene.assets.image(path)` / `scene.assets.sound(path)` (`Core/Game/Game.jet`, `Compiler/JetIR/Source/RouteHandle.jet:48-49`, `Compiler/JetIR/Source/RuntimeRoutes.jet:242-243`, `Compiler/JetRuntime/Source/Game.jet:330-352`) | Proposal P30 cites `D-GAME-ASSET1`, yet the runtime routes still take unchecked `String` paths and `#Dir` emits bare `String`s rather than typed asset handles. |
| **Comptime path law (relative, no `..`, no drive prefix)** | `sema_comptime_input_path_law` / `sema_comptime_input_path_error` (`Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:73-119`), plus defense-in-depth transport check in `jet_cli_read_rooted_source` (`Request.jet:2643-2657`) | **Single-source-of-truth achieved** across `JetSema`, `AssetDirs.jet:97`, and `BuildAdapter.jet:1206` (the old duplicate `jet_driver_build_find_path_problem` was deleted). |
| **Folder membership digest & lockfile tracking** | `jet_driver_comptime_members_digest` / `jet_driver_comptime_glob_membership` (`ComptimeInputs.jet:163-180, 312-315`), `Host.jet:6650-6685`, `InspectBuild.jet:1082-1151`, `Jetpack/PackageModel/Source/Lock/{Parse,Schema,Verify,Write}.jet` | Shared by `find` and `#Dir`, with canonicalized glob lock rows (`InspectBuild.jet:1132-1145`); `--locked` verification gap remains (§5.6). |
| **Compile-time type generation** | `ExpandItems` / `meta.add_struct` inside `build: fn` | Runs as `-[]>` with no directory input transport and creates nominal declarations rather than an inline expression value — proving library code cannot express `#Dir` (I8 justification). |

---

## 3. Strongest Existing Peer Solutions (Primary Sources)

| Peer & primary source | Compile-time missing-asset check | Value representation | Rebuild / watch tracking | Key lessons & trade-offs vs Jet `#Dir` |
|---|---|---|---|---|
| **Rust `include_dir!`** ([docs.rs/include_dir](https://docs.rs/include_dir/latest/include_dir/)) & **`rust-embed`** ([docs.rs/rust-embed](https://docs.rs/rust-embed/latest/rust_embed/)) | **No.** String-keyed lookup (`get_file("a/b.png") -> Option<&File>`). | Full file bytes embedded in `.rodata` (`rust-embed` reads disk in debug builds). | Proc-macros do not natively track directory membership changes in Cargo without `build.rs` `cargo:rerun-if-changed` ([Cargo Build Scripts](https://doc.rust-lang.org/cargo/reference/build-scripts.html#rerun-if-changed)). | Jet wins on compile-time field errors, avoiding binary byte bloat, and built-in watch tracking; `rust-embed` handles debug-disk vs release-bundle packaging more smoothly for standalone binaries. |
| **Zig `@embedFile`** ([Zig Language Reference: `@embedFile`](https://ziglang.org/documentation/master/#embedFile)) & `build.zig` | Single-file path checked at compile time; no directory namespace without `build.zig` codegen. | `*const [N:0]u8` embedded raw bytes. | Exact build-graph cache invalidation in `zig build`. | Minimalism and sound build-cache invalidation, but requires external codegen for directory fields and embeds full bytes. |
| **Go `//go:embed` + `embed.FS`** ([pkg.go.dev/embed](https://pkg.go.dev/embed)) | **No.** `fs.ReadFile("assets/hero.png")` fails at runtime on typos. | Full file bytes behind `io/fs.FS`. | First-class compiler & build-cache dependency tracking. | Sets the gold standard for **explicit filesystem policy**: dot-files excluded by default (`all:` opt-in), `..` and symlinks inside embedded trees explicitly refused rather than silently skipped. |
| **Swift Asset Catalogs / Xcode 15 Symbols** ([Apple Developer: Managing Assets](https://developer.apple.com/documentation/xcode/managing-assets-with-asset-catalogs)), **Android `R.drawable.*`** ([Android Developers: App Resources](https://developer.android.com/guide/topics/resources/accessing-resources)), **F# Type Providers** ([Microsoft Learn: F# Type Providers](https://learn.microsoft.com/en-us/dotnet/fsharp/tutorials/type-providers/)) | **Yes.** Missing assets fail to compile as unknown members. | Typed handles (`ImageResource`, integer resource IDs, provider types), not bare CWD-sensitive strings. | External build-tool generator or IDE provider SDK; prone to design-time staleness. | Jet achieves the same compile-time safety with **zero external codegen and zero generated files**, while Swift's typed `ImageResource` avoids Jet's bare-`String` relative-path CWD hazard (§5.4). |
| **Vite `import.meta.glob`** ([vite.dev/guide/features#glob-import](https://vite.dev/guide/features#glob-import)) | **No** (returns `Record<string, ...>` unless paired with a separate `.d.ts` generator). | Lazy/eager JS modules, hashed asset URLs (`?url`), or raw text (`?raw`). | Native HMR file watching on add/remove/rename + dead-asset tree-shaking on web builds. | Vite highlights Jet's remaining web gap: `--target web` emits `#Dir` string tuples without copying or hashing referenced assets into the web bundle. |

---

## 4. Defects Already Resolved Since 2026-12-11 (Verified on `dev@13794c6afef`)

Direct inspection on `13794c6afef` confirms that six high-severity defects raised in `Docs/Audits/2026-12-11-dir-assets-design-review.md` have already been fixed:

| Prior finding (2026-12-11) | Live verification on `dev@13794c6afef` | Status |
|---|---|---|
| Duplicate `jet_driver_build_find_path_problem` in `BuildAdapter.jet` | Deleted; `jet_driver_build_find` (`BuildAdapter.jet:1206-1208`) now calls `sema_comptime_input_path_law` / `sema_comptime_input_path_error`. | **Fixed** |
| Raw-source `.contains("#Dir")` bypass skipped marker-group-expanded `#Dir` | Deleted; `AssetDirs.jet:68` scans `ast_expr_nodes_of_kind(..., .Tainted)` directly. | **Fixed** |
| Double `checked_path` walk + dot-entries hashed into digest (`#Dir(".")` infinite `jet dev` loop) + unbounded recursion | `AssetDirs.jet:121-147` performs one `jet_driver_build_checked_path` and calls `jet_driver_build_walk` directly with `skip_dotfiles: true`, `JET_DRIVER_BUILD_MAX_WALK_DEPTH` = 64 (`BuildAdapter.jet:1042`), and `JET_DRIVER_BUILD_MAX_WALK_ENTRIES` = 65,536 (`BuildAdapter.jet:1044`). | **Fixed** |
| Wrong E0458 fix text for keyword filenames ("starts with a letter") | `AssetDirs.jet:213-217` emits `"rename \`{entry}\` so its field isn't the keyword \`{field}\`"` when `KEYWORD_NAMES.contains(field)`. | **Fixed** |
| Windows drive-letter paths (`C:/...`) bypassed `sema_comptime_input_path_law` | `sema_comptime_input_has_drive_prefix` (`Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:76-88`) now rejects ASCII drive prefixes as `"absolute"` (`E0957`). | **Fixed** |
| `jet_cli_comptime_lock_rows` called `realpath` on `"{base_dir}/{glob}"` (which always failed on `/**`) | `InspectBuild.jet:1132-1145` separates `raw_base` from `input.glob` and calls `build_files.realpath(base_path)` before matching against `physical`. | **Fixed** |

**Correction to the 2026-12-11 `jet dev` watch analysis:** The Dec 11 audit stated that Loader/Sema `#Dir` failures return `JetCLIExecutableCompiled.Refused` and therefore drop `read` on every failed rebuild. Tracing `Request.jet:3163-3170` on `13794c6afef` shows that Loader and Sema errors (missing folder `E0955`, empty/colliding folder `E0458`, missing field `E0302`) return **`JetCLIExecutableCompiled.Checked{result, inputs: None, snapshot}`** with `front.compile.comptime_inputs = jet_cli_comptime_inputs_read(logged)` populated! Both native (`Host.jet:6322`) and web (`BuildWeb.jet:294`) loops therefore **do** preserve `#Dir` watches across missing/empty/collision/unknown-field errors (matching `jet-reviewer`'s live delete→recreate verification on `c3`). The genuine watch defects that remain are narrower and documented in §5.5.

---

## 5. Adversarial Attack on Every Invariant and Edge Case

### 5.1 I1 — Safety, Path Traversal, Symlinks, and Resource Bounds

- **What holds:** Non-literal/interpolated expressions, absolute POSIX paths, Windows drive-letter paths (`C:/...`), `..` segments, `toolchain:` prefixes, and glob characters (`* ? [ ] { }`) are all rejected with `E0957` before filesystem access (`AssetDirs.jet:92-113`, `ComptimeInputs.jet:76-93`). Root resolution enforces containment inside `real_root.path` (`BuildAdapter.jet:1086-1088`) and caps symlink resolution at 40 hops (`Request.jet:2797`). Interior directory enumeration uses `lstat` (`Request.jet:2573-2574`), preventing symlink loops and broken-symlink crashes, and walk depth/size fail closed at 64 levels / 65,536 entries (`BuildAdapter.jet:1042, 1044, 1176-1185`).
- **Attack 1 — Root vs interior symlink asymmetry & misleading error on symlink farms:** `jet_driver_build_checked_path` follows symlinks on the root folder (`#Dir("LinkToSprites")` works if the target stays inside `base_dir`), while `JetCLIBuildInputs.entries` (`Request.jet:2574`) silently drops every interior symlink (`is_dir && !is_symlink`, `is_file && !is_symlink`) with no diagnostic. In Nix/Bazel/monorepo setups where `Assets/` contains symlinks, `#Dir("Assets")` silently omits them and reports `E0458` (`"the folder Assets holds no files"`) instead of explaining that symlinks are disallowed. (**Ballot B3**.)
- **Attack 2 — `#Dir(".")` and `#Dir("")` project-root exposure:** `AssetDirs.jet:114-116` still permits `#Dir(".")` and `#Dir("")`, mapping both to `glob = "**"`. Excluding dot-entries (`skip_dotfiles: true`) prevents `.git/` and `.jet/` pollution and infinite rebuild loops, but `#Dir(".")` still walks every `.jet` source file and build file beside the caller into asset fields. Worth pinning explicitly in **Ballot B3** whether `#Dir(".")` is intended or should require a subfolder.

### 5.2 I2–I4 — Diagnostics, Identifier Folding, and Snapshot Coverage

- **What holds:** `E0302`, `E0458`, `E0955`, and `E0957` are registered in `Compiler/Prelude/Diagnostics.jet` with `"sema/load"` in `DIAGNOSTIC_STAGES` (`Registry/Diagnostics.jet:87`), keyword collisions now print the keyword-specific fix (`AssetDirs.jet:213-217`), and five UI snapshots pass under `Tests/UI/AssetDirs/`.
- **Attack 1 — Incomplete UI snapshot matrix (I4 hardening):** `Tests/UI/AssetDirs/` covers `dir_dotdot`, `dir_field_collision`, `dir_glob_character`, `dir_missing_file_is_unknown_field`, and `dir_missing_folder`, but has **no snapshots** for empty folder (`E0458`), leading-digit name (`E0458`), keyword filename (`E0458`), non-ASCII-only filename (`E0458`), file target (`E0955`), `toolchain:` prefix (`E0957`), non-string path (`E0957`), Windows drive-letter path (`E0957`), or symlink escape (`E0955`). (**Follow-up H4**.)
- **Attack 2 — Silent mangling of non-ASCII filenames:** `jet_driver_asset_dir_field` (`AssetDirs.jet:241-260`) treats every non-ASCII scalar as a word separator: `café.png` silently compiles as `assets.caf`, `résumé.png` becomes `assets.r_sum`, and `日本語.png` becomes `""` (`E0458`). Treating accented letters as word boundaries instead of rejecting or normalizing them invites subtle mismatches. (**Ballot B3**.)
- **Attack 3 — Generic "tuple" diagnostic provenance:** `Tests/UI/AssetDirs/dir_missing_file_is_unknown_field.stderr` prints `"This tuple has no member \`villain\`"` (`Places.jet:408`) without mentioning that the tuple came from `#Dir("Sprites")`. Optional UX polish, not a soundness defect.

### 5.3 I7 & I8 — Syntax Ratification, Effect Sandbox, and Duplicated Mechanisms

- **Attack 1 — Direct I8 duplication with `ui.asset("…")` / `E2822`:** `Loader.jet:353` runs `jet_driver_attach_app_missing_assets` (`AppEntry.jet:304-371`) right before `jet_driver_expand_asset_dirs` (`Loader.jet:363`). That second load-time scanner checks string-literal arguments to `asset("…")` and attaches `Program.app_missing_assets` (`Items.jet:52`) for `sema_ui_asset_refused` (`ComptimeInputs.jet:215-235`, `E2822`). It is a second compile-time missing-asset mechanism that rejects `#Dir` field expressions (`AppEntry.jet:356-371`). (**Ballot B1 + Cutover §7.2**.)
- **Attack 2 — `FS.Read.Include` effect and policy bypass (I8 asymmetry):** `Docs/Spec/Reference/metaprogramming.md:281, 311-319` classifies `#Dir` as a Tier-1 comptime input alongside `embed_file`, `embed_bytes`, and `find`, and states that Tier-1 file inputs carry `FS.Read.Include` (refused in `-[]>` pure functions and under `deny: [FS]` / `deny: [FS.Read]`, and listed by `jet explain effects`). Because `Loader.jet:363` erases `#Dir("Assets")` into a plain tuple before Sema runs, `#Dir` succeeds inside `-[]>` pure functions, bypasses `deny: [FS]` / `deny: [FS.Read]`, and is invisible to `jet explain effects`. (**Ballot B2**.)
- **Attack 3 — Parser/Formatter/AST special-casing:** `Parser/Expressions.jet:1545-1553`, `Formatter/Expressions.jet:2397`, and `AST_TAG_DIR_REFUSED` (`AST/Expressions.jet:15`) overload `ExprKind.Tainted` specifically for `"Dir"`. Acceptable in v1 (avoids adding a new `ExprKind` variant), but should fold into a uniform expression-marker expansion hook if additional load-time expression markers are added.
- **Attack 4 — Tower decision record (I7):** P30 was owner-approved in chat on 2026-11-25, and `Dir` is registered in `Compiler/Prelude/Markers.jet:618` and all four editor grammars, but `node Tools/Tower/tower.mjs decision list` contains no ratified decision yet for the open policy boundaries (`B1`–`B4`).

### 5.4 I9 — Native (O0/O1/O2) vs Web Parity & Runtime Path Semantics

- **What holds:** Because expansion produces an ordinary named-tuple literal before Sema, every tier (O0, O1, O2, comptime, web) executes the exact same typed AST and IR (`BuildWeb.jet:64-69`, `IR.jet:1224`). Verified in this session: `AssetDirs.jet` passes `jet check` for both native and `--target web`, and `c4` verified byte-identical execution on O0/O1/O2 and web/node.
- **Attack 1 — No automated `--target web` execution or web `jet dev` test in `Tests/`:** Only native `AssetDirs.jet` and native `Tests/Cases/AssetDirs/dev_rebuilds_when_a_dir_folder_changes.case` are automated in-tree. (**Follow-up H4**.)
- **Attack 2 — Web asset bundling mismatch:** `BuildWeb.jet:44-104` writes only `app.wasm`, `app.wasm.map`, `rt.wasm`, `web.manifest.json`, `app.js`, `jet_dom_runtime.js`, and `index.html`. It does not copy or hash `#Dir`-referenced files into the output directory, and `Core/Web/Web.jet`'s `App.assets("Assets")` serves under `/assets/<rel>` rather than `#Dir`'s file-relative `"Assets/<rel>"`. On web, `#Dir` is therefore only self-contained when paired with `embed_bytes` inside `#run`. (**Ballot B4**.)
- **Attack 3 — Bare file-relative `String` CWD & cross-module hazard:** `#Dir("Assets")` in `Source/Game/Levels.jet` yields `"Assets/Hero.txt"` relative to `Source/Game/`, not relative to the project root or process CWD. Passing `assets.hero` to `core.files.read` from repo-root CWD fails at runtime, and exporting `ASSETS: #Dir("Assets")` from `Source/Assets.jet` for `embed_bytes(ASSETS.hero)` in `Source/Game/Main.jet` resolves against the wrong directory. Because fields are bare `String`s instead of typed package-rooted handles (compare Swift `ImageResource`), the type system cannot prevent mixing checked asset paths with arbitrary strings. (**Ballot B3**.)

### 5.5 Hot Reload (`jet dev` Native and Web)

- **What holds:** As verified by tracing `Request.jet:3163-3170`, `Host.jet:6322`, and `BuildWeb.jet:294`, missing folders (`AssetDirs.jet:124`), file targets (`AssetDirs.jet:135`), empty folders, field collisions (`AssetDirs.jet:149`), and missing-field `E0302` errors all return `.Checked` with `comptime_inputs` intact, so `jet dev` continues polling the `#Dir` glob digest and rebuilds when the folder is fixed.
- **Attack 1 — Unrecorded globs on `.Err` / walk-error branches (real gap):** `AssetDirs.jet:128-131` (`jet_driver_build_checked_path` returning `.Err`, e.g. unreadable directory or symlink escape) and `AssetDirs.jet:144-147` (`jet_driver_build_walk` returning a walk error, e.g. unreadable subfolder or >65,536 entries) return **without** calling `jet_driver_comptime_glob_record`. Fixing permissions or removing excess files in `Assets/` therefore will not trigger a `jet dev` rebuild until a `.jet` file is touched. (**Follow-up H1**.)
- **Attack 2 — `.Refused` rebuilds wipe `read` (real gap):** When a rebuild fails before the front end (`JetCLIExecutableCompiled.Refused` at `Request.jet:3024, 3051, 3088`, e.g. a broken `build: fn` or `package.jet`), `Host.jet:6211, 6311` and `BuildWeb.jet:250, 290` reset `read` to `[]` instead of preserving the prior watched comptime inputs. Furthermore, `BuildWeb.jet:214` exits immediately if the very first build fails (even for a missing `#Dir` folder), whereas native `Host.jet:6322` stays alive watching for the folder to appear. (**Follow-up H1**.)
- **Attack 3 — O(N) polling cost on large asset trees:** `jet_cli_dev_inputs_stamp` (`Host.jet:6650-6666`) re-walks every watched `#Dir` tree with `lstat` on every poll tick (50 ms in session mode `Host.jet:6235`, 200 ms in stock native `Host.jet:6360` and web `BuildWeb.jet:243`). Skipping file reads makes small/medium trees fast, but multi-thousand-file game asset trees will eventually need OS directory watches (`inotify`/`kqueue`/`ReadDirectoryChangesW`).

### 5.6 Build Reproducibility, Lockfile, Case Sensitivity, and Scaling

- **Attack 1 — `--locked` never verifies `[[comptime_inputs]]` digests (real gap):** `jet_cli_lock_comptime_inputs` (`InspectBuild.jet:1084`) immediately returns `OK` when `locked == true` (`if locked || result.comptime_inputs.len() == 0 { return recorded }`). Unlike `jet_cli_lock_core` (`InspectBuild.jet:1102-1119`), a `--locked` build does not verify that current `#Dir`/`find` membership digests still match the `[[comptime_inputs]]` rows pinned in `.jet/lock`. (**Follow-up H2**.)
- **Attack 2 — Cross-OS directory-argument casing hazard (macOS/Windows → Linux):** Lowercase field folding catches case-only file collisions (`Hero.png` vs `hero.png`) on Linux as `E0458`. However, `jet_cli_build_resolve` (`Request.jet:2767-2811`) does not check exact on-disk directory entry casing, so `#Dir("assets")` when disk holds `Assets/` compiles on macOS/Windows (emitting `"assets/..."`) and fails with `E0955` on Linux CI. (**Follow-up H3**.)
- **Attack 3 — Whole-tree AST/Sema/O0 tuple materialization:** While `ir_intern_text` (`IR.jet:1224`) deduplicates equal path strings in `.rodata`, every `#Dir("Assets")` expression materializes all N files as a single structural tuple literal in AST, Sema's type interner, and O0 stack initialization even when only one field is accessed. Acceptable for v1; worth lazily projecting or hoisting constant `#Dir` tuples if large game trees hit compile-time or O0 overhead.
- **Attack 4 — Compile-cache invalidation invariant:** Compile caches are off by default, so cold builds always re-expand `#Dir`. Before persistent parse/sema caches are enabled, caches must key on `#Dir` glob membership digests so folder edits with unchanged `.jet` source text invalidate cached units. (**Follow-up H5**.)

---

## 6. Verification Against `#7025` Criteria

| Criterion | Delivered on `dev@13794c6afef` | Evidence | Blocking gaps for `#7025` |
|---|---|---|---|
| `c1`: Dated design review in `Docs/Audits/` attacking P30, naming every place the fact lives today, cutover list, copies deleted, and gaps | This audit (`Docs/Audits/2026-12-12-dir-asset-folders-design-review.md`) | Direct static verification on `13794c6afef` + `AssetDirs.jet` native/web check + `AgentDocFlags` + `agents_contract` PASS | None (closes `c1`; all non-blocking findings recorded in §7.3–§7.4) |
| `c2`: Compile-time dir read produces typed value; missing asset fails to compile | `AssetDirs.jet` + `Loader.jet:363` + Sema `E0302`/`E0458`/`E0955`/`E0957` | Verified by `jet-reviewer` on `c44d083bfd0` + live native/web `jet check` PASS on `13794c6afef` | None (`H3`/`H4` and `B1`–`B3` are follow-up hardening/ballots) |
| `c3`: Add/remove/rename rebuilds value and `jet dev` picks it up | `jet_driver_comptime_glob_record` + `jet_driver_comptime_glob_membership` in `Host.jet` and `BuildWeb.jet` | Verified by `jet-reviewer` on `c44d083bfd0` (`dev_rebuilds_when_a_dir_folder_changes.case` + live rename/remove/add/empty/delete-recreate recovery) | None (`H1`/`H2` are follow-up hardening) |
| `c4`: Golden example on every applicable tier + spec, reference, and editor grammars | `Examples/Metaprogramming/Comptime/AssetDirs.{jet,out}`, `Docs/Spec/spec.md:1172-1190`, `Docs/Spec/Reference/metaprogramming.md:281,292-309`, `Examples/Metaprogramming/README.md:31`, all 4 editor grammars | Verified by `jet-reviewer` on `c44d083bfd0` (O0/O1/O2 + web/node byte-identical) + live `jet check --target web` PASS on `13794c6afef` | None (`H4` automates web test; `B4` covers web asset bundling) |

---

## 7. Binding Cutover List

### 7.1 Landed v1 Surface (Keep)

1. `Compiler/Prelude/Markers.jet:610-624` (`Dir`), `Compiler/JetFoundation/Source/Policy/MarkerNames.jet:32` (`MARKER_DIR`), `Compiler/JetFoundation/Source/AST/Expressions.jet:15` (`AST_TAG_DIR_REFUSED`), `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet:230`.
2. `Compiler/JetParser/Source/Parser/Expressions.jet:1545-1553` and `Compiler/JetParser/Source/Formatter/Expressions.jet:2392-2400`.
3. `Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet`, `Compiler/JetDriver/Source/Driver/Loader.jet:363-365`, `Compiler/JetDriver/Source/Driver/BuildAdapter.jet:1042-1044, 1169-1266`, `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:163-180, 312-315`.
4. `Compiler/JetSema/Source/Sema/Expressions.jet:756-760`, `Compiler/JetSema/Source/Sema/Expressions/Places.jet:408`, `Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:73-119`.
5. `Compiler/JetFoundation/Source/Registry/Diagnostics.jet:87` (`"sema/load"`), `Compiler/Prelude/Diagnostics.jet` rows `E0302`, `E0458`, `E0955`, `E0957`.
6. `Examples/Metaprogramming/Comptime/AssetDirs.{jet,out}`, `Tests/UI/AssetDirs/*`, `Tests/Cases/AssetDirs/dev_rebuilds_when_a_dir_folder_changes.case`, `Docs/Spec/spec.md:1172-1190`, `Docs/Spec/Reference/metaprogramming.md:281, 292-309`, `Examples/Metaprogramming/README.md:31`, and all four editor grammars (`Tools/Editors/jet.tmGrammar:300`, `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:300`, `Tools/Editors/TreeSitter/grammar.js:24`, `Tools/Editors/Zed/languages/jet/highlights.scm:101`).

### 7.2 Copies Already Deleted vs Remaining Cutover Deletions

- **Already deleted on `dev@13794c6afef` (confirmed single-source-of-truth):**
  1. `jet_driver_build_find_path_problem` deleted from `BuildAdapter.jet` (unified onto `sema_comptime_input_path_law` / `sema_comptime_input_path_error`).
  2. Raw-source `"#Dir"` substring bypass deleted from `AssetDirs.jet:68`.
  3. Duplicate `checked_path` filesystem walk deleted from `AssetDirs.jet:121-147`.
- **Remaining copies to delete (binding cutover once gated ballots settle):**
  1. **Duplicate missing-asset checker (`ui.asset` / `E2822`) — gated on Ballot B1:** Delete `jet_driver_attach_app_missing_assets` (`Compiler/JetDriver/Source/Driver/Loader/AppEntry.jet:304-371`), its call at `Compiler/JetDriver/Source/Driver/Loader.jet:353`, `Program.app_missing_assets` (`Compiler/JetFoundation/Source/AST/Items.jet:52`), `sema_ui_asset_refused` (`Compiler/JetSema/Source/Sema/Calls/ComptimeInputs.jet:215-235`), and `MissingAsset` / `E2822` (`Compiler/Prelude/Diagnostics.jet:22067-22085`), replacing static `ui.asset("…")` literals with `#Dir` fields (or a typed `UIAsset` wrapper over `#Dir`).
  2. **Static unchecked string asset paths in Core examples/callers — gated on Ballots B3/B4:** Migrate static `scene.assets.image("…")` / `scene.assets.sound("…")` and static `core.web.App.assets` callers onto `#Dir` once handle and web-bundling contracts are ratified.

### 7.3 Follow-Up Hardening Items (Non-Blocking for `#7025` v1; Track on Tower)

1. **H1 — Complete `jet dev` watch recovery on error edges:** Record the glob before returning on `.Err` (`AssetDirs.jet:128-131`) and walk failure (`AssetDirs.jet:144-147`); preserve the previous `read` vector on `JetCLIExecutableCompiled.Refused` in `Host.jet:6211, 6311` and `BuildWeb.jet:250, 290`; add automated live delete→error→restore tests on both native and web `jet dev`.
2. **H2 — `--locked` verification of `[[comptime_inputs]]` glob digests:** Extend `jet_cli_lock_comptime_inputs` (`InspectBuild.jet:1082-1094`) so `--locked` verifies current `#Dir`/`find` membership hashes against `.jet/lock` instead of returning early.
3. **H3 — Exact directory-entry casing verification:** Check exact on-disk segment casing in `jet_cli_build_resolve` (`Request.jet:2767-2811`) or `jet_driver_build_checked_path` (`BuildAdapter.jet:1079-1090`) so `#Dir("assets")` against `Assets/` fails identically on macOS/Windows and Linux.
4. **H4 — Snapshot and tier-test completeness:** Add `Tests/UI/AssetDirs/` snapshots for empty folder, leading digit, keyword filename, non-ASCII-only filename, file target, `toolchain:` prefix, non-string path, Windows drive prefix, and symlink escape; add an automated `--target web` execution test for `AssetDirs.jet` and an executable `#Dir` + `embed_bytes` composition example.
5. **H5 — Compile-cache invalidation gate:** Before enabling persistent parse/sema caches, add a regression test proving cached units invalidate whenever a `#Dir` glob membership digest changes with unchanged `.jet` source text.

### 7.4 Owner-Gate Ballots (Tower Decisions Owed)

- **B1 — `ui.asset` / `E2822` collapse (I8):** Delete the duplicate `ui.asset("…")` compile-time check (`E2822`) in favor of `#Dir`, or explicitly retain `E2822` as an app-only rule and document the boundary.
- **B2 — `FS.Read.Include` effect symmetry (I8):** Require `#Dir` sites to record `FS.Read.Include` (refused inside `-[]>` pure functions and `deny: [FS]` / `deny: [FS.Read]` policies, listed by `jet explain effects`), or explicitly ratify `#Dir` as an effect-free load-time rewrite.
- **B3 — Naming, symlink, `#Dir(".")`, handle, and type-position contract (I7):** Ratify (a) exact identifier folding (last extension, acronym/digit splits, non-ASCII handling: reject vs normalize vs separator, leading-digit refusal); (b) interior symlink policy (explicit diagnostic vs silent skip, aligned with root symlink policy); (c) whether `#Dir(".")` / `#Dir("")` remain allowed; (d) whether `#Dir("Assets")` is legal in type position; and (e) whether `#Dir` stays bare file-relative `String`s or produces typed package-rooted handles (`AssetPath` / typed game & UI handles) eliminating CWD/cross-module hazards.
- **B4 — Web asset bundling (`--target web`, I9):** Decide whether `jet build --target web` copies and hashes `#Dir`-referenced assets into the web output directory (aligned with `core.web.App.assets`), or keeps `#Dir` path-only on web (requiring `embed_bytes` for bundled bytes).
