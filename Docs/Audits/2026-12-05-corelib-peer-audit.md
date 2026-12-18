# Core library peer audit: Python, Rust, C, Zig and Go against Jet's Core domains

Date: 2026-12-05. Card #3559. Tree: the a0.0.47 candidate (`f73530c55ea`).

This audit compares Jet's built Core modules, domain by domain, with the standard libraries of five peers. It uses current Jet source, Jet's registered module table and Jet's checked-in executable examples. It does not use spec catalogs.

**Nothing in this audit was executed by its author.** Every Jet "evidence" cell names a golden example or a conformance corpus that the proof commands in the last section run. Until those commands run on this tree, each cell is a pointer to evidence, not a result.

## Pinned peers

The version is the newest stable release on 2026-12-05, checked on each project's official release page.

| Peer | Pinned version | Official source |
|---|---|---|
| Python | 3.15.2 (2026-10-25) | https://docs.python.org/3.15/library/ and https://docs.python.org/3.15/whatsnew/3.15.html |
| Rust | 1.100.1 (2026-11-27) | https://doc.rust-lang.org/1.100.1/std/ |
| C | ISO/IEC 9899:2024 (C23) plus POSIX.1-2024 (IEEE Std 1003.1-2024, Issue 8) | https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3220.pdf (the C23 working draft) and https://pubs.opengroup.org/onlinepubs/9799919799/ |
| Zig | 0.17.1 (2026-11-02) | https://ziglang.org/documentation/0.17.1/std/ and the tagged tree `lib/std` at https://codeberg.org/ziglang/zig/src/tag/0.17.1/lib/std |
| Go | 1.27.4 (2026-11-10) | https://pkg.go.dev/std@go1.27.4 and the tagged tree `src/` at https://github.com/golang/go/tree/go1.27.4/src |

How the peer columns were checked:
- **Zig and Go:** taken from each tagged tree's directory listing.
- **Python:** taken from the 3.15 library index and the 3.15 "What's New" page.
- **Rust and C:** taken from the pinned documents.
- **A locator marked [unverified]** names a long-standing module whose presence I did not re-check in the pinned tree.

What is excluded:
- **Third-party packages:** NumPy, the `regex`, `serde` and `tokio` crates, Go's `x/` modules, and the like. Only each peer's standard library counts.
- **Rust nightly-only surfaces**, such as `std::simd`.
- **C Annex K** (the bounds-checked `_s` interfaces): it is optional and rarely shipped.

## What counts as Jet evidence

- **Module.** A row of `Compiler/Prelude/Core.rows` (`module core.<x> exports {…}`). The export count is taken from that row.
- **Golden.** An `Examples/**/X.jet` with a checked-in `X.out` that imports the module. None of the goldens cited below appears in `Tests/known-failing.tsv`. The 22 rows that file has under `Examples/` cover `Apps/Web`, `Apps/Crewboard` and `Interop/*`.
- **Corpus.** `Tests/Conformance/Corpus/Core/<Domain>/*.jet`, the small checked uses of each exported contract.
- **Same-program cell.** A `Tools/Gauntlet/Entries/<Entry>` that has one program each in Jet and its peers, with one `expected.out`. There are 26 entries; 25 have all five peers (C, Go, Python, Rust, Zig), and WebWidget has no Python program.
  - The last verdicts are in `Tools/Gauntlet/status.json`, generated on 2026-09-03 with some cells measured on 2026-09-21. They are historical: none was re-measured on this tree.

## Domain comparison

Legend for the summary cells: **Jet ⊇** means Jet covers every peer's standard-library surface for the domain's common tasks. **gap** means a peer standard library has a selected capability that Jet's source lacks; see the next section. **excl** means a declared exclusion with its reason.

### Foundations (owning card #3548)

