# Design review: asset folders as types (`#Dir("Assets")`)

- **Date:** 2026-12-24
- **Scope:** the whole mechanism after the three owner decisions on it: what a
  file becomes (D-ASSET-HANDLE1), how a folder is read (D-DIR-READ1) and the one
  spelling (D-DIR-SPELLING1).
- **Replaces** the verdict of `2026-12-12-dir-asset-folders-design-review.md`,
  whose Attack 2 (a web program names files that no build ships) and whose
  ballots B1 to B4 are settled here.

## The mechanism in one paragraph

The loader walks the folder once (`asset_walk`, JetDriver BuildAdapter) while it
loads the file and puts a named tuple in place of `#Dir`: one `core.compiler.Asset`
per file, one tuple per subfolder. That one walk gives the fields, the digest in
the lock, what `jet dev` watches and the files a build ships. The checker sees an
ordinary tuple, charges the site with `FS.Read.Include` as an `embed_file` call, and
reports a missing file as a missing field. The build puts the files beside the
output; an `Asset` finds its file from the program's own path, never from the
folder the program was started in.

## Every place the fact lived, and what is left

The fact is "a file this program ships". Binding cutover list:

| Place before | Now |
|---|---|
| `#Dir` fields as path strings (JetDriver `Loader/AssetDirs.jet`) | `Asset` handles made by the same rewrite |
| `ui.asset(path)` and `UIAsset` (Core/UI) | Deleted |
| The loader's own scan for `ui.asset` calls (`Loader/AppEntry.jet`), `Program.app_missing_assets`, its codec rows and E2822 with its snapshot | Deleted |
| `scene.assets.image(String)` and `.sound(String)` (Core/Game) | Take an `Asset`; every caller moved |
| The build plan's `compiler.Asset` record (`build.asset`) | The same type; a `#Dir` field is one |
| A private case converter for field names | `naming.snake`, the one naming module |
| `find`'s glob walk for the folder's digest | `asset_walk`, which also gives the fields and the shipped files |
| `embed_file` and `embed_bytes` with a `#Dir` path string | Take the `Asset`; a string is still a path from the file's own folder |
| The web build's hashed page files | Unchanged: they are the build's own output, not files a program names |

## Strongest existing solutions

