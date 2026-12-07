# Design review: asset folders as values (`#Dir("Assets")`)

- **Date:** 2026-12-05
- **Card:** #7025, criterion 1 (the design review before build).
- **Inputs:**
  - Proposal `Docs/Proposals/2026-11-24-greenfield-language.md`, Part 2, item P30. That file is in the master checkout and not yet on dev.
  - Audit `Docs/Audits/2026-11-24-greenfield-language-review.md`.
- **Claim under review:** reading a folder at compile time as a typed value, `assets: #Dir("Assets")`, makes a missing asset a compile error, and needs no second asset-naming mechanism to do it.

## 1. The mechanism

- **Marker.** `#Dir("Assets")` is an expression marker: `Dir` in `Compiler/Prelude/Markers.jet`, with `sites: [.Expression]`. It parses in the existing value-tag shape (`#Tag(value)` becomes `Tainted`).
- **Load-time rewrite.** While the driver loads a program file, `jet_driver_expand_asset_dirs` (`Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet`) does three things:
  - it reads the named folder through the file's comptime-input transport;
  - it walks the folder with `jet_driver_build_find`, the walk `find` uses, rooted at the file's own directory under the comptime path law;
  - it rewrites the `#Dir` expression in place into a named-tuple literal. Each file becomes a field whose value is the `String` path from that directory. Each subfolder becomes a field holding a nested tuple.
- **One checker.** Sema checks the result like any tuple literal. A file the folder doesn't hold is the ordinary unknown tuple member, E0302, and the E0302 *why* now lists the members. Every tier (O0, O1, O2, web, comptime) sees the same tuple of string literals.
- **Field naming.** A file's field is its name without the last extension; a folder's field is its name. The words are folded to lower case and joined with `_`. Words split at each run of characters that are not `[A-Za-z0-9]`, and at a capital that follows a lower-case letter or digit.
- **Entries that make no field.** Entries starting with `.` are skipped, and so is a subfolder with no fields.
- **Refusals.** All are reported at the `#Dir` span, in the load stage. The refused site is retagged `__jet_dir_refused`, so sema stays silent under `--keep-going`.
  - **E0957, the path:** a value that is not one written string; an absolute path; a `..`; a `toolchain:` folder; a glob metacharacter (`* ? [ ] { }`) in the path.
  - **E0955, the folder:** it is missing, it is a file, or it can't be read. A `#Dir` that reaches sema unexpanded also gets E0955 ("can't read its folder here").
  - **E0458 `DirFieldUnnamed`, the fields:** an empty field; a leading digit; a keyword; two entries that make the same field; a top-level folder with no files.
- **Rebuild.**
  - The folder is recorded as a glob comptime-input record (`<folder>/**`) carrying the SHA-256 of its sorted membership. This is the record `find` writes (`jet_driver_comptime_glob_record`), so `.jet/lock`, `jet build` identity, the native `jet dev` loop and the web `jet dev` loop all treat it alike.
  - The web loop watches comptime inputs as part of this change; before, it ignored them.
  - The record is written before the folder is judged, so creating a missing folder, or fixing a collision, rebuilds the value.

## 2. Strongest existing solutions

- **Rust `include_dir!` (crate `include_dir`).**
  - It embeds the bytes of the whole tree.
  - Lookups are by string (`get_file("x")`), so a missing file is a runtime `None`, not a compile error.
  - Rebuild tracking needs `rerun-if-changed` in `build.rs`.
- **Rust `rust-embed`.** It uses the same string lookup, and debug builds read from disk.
- **F# type providers** (e.g. the file-system provider in `FSharp.Data`).
  - This is the closest prior art: a type generated from a directory, where a missing member is a compile error.
  - The cost is a provider SDK, plus IDE design-time staleness.
- **Swift asset catalogs with Xcode-generated symbols** (`ImageResource`, Xcode 15). Asset names become static members, and a missing asset is a compile error. But the generator is a build tool outside the language.
- **Android `R.drawable.*`.** A generated class, where a missing resource is a compile error. This is also an external generator.
- **Vite `import.meta.glob`.** It returns a map keyed by string, so a missing key is `undefined` at run time.

`#Dir` takes the F#/Swift guarantee, where member access is the check. It does this with no generator step and no generated file, and its rebuild identity reuses the glob record that `find` already writes.

## 3. Where the same fact or operation lives today

| Fact / operation | Where |
|---|---|
| Read a file's bytes or text at build time | `embed_file` / `embed_bytes` (sema `Calls/ComptimeInputs.jet`, driver `ComptimeInputs.jet`) |
| List a folder's files at build time | `find(glob)`. It returns a string list, so a missing file is a runtime `[]` or an index fault. |
| A UI asset must exist | `ui.asset("…")` → E2822, via `jet_driver_attach_app_missing_assets` (`Loader/AppEntry.jet`). App-only, string path. |
| Scene and web asset handles | string handles (`Core/Web/Web.jet` `assets: [String]`; game scene assets), looked up at run time |
| A typed record generated from data | `ExpandItems` / `meta.add_struct` in `build: fn`. These can't read files: an `ExpandItems` row is `-[]>`, and the build value API takes no folder input. |
| The comptime path law | `sema_comptime_input_path_law` / `sema_comptime_input_path_error` |
| Folder membership as a build input | the `find` glob record (`JetDriverComptimeInputRecord.glob`) and `jet_driver_comptime_members_digest` |