| Domain | Jet modules (exports) and evidence | Python 3.15 | Rust 1.100 | C23 + POSIX 2024 | Zig 0.17.1 | Go 1.27.4 | Finding |
|---|---|---|---|---|---|---|---|
| Text and Unicode | `core.text` (47), `.text.fmt` (25), `.text.parse`, `.text.wrap`, `.text.html`, plus the prelude `String`. Goldens: `Examples/Text/*`, 38, and `Examples/Text/Unicode/*`, 6. Corpus: `Text`, 158. Cells: Wordfreq, TextScript | `str`, `string`, `textwrap`, `unicodedata` (3.15 adds `iter_graphemes`), `html` | `std::str`, `std::string`, `std::char` | `<string.h>`, `<ctype.h>`, `<uchar.h>`, `<wchar.h>` | `std.unicode`, `std.ascii`, `std.mem`, `std.fmt` | `strings`, `unicode`, `unicode/utf8`, `unicode/utf16`, `text/tabwriter`, `html` | **Jet ⊇.** Jet exports NFC/NFD/NFKC/NFKD (`core.text.nfc`…), grapheme, word and sentence segmentation, collation (`collate`, `collation_key`) and display width. Python is the only peer that normalizes or segments graphemes, and it has no word or sentence segmentation or collation. **Performance:** `text.kernel` lost on 2026-09 (owner #2865), and `text.script` is unmeasured. |
| Regular expressions | `core.regex` (28). `Core/Regex/Regex.jet` is a Pike VM with a bounded backtracker for short single matches (lines 33, 2368-2391), so matching takes linear time. Goldens: `Examples/Text/Grammar/Heads.jet`, `Examples/Text/DSL/UnifiedDSL.jet`. Corpus: `Regex`, 25. Cells: RegexLogscan, RegexFindAll4mb | `re` (backtracking) | none (the `regex` crate is excluded) | POSIX `<regex.h>` (`regcomp`/`regexec`) | none | `regexp` (RE2, linear time) | **Jet ⊇ in safety.** Like Go it is linear time; Python's `re` can backtrack catastrophically. **Performance:** both regex cells lost on 2026-09 (owners #3262, #6476). |
| Numbers and math | `core.math` (math functions plus `Decimal`, `Fraction`, `Complex`), `.math.stats`, `.math.random`, `.math.combinatorics`. `Int` has no fixed width: `Docs/Spec/spec.md:5223`, "`Int.MAX + 1` is 9223372036854775808". Goldens: `Examples/Math/*`. Corpus: `Math`, 230. Cells: Nbody, Sieve, Datasummary | `math`, `cmath`, `decimal`, `fractions`, `statistics`, `random`, `itertools`, `math.integer` (new in 3.15) | `f64`/`i64` methods, `std::num` | `<math.h>`, `<complex.h>`, `<tgmath.h>`, `<stdbit.h>`, `<stdckdint.h>` | `std.math`, `std.math.big`, `std.Random` | `math`, `math/big`, `math/bits`, `math/cmplx`, `math/rand/v2` | **Jet ⊇.** Earlier scouting suggested Jet lacked big integers; the arbitrary-precision `Int` withdraws that. The open defects are `#3548` c12: `math.fraction` output, `Decimal.round` and the seeded RNG. The numeric cells are unmeasured. |
| Collections and iteration | prelude `[T]`, `[K:V]`, `Set<T>`, `Queue<T>` (a deque: `push_front`/`push_back`), `PriorityQueue<T>`, `Cache<K,V>`, `View<T>`, `Iter<T>` (`Docs/Spec/Reference/core-library.md` method tables); `core.collections` (45: Counter, OrderedMap, heap and bisect helpers), `.collections.set`. Goldens: `Examples/Collections/**`. Corpus: `Collections`, 56 | `list`, `dict`, `set`, `collections`, `heapq`, `bisect`, `itertools` | `std::collections` (`Vec`, `VecDeque`, `HashMap`, `BTreeMap`, `BinaryHeap`, `HashSet`, `BTreeSet`, `LinkedList`), `std::iter` | none | `std.ArrayList`, `std.hash_map`, `std.array_hash_map`, `std.priority_queue`, `std.priority_dequeue`, `std.deque`, `std.DoublyLinkedList`, `std.bit_set`, `std.treap` | `slices`, `maps`, `iter`, `container/heap`, `container/list`, `container/ring` | **Jet ⊇** for the common tasks. **Unknown:** complexity and ordering guarantees on every tier have no proof yet (`#3548`). |
| Time and calendars | `core.time` (`Instant`, `LocalDate`, `LocalTime`, `Period`, `Zone`, `ZonedDateTime`, `parse_zoned`…), `.time.calendar`, `.time.expiring`. There is an embedded TZ database under `Core/Time/Tzdb`, and `Core/Time/Time.jet:21` says the host supplies only clock samples, TZif bytes and sleep. Goldens: `Examples/Systems/Time/*`, 12. Corpus: `Time`, 107. Cell: Tzreport | `time`, `datetime`, `zoneinfo` (needs system tzdata or the `tzdata` package), `calendar` | `std::time` (`Instant`, `SystemTime`, `Duration` only) | `<time.h>` (C23 adds `timegm`), POSIX `tzset` | `std.time`, `std.tz` (TZif parsing) | `time` (`LoadLocation`), `time/tzdata` | **Jet ⊇.** The time cells lost on 2026-09, and no performance owner was found. Open contracts: leap seconds (`#3548` c43) and civil constructors (the card log routes those to an owner ballot). |
| Logging, profiling, debugging | `core.log` (spans, OTLP export), `core.perf` (zones, profile), `core.debug`, `core.devtools`. Goldens: `Examples/Systems/Log/*`, `Examples/Tooling/Fidelity.jet`. Corpus: `Log` 39, `Perf` 8 | `logging`, `traceback`, `faulthandler`, `tracemalloc`, `profiling` (PEP 799, new in 3.15) | `std::backtrace` | `<assert.h>` | `std.log`, `std.debug` | `log`, `log/slog`, `runtime/pprof`, `runtime/trace`, `expvar` | **Jet ⊇** for structured logging and tracing. **Unknown:** no matched comparison yet of Jet's sampling profiler against Python 3.15 `profiling.sampling` or Go `pprof`. |
| Testing | `core.testing` (38, with `unified_diff` and `temp_dir`). Corpus: `Testing`, 16 | `unittest`, `doctest` | `#[test]` harness | none | `std.testing` | `testing`, `testing/fstest`, `testing/synctest` | **Jet ⊇.** |
| Crypto, secrets, identifiers | `core.crypto` (64: SHA-2/3, BLAKE3, HMAC, HKDF, PBKDF2, X25519, Ed25519, sealing, password hashing), `.crypto.expert` (AES-GCM, XChaCha20-Poly1305, Argon2id), `.crypto.random`, `.crypto.uuid` (v4, v5, v7), `.crypto.vault`. Goldens: `Examples/Crypto/*`, 15. Corpus: `Crypto`, 98 | `hashlib`, `hmac`, `secrets`, `uuid` (no ciphers outside `ssl`) | none | none | `std.crypto` (AEADs, `ml_kem`, `ml_dsa`, `hybrid_kem`, `argon2`, `tls`) | `crypto/*` (including `mlkem`, `mldsa`, `hpke`), `uuid` (new in 1.27) | **gap G2:** no post-quantum KEM or signature in Jet. `git grep -i -E "mlkem|ml_kem|kyber|ml_dsa"` over `Core/` is empty, and `Core/Net/TLS.jet:1226-1227` lists only x25519, P-256 and P-384. |

### System (owning card #3549)

| Domain | Jet modules (exports) and evidence | Python 3.15 | Rust 1.100 | C23 + POSIX 2024 | Zig 0.17.1 | Go 1.27.4 | Finding |
|---|---|---|---|---|---|---|---|
| Files, paths, watching | `core.files` (globbing, walking, `which`, `TempDir`/`temp_file`/`mkdtemp`, the FileLock handles from `#3549` c11), `.files.path`, `.files.data`, `.files.sealed`; `core.watcher` (22). Goldens: `Examples/Systems/Files/*` (`Archive`, `Watcher`, …). Corpus: `Files` 192, `Watcher` 16. Cell: Bulkrename | `pathlib`, `os`, `shutil`, `glob`, `fnmatch`, `tempfile` | `std::fs` (`File::lock` since 1.89), `std::path` | `<stdio.h>`; POSIX `<dirent.h>`, `<fcntl.h>`, `<unistd.h>`, `<glob.h>`, `<fnmatch.h>` | `std.Io.Dir`, `std.Io.File`, `std.fs` | `os`, `io/fs`, `path/filepath` | **Jet ⊇.** No peer standard library has a portable file watcher. **Performance:** `files.script` lost on 2026-09. **excl:** memory-mapped files (see Exclusions). |
| Processes, environment, signals, CLI, terminal | `core.process` (signals, `on_signal`, `which`, …), `core.sys`, `core.args` (71), `core.args.layers`, `core.cli`, `core.term` (46). Goldens: `Examples/Systems/Process/*`, 32. Corpus: `Process` 35, `Sys` 91, `Args` 25, `Term` 21. Cells: Procpipe, TaskfileCLI | `subprocess`, `os`, `signal`, `sys`, `argparse`, `shlex`, `getpass`, `curses` | `std::process`, `std::env` | `<stdlib.h>`, `<signal.h>`; POSIX `<spawn.h>`, `<unistd.h>`, `<termios.h>` | `std.process`, `std.posix`, `std.Io.Terminal` | `os/exec`, `os/signal`, `flag` | **Jet ⊇.** **Performance:** `files.orchestration` and `cli.app` lost on 2026-09. In the cli cell the `aot` tier won (0.0087 s against Go's 0.0118 s), while the `run` tier lost (4.09 s), which is the default-run optimization owned by #6087. |
| Sockets, addresses, URLs, TLS | `core.net` (TCP, UDP, Unix sockets, DNS SRV, interfaces), `.net.ip`, `.net.url`, `.net.mime`, `.net.tls`, `.net.dtls`, `.net.ws`. Goldens: `Examples/Network/**`. Corpus: `Net`, 189 | `socket`, `ssl`, `ipaddress`, `urllib.parse`, `mimetypes`, `selectors` | `std::net` (TCP, UDP, `IpAddr`; no TLS, no DNS records) | POSIX `<sys/socket.h>`, `<netdb.h>`, `<arpa/inet.h>` | `std.Io.net`, `std.crypto.tls`, `std.Uri` | `net`, `net/netip`, `net/url`, `mime`, `crypto/tls` | **Jet ⊇.** DTLS and WebSocket are in no peer's standard library. **gap G2:** TLS key exchange has no hybrid post-quantum group. Go's `crypto/tls` offers X25519MLKEM768 by default [unverified: the default as of 1.27]. Open TLS stream contracts: `#3549` c15-c16. |
| Mail | none: Core has no SMTP client or message composer (`git grep -i smtp -- Core` hits only the port table at `Core/Net/Net.jet:2248-2282`) | `smtplib`, `email` | none | none | none | `net/smtp` (frozen), `net/mail` (parsing only) | **gap or excl, owner question G3.** Only Python and Go have it. |

### Data and web (owning card #3550)

| Domain | Jet modules (exports) and evidence | Python 3.15 | Rust 1.100 | C23 + POSIX 2024 | Zig 0.17.1 | Go 1.27.4 | Finding |
|---|---|---|---|---|---|---|---|
| Serialization and formats | `core.encoding` with these children: json, jsonl, jsonc, toml, yaml, xml, csv, ini, plist, cbor, msgpack, bson, beve, eetf, binary, hex, base32, base64, codable, validate. Goldens: `Examples/Data/JSON/*` 15, `Examples/Data/Formats/*` 12, `Examples/Serde/*` 15, `Examples/Data/Dyn/*` 14. Corpus: `Encoding`, 169. Cells: Binparse, Csvtransform, TaskfileCLI (`formats.json-app`) | `json`, `csv`, `tomllib` (read only), `xml.etree`/`xml.sax`, `plistlib`, `struct`, `base64`, `binascii`, `configparser` | none (`serde` is excluded) | none | `std.json`, `std.zon`, `std.base64` | `encoding/json`, `encoding/csv`, `encoding/xml`, `encoding/binary`, `encoding/base32`, `encoding/base64`, `encoding/hex`, `encoding/gob`, `encoding/pem`, `encoding/asn1` | **Jet ⊇**, broader than any one peer. Open: typed JSON decode without a DataTree (`#3548` c15) and Tensor codecs (`#6408` c6). **Performance:** `formats.json-app` lost on 2026-09. |
| Databases | `core.db` (32; the SQLite engine is written in Jet under `Core/DB/Engine`), `.db.sql`, `.db.query`. Goldens: `Examples/Data/Database/*`, 6. Corpus: `DB`, 16 | `sqlite3`, `dbm` | none | none | none | `database/sql` (the driver interface only) | **Jet ⊇.** Open: the durable `jobs.queue()` provider identity (`#3550` c4-c5). |
| Data analysis | `core.data` (112), `.data.arrow`, `.data.loader`, `.data.stream`, `.data.jmespath`, `.data.plot`, `.data.sketch.*`. Goldens: `Examples/Data/Analysis/*`. Corpus: `Data`, 104 | `statistics`, `csv` (dataframes are third-party and excluded) | none | none | none | none | **Jet ⊇.** No peer standard library has it. Open: rank selection (`#3550` c6-c7). |
| HTTP | `core.http`, `.http.client` (sessions, cookies, proxies, retries), `.http.server` (routing, TLS, SSE, CORS, WebSocket). Goldens: `Examples/Network/HTTP/*`, 17. Corpus: `HTTP`, 156. Cells: HTTPClient, HTTPService | `http.client`, `http.server` (documented as not for production), `urllib.request`, `http.cookies` | none | none | `std.http` (Client, Server) | `net/http`, `net/http/cookiejar`, `net/http/httptest` | **Jet ⊇.** **Performance:** `netserv.client` lost on 2026-09 and `netserv.service` is unmeasured (owner #2873). |
| Concurrency and services | `core.tasks`, `.sync`, `.actor`, `.service`, `.event`, `.jobs`, `.retry`, `.reactive`. Goldens: `Examples/Concurrency/**`, 49. Corpus: `Tasks` 41, `Sync` 30, `Service` 11. Cells: ParallelGrep, ConcurrencyService | `threading`, `asyncio`, `concurrent.futures`, `queue`, `multiprocessing` | `std::thread`, `std::sync` (`mpsc`, `Mutex`, `RwLock`, `OnceLock`, `Barrier`, atomics) | `<threads.h>`, `<stdatomic.h>` | `std.Thread`, `std.Io` (`Threaded`, `Uring`, `Kqueue`, fibers) | goroutines, `sync`, `sync/atomic`, `context` | **Jet ⊇.** **Unknown:** `core.context` is registered with an empty export list (`Core.rows`, `namespace_only`). Context-value examples (`Examples/Concurrency/Context/*`) import `core.log`/`core.mem`, not `core.context`. Whether a deadline or cancel carrier like Go's `context` is needed is not settled here. The concurrency cells are unmeasured. |

### Specialized (owning card #3551)

| Domain | Jet modules (exports) and evidence | Python 3.15 | Rust 1.100 | C23 + POSIX 2024 | Zig 0.17.1 | Go 1.27.4 | Finding |
|---|---|---|---|---|---|---|---|
| Compression and archives | `core.compress.gzip` (16), `.compress.zstd` (13), `core.archive` (28: zip, tar, deflate, crc32, adler32). Goldens: `Examples/Systems/Compress.jet`, `Examples/Systems/Files/Archive.jet`. Corpus: `Compress` 19, `Archive` 20 | `zlib`, `gzip`, `bz2`, `lzma`, `zipfile`, `tarfile`, `compression.zstd` | none | none | `std.compress` (`flate`, `lzma`, `lzma2`, `xz`, `zstd`), `std.tar`, `std.zip` | `compress/flate`, `gzip`, `zlib`, `lzw`, `bzip2` (decode only), `archive/zip`, `archive/tar` | **gap G1:** Jet can't read `.xz`, `.lzma` or `.bz2` streams. `git grep -i -E "lzma\|xz\|bzip2" -- Core` finds only codec names in a Parquet table. Python and Zig decode xz/LZMA; Python and Go decode bzip2. The gzip/zstd split is open in `#3551` c12-c15. |
| Images, color, UI, terminal UI, games, browser | `core.image` (11), `core.color`, `core.ui` (+ host children), `core.term`, `core.game`, `core.browser`, `core.web`. Goldens: `Examples/Systems/Image.jet`, `Examples/Apps/{UI,Game}/*`, `Examples/Network/Browser/*`. Corpus: `UI` 52, `Browser` 44, `Web` 190 | `tkinter`, `curses`, `colorsys`, `webbrowser` | none | none | `std.Io.Terminal` | `image`, `image/png`, `image/jpeg`, `image/gif`, `image/color`, `image/draw`, `html/template` | **Jet ⊇**, except that image codecs are still being proved (`#3551` c9-c11). |
| Reflection, metaprogramming, grammars, plugins | `core.reflect`, `.meta`, `.compiler` (+ `.lang`), `.grammar` (+4 children), `.plugin`, `.mod`, `.predicate`, `.states`. Goldens: `Examples/Metaprogramming/**`, `Examples/Text/Grammar/*`. Corpus: `Reflect` 2, `Mod` 3 | `inspect`, `ast`, `importlib`, `dataclasses`, `typing` | `std::any` | none | `std.meta`, `std.zig` (parser), `@typeInfo` | `reflect`, `go/ast`, `go/parser`, `go/types`, `plugin` | **Jet ⊇.** A grammar engine is in no peer's standard library. |
| Memory and targets | `core.mem` (+ `.native`), `core.target`, `core.rt`. Goldens: `Examples/Memory/**`, 76. Corpus: `Mem` 5, `Rt` 1 | `ctypes`, `array`, `memoryview` | `std::alloc`, `std::ptr`, `std::mem` | `<stdlib.h>`, `<string.h>`, `<stdalign.h>` | `std.mem`, `std.heap` (`SafeAllocator`, new in 0.17) | `unsafe`, `runtime`, `weak`, `unique`, `arena` (experiment) | **Jet ⊇** for allocator families. **Unknown:** the tier classification of `core.mem` items (`#3548` c36-c38). |
| Build, packaging, VCS | `core.build`, `.package`, `.git`, `.target`. Goldens: `Examples/Metaprogramming/BuildTime/*`, `Examples/Systems/Process/GitLand.jet`, `Examples/Tooling/LicenseExpressions.jet` | `sysconfig`, `venv`, `zipapp`, `importlib.metadata` | none | none | `std.Build` | `go/build`, `debug/buildinfo`, `runtime/debug` | **Jet ⊇.** `core.git` is in no peer's standard library. |
| Auth, vault, units, compute | `core.auth`, `.crypto.vault`, `.units`, `.compute` (+ `.solve`). Corpus: `Auth` 17, `Units` 36, `Compute` 65. Cells: Fft4096, TensorMap4k | none (NumPy is excluded) | none (`std::simd` is nightly-only, excluded) | none | `@Vector`, `std.simd` | `simd` [unverified: whether it is still a GOEXPERIMENT in 1.27] | Jet-only domains. Compute is owned by `#6408`; both compute cells are unmeasured. |

## Declared exclusions

| Peer surface | Peers | Why it is not a Jet Core gap |
|---|---|---|
| Memory-mapped files (`mmap`) | Python `mmap`, Zig `std.posix.mmap`, C POSIX `mmap` | Another process can change a mapping under a safe borrow. Jet's checked `read_into` file reads (the `performance-surface-read-into-*` evidence) cover the speed case. Only Python offers it as a portable high-level API. |
| `frozendict` and `sentinel` built-ins (Python 3.15, PEP 814 and PEP 661) | Python | These are language-level. Jet values are immutable unless written `^`, and its enums cover the sentinel use. |
| Sequence diffing beyond unified diff (`difflib.SequenceMatcher`, `ndiff`) | Python only | Jet's `core.testing.unified_diff` covers the common use (test output). No other peer has it. |
| Portable SIMD vector types | Zig `@Vector`, Go `simd` | This is a language and compute question, not a library one. It is routed to the compute owner (`#6408`) and the kernel work. |
| Bounds-checked C interfaces (Annex K) | C (optional) | Jet bounds checks every access already. |
| Tk-style native widget toolkit (`tkinter`) | Python | `core.ui` is Jet's UI surface, so there is no second toolkit. |

## Selected gaps

These are the inputs to the card's c2 criterion. None of them has a ratified contract. Each proposed public API needs a Tower ballot before any build.

### G1: reading xz, LZMA and bzip2 streams

- **Same program.** Download a `.tar.xz` source release and list its entries. That is `tarfile.open(mode="r:xz")` in Python, and `std.compress.xz.Decompress` piped into `std.tar` in Zig. In Jet today it fails: there is no decoder.
- **Proposed Jet contract.** Follow Jet's own `core.compress.gzip`/`zstd` shape, not a peer's spelling. Decoding only, with no encoders, the same scope as Go's `bzip2`.
  - **Beginner path:** `core.compress.xz.decompress(data: [U8]) -> [U8] XzError!`, plus `decompress_file`. The `XzError` cases are `Corrupt`, `Limit` and `Unsupported` (an unknown filter or check).
  - **Expert path:** `xz.reader(input, max_output:)`, a streaming `XzReader<R>` that enforces the caller's output ceiling before it writes each byte. That is the rule `#3551` c10 sets for the inflater.
  - bzip2 is the same shape under `core.compress.bzip2`.
- **Owner.** `#3551` (Core specialized, which owns the compress/archive split). A new module needs a ballot.
- **Proof.**
  - `Examples/Systems/CompressXz.jet`/`.out`, golden on O0, O1 and O2.
  - A run fixture that holds a decompression bomb at the ceiling with `XzError.Limit`.
  - Corpus rows under `Tests/Conformance/Corpus/Core/Compress/`.
  - No performance cell: speed did not motivate this gap.

### G2: post-quantum key exchange and signatures

- **Same program.** A TLS 1.3 client connects to a server that offers only the hybrid group X25519MLKEM768. Go's `crypto/tls` and Zig's `std.crypto.tls` (`hybrid_kem`) negotiate it. Jet's `core.net.tls` offers x25519, P-256 and P-384 only (`Core/Net/TLS.jet:1226-1227`), so the handshake fails.
- **Proposed Jet contract.**
  - **Beginner path:** no API change. The TLS policy adds X25519MLKEM768 as the preferred group, with x25519 as the fallback, so every `net.tls.connect` gets it. The peer-identity receipt reports the negotiated group.
  - **Expert path:** `core.crypto.expert.mlkem768_*` (keygen, encapsulate, decapsulate) and `mldsa65_sign`/`verify`, with raw key bytes. They follow the existing `x25519_raw`/`ed25519_*` expert pattern.
- **Owners.** `#3548` for `core.crypto`, and `#3549` for `core.net.tls` defaults (c15-c16).
- **Ballot questions.** Is the hybrid group a default, or opt-in through `with_groups`? Does ML-DSA ship now or later?
- **Proof.**
  - Known-answer vectors from FIPS 203 and FIPS 204 as corpus rows.
  - A TLS golden against a local hybrid-only server, on every tier.
  - A key-exchange micro-cell. The speed comparison is the handshake cost against Go.

### G3: mail sending (owner question)

- Python (`smtplib`, `email`) and Go (`net/smtp`, frozen) have it. Rust, C and Zig do not.
- **Options:**
  - (a) Core gains `core.net.smtp` plus a MIME message builder. The beginner path is `smtp.send(message, via: server)`; the expert path is a session with explicit STARTTLS and authentication.
  - (b) It stays out of Core as a provider or battery package, and this audit records the exclusion as ratified.
- **Recommendation:** (b). Mail delivery depends on providers and policy, and Go has frozen its package.
- **Owner:** `#3549` either way.

### Withdrawn candidates

Earlier scouting raised these from documentation alone. Current source contradicts each one:
- Big integers: Jet's `Int` has no fixed width.
- Generic sets, deques and priority queues: prelude `Set<T>`, `Queue<T>` and `PriorityQueue<T>`.
- A time-zone database: `Core/Time/Tzdb`.
- A linear-time regex: `Core/Regex/Regex.jet`.
- UUID v7: `core.crypto.uuid.v7`.
- File locks: the FileLock handles from `#3549` c11.

## Performance cells

These need matched comparisons; the card's c3 criterion covers them. Status is historical (`status.json`, 2026-09-03/21). None was re-measured here.

| Cell | Entry | Verdict then | Owner |
|---|---|---|---|
| `text.kernel` | Wordfreq | loss | #2865 |
| `text.regex-kernel`, `text.regex-find-all-large` | RegexLogscan, RegexFindAll4mb | loss | #3262, #6476 |
| `time.script`, `time.notebook` | Tzreport | loss | none found; needs an owner |
| `files.script` | Bulkrename | loss | none found; needs an owner |
| `files.orchestration` | Procpipe | loss | none found; needs an owner |
| `cli.app`, `formats.json-app` | TaskfileCLI | loss (the `aot` tier won; `run` lost) | #6087 |
| `netserv.client`, `netserv.service` | HTTPClient, HTTPService | loss / unmeasured | #2873 |
| 16 other cells | — | unmeasured | #2858 (the measurement gate) |

The measurement manifest has no slot for a matched Rust peer, so Jet-to-Rust ratios can't be gated yet (`#6452`).

## Unknowns kept open

- **Peer locators marked [unverified]:** Go 1.27's TLS default group, and Go 1.27 `simd` experiment status.
- **Core domains with no golden at all.** By the golden scan, none of these modules is imported by an `Examples/**` golden:
  - `core.context` (empty);
  - `core.units` (corpus only);
  - `core.plugin`, `core.mod`, `core.meta` (corpus only, or none).
- **Every Jet evidence cell is unrun on this tree** until the commands below pass.

## Proof commands

These run the Jet evidence the domain tables cite. The corpus rows (`Tests/Conformance/Corpus/Core/*`) are bound to ledger rows by `Tools/Agent/CoreSurfaceLedger.jet`; I found no `jet test` profile that runs them, so this list leaves them out.

```
jet test Compiler --profile golden --filter Text/
jet test Compiler --profile golden --filter Math/
jet test Compiler --profile golden --filter Collections/
jet test Compiler --profile golden --filter Crypto/
jet test Compiler --profile golden --filter Systems/
jet test Compiler --profile golden --filter Network/
jet test Compiler --profile golden --filter Data/
jet test Compiler --profile golden --filter Serde/
jet test Compiler --profile golden --filter Concurrency/
jet test Compiler --profile golden --filter Memory/
```