| Tool | What it does better than a path string | What `#Dir` takes, and what it leaves |
|---|---|---|
| Android resources ([docs](https://developer.android.com/guide/topics/resources/providing-resources)) | Checked field per file, packaged with the program | Takes both. Leaves the build error for a stray name: a stray file is skipped with a reason |
| Swift asset symbols ([docs](https://developer.apple.com/documentation/xcode/managing-assets-with-asset-catalogs)) | Typed value resolved in the app bundle | Takes both. Leaves the catalog: a plain folder is enough |
| Bevy asset server ([docs](https://docs.rs/bevy_asset)) | Every handle against one root | Takes the one root. Leaves names checked only at run time |
| Rust `include_dir` ([docs](https://docs.rs/include_dir)) | One binary, nothing to lose | Offered per file by `#run embed_bytes(#Dir("Assets").hero)`; not the default, because it makes programs large |
| Vite glob import ([docs](https://vite.dev/guide/features.html#glob-import)) | Hashed names for the browser's cache | Takes the hashed names, and keeps them out of the program |

## Attacks

| # | Attack | Outcome |
|---|---|---|
| 1 | The program is started from another folder | `Asset` reads `<program>.assets` beside the program, or the source folder under `jet run` and `jet dev`. Case `a_program_finds_its_files_from_any_folder` |
| 2 | A web build ships no file, or a stale one from the cache | Files go to `jet-assets/` under a name with their content's hash; the manifest maps the name the program reads. Same case, web leg |
| 3 | The program is moved without its folder | `.read()` gives `NotFound`, a file error the program handles; it never reads another file. Same case, last step |
| 4 | An editor's backup file stops the build or ships | A name that starts with no letter, or an extension with more than letters and digits, makes no field, ships nowhere and moves no digest. `jet build --verbose` lists it with its reason |
| 5 | Somebody names a skipped file | The error says the file is there and why it has no field. Case `a_missing_asset_fails_to_compile` |
| 6 | Two files make one name (`hero.png`, `hero.json`) | Still an error, E0458: choosing one would be silent. Snapshot `dir_field_collision` |
| 7 | A symbolic link gives another machine other files, or leaves the package | Refused, E0958, in the folder and as the folder. Case `a_link_in_a_folder_is_refused` |
| 8 | The read goes around the package's permissions | The site carries `FS.Read.Include`; what refuses `embed_file` refuses it. Case `a_forbidden_build_read_refuses_the_folder` |
| 9 | A `--locked` build ships a file nobody recorded | The folder's digest is compared with the lock before anything is written, E3512. Case `a_locked_build_refuses_a_changed_folder` |
| 10 | `jet dev` shows an old picture | A file's name and its modification time both start a rebuild, compared with the folder as the build read it, so an edit made before the program has started is seen too. Case `dev_rebuilds_when_a_dir_folder_changes` |
| 11 | A second way to name a shipped file | `ui.asset`, `UIAsset` and E2822 are deleted; the game library's image and sound calls take an `Asset` |
| 12 | The build deletes a folder that is somebody else's | The build writes a mark into its folder and refuses one without it; the new folder is written beside the old one and then renamed |
| 13 | A dependency's files collide with the program's | They ship under `@name/`, a second package with the same folder name under `@/` and its number, and the program's own folders that start with `@` under `@/entry/`. No folder has an empty name, so no two packages share a name. Case `two_packages_keep_their_own_files` |
| 14 | The program's own type is called `Asset` | The handle is made through a compiler name no source can write |
| 15 | The folder's name is a pattern (`Art [a-z]*`) and another folder matches it | The folder is walked, never matched, so its name is only a name. The refusal of `*`, `?` and `[` is gone from `#Dir` |

## Gaps

| # | Gap | Where it goes |
|---|---|---|
| G1 | A website's `.well-known/` folder is hidden, so `#Dir("Public")` never ships it | Closed here: a hidden folder ships when a `#Dir` names it, and hidden files inside it stay out. Case `a_named_hidden_folder_ships`. The web build's own file name drops the dot, because file servers refuse a path with a hidden folder in it. A site that must answer at `/.well-known/` serves the handle's bytes from a route |
| G2 | A page reads a file in one blocking request. Large files freeze the page while they load | A limit of system calls that answer at once; `.read()` keeps its meaning when the host gets another way. Row on #4695 |
| G3 | A build step that runs in the sandbox with a program that has assets finds them only if it may read the source folder | Row on #7092 |
| G4 | The canvas editor shows and edits the argument of `assets.image(…)` as text; it offers no list of the folder's files | Row on #6910 (improvement, nothing is wrong) |

## Verdict

**Passes**, read again on 2026-12-25 against the source. Each row of the cutover
list was looked up: the retired names (`UIAsset`, `ui.asset`,
`app_missing_assets`, E2822) are gone from Compiler, Core, Jetpack, Examples and
Tests, and no call passes a path string to `assets.image` or `assets.sound`. Of
the fifteen attacks, that reading found two that did not hold, and both are
mended with a case that failed before: attack 10 (`jet dev` lost an edit made
while the program was starting) and attack 13 (a program's own folder `@lib` and
a dependency in `lib` shared one place, so one of them read the other's file).
G1 is closed here; G2, G3 and G4 are rows on the cards the table names.

One limit to know: `embed_file` and `embed_bytes` take a file as
`#run embed_file(#Dir("Assets").hero)`. A local `assets` has no value while the
program builds, so `#run embed_file(assets.hero)` is refused with that reason.