## 4. Why a library can't express it (I8, 1-in-1-out)

- A `#run` helper could return `find("Assets/**")`. But that is a `[String]`, and a list type cannot make a missing file into a missing member.
- `meta.add_struct` could declare a struct type from a listing, but only inside `build: fn`, and nothing there can read a folder. It would also generate a module per folder, which is a second naming mechanism, and it would still yield no value.
- No library-level form turns a directory into members without the compiler.

## 5. Attacks and verdicts

| Attack | Verdict |
|---|---|
| **Anonymous type.** The folder's type has no name to write in a signature. | Accepted for v1. Structural named tuples let a function name only the fields it needs, e.g. `fn(levels: {boss_fight: String, intro: String})`, as the golden shows. **Ballot:** should a type position name the whole folder type? |
| **The value is a path, not bytes.** | Intentional: no 512 MiB values in the binary. A file's bytes come from `embed_bytes(...)` in a `#run`, under the path law that already applies. **Card row:** an example that proves the composition. |
| **Field naming loses information** (the extension is stripped; case and words are folded). | A collision is E0458, never silent. **Ballot:** the exact rule — strip only the last extension, split CamelCase, ASCII only (non-ASCII letters act as separators), and refuse a leading digit rather than prefixing it. |
| **The path must be a written string.** | Required: the loader reads the folder before evaluation, and a computed folder would need evaluation before load. E0957 says so. |
| **No `FS.Read` effect.** | `#Dir` is not a call, so it records no effect, whereas `embed_file` adds `FS.Read` to the enclosing row (`sema_comptime_input_record_effect`). As a result a `-[]>` function can contain `#Dir`. It reads names only, and only at load, but this is an I8 asymmetry. **Ballot:** should a `#Dir` site add `FS.Read` the way the other Tier-1 inputs do? |
| **Caches keyed on source text.** | `#Dir` changes the program without any source change. Build identity covers this through the glob record. A per-file parse or sema cache keyed only on source text would not (compile caches are off by default). **Card row:** prove that every cache honours comptime-input records before caches are enabled. |
| **Glob metacharacters in a folder name** (`* ? [ ] { }`). | Built. The folder is walked as a fixed glob prefix, so such a name is refused with E0957 instead of mis-walking. |
| **A toolchain prefix** (`#Dir("toolchain:…")`). | Built. Refused with E0957: `#Dir` reads asset folders beside the file, never the toolchain's folders. |
| **Marker spelling (I7).** | `#Dir(value)` reuses the existing value-tag parse shape. **Owner gate:** ratify `#Dir` on Tower before landing. |
| **The missing-asset message says "tuple".** | E0302 lists the tuple's members but doesn't say "folder". **Card row (optional):** carry a provenance bit so the message can read "the folder `Assets` has no file `villain`". |
| **The registry stage of E0955/E0957.** | The loader now reports these codes too, but `stage: [.Sema, .Load]` joins to `sema/load`, which is not in `DIAGNOSTIC_STAGES`. The rows keep their default stage. **Card row:** add the joined stage to `DIAGNOSTIC_STAGES` (`JetFoundation/Source/Registry/Diagnostics.jet`) and mark both rows. |

## 6. Collapse candidates

1. **Ballot.** Should `ui.asset("x")` with E2822 become `#Dir` member access? E2822 is a second "a missing asset is a compile error" mechanism. The options are:
   - delete E2822 and make UI assets `#Dir` fields (the I8 cutover);
   - keep E2822 as the app-asset rule and document both.
2. **Card row.** Migrate scene and web asset string handles to `#Dir` fields wherever the asset folder is static.
3. **Done in this change.** `find` no longer reads files while it walks: `jet_driver_build_find` walks names only, and `jet_driver_comptime_find` reads and records each match itself. Before, every `jet dev` membership poll re-read every matched file.

## 7. Verdict

**Pass, as v1, behind the owner's I7 ratification.**
- The mechanism is one compiler step: a load-time rewrite into an existing literal form.
- It reuses the existing path law, input record, lock row and dev watch.
- It adds no second checker and no second code generator.

The ballots in §5 and §6 are owed before the card can close: the E2822 collapse, `FS.Read` symmetry, the naming rule and the folder type name. So are the card rows they name.

## 8. Binding cutover list

1. **Delete nothing yet.** `ui.asset`/E2822 and the scene/web asset handles stay until ballot 1 and card row 2 are decided.
2. **Registry.** E0955 and E0957 are reworded to name `#Dir`, and E0458 `DirFieldUnnamed` is added.
3. **Snapshots.** Four new UI snapshots under `Tests/UI/AssetDirs/`. No existing snapshot holds the old E0302 tuple *why* text.
4. **Sweep.** The repo-wide `jet check --keep-going` should find no `#Dir` outside the new files.
5. **Docs.** `Docs/Spec/spec.md`, `Docs/Spec/Reference/metaprogramming.md`, `Examples/Metaprogramming/README.md` and the four editor grammars.
