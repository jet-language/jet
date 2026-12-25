# Core domain contracts

This reference holds detailed Core library behavioral contracts for SQL
statement safety, cryptography, HTTPS and graphics, `Bytes`, `core.math`,
`core.sys`, and typed data queries alongside
[the language specification](../spec.md#core-library),
[the core-library reference](core-library.md), and
[the vocabulary](../vocabulary.md).

## SQL statement safety

Database operations carry three safety layers on top of `DB.Read`, `DB.Add`,
`DB.Replace`, and `DB.Schema`. A `SQL` value is exactly one statement, and its
record names its statement class (`Query`, `Mutation`, `Schema`, or
`Dynamic`), its dialect, template, bindings, effects, result kind (`Rows` or
`Count`), provider and schema identities, its audit, and its all-rows intent.
A `SQL{…}` literal's class is read from its statement when it compiles: a
reading statement is a `Query`, a row change is a `Mutation` (one with
`RETURNING` also returns rows), and any reachable table or setting change is a
`Schema` statement; transaction control and several statements are refused.
Each database method takes only the classes it can run — `query`/`query_one`
take rows-returning statements, `live` takes a `Query`, `execute` takes a
`Mutation`, and `db.migrate` takes `Schema` steps — refusing a literal written
as the method's argument at compile time (E2728 at the method's name) and any
value's class when it runs. Decoding a `SQL` value
runs the statement checker again and refuses a record whose facts its text
does not have
([Tests/UI/sql_class_mismatch.jet](../../../Tests/UI/sql_class_mismatch.jet),
[Tests/Cases/SQL/statement_class_enforcement_and_transport.case](../../../Tests/Cases/SQL/statement_class_enforcement_and_transport.case)).
A literal `UPDATE` or `DELETE` must carry its own `WHERE`; `WHERE true` spells a
change to every row
([Tests/UI/sql_missing_where.jet](../../../Tests/UI/sql_missing_where.jet),
[Tests/Cases/SQL/guard_missing_where_and_all_rows_intent.case](../../../Tests/Cases/SQL/guard_missing_where_and_all_rows_intent.case)).
A `Query` literal handed to `query`, `query_one` or `live` inside a loop over
database rows (a list of `[String:DBValue]` rows or a typed table's `Query`)
is the L0308 warning: each row costs one more query
([Tests/UI/sql_query_in_row_loop.jet](../../../Tests/UI/sql_query_in_row_loop.jet)).
`SQL.raw(text, omit_where: false)` is the one audited raw-SQL escape: it requires
an `#Raw("…")` region, makes a `Dynamic` statement whose audit survives
transport, and is checked each time it runs; raw text without `WHERE` changes
every row only with `omit_where: true`
([Tests/UI/sql_raw_requires_gate.jet](../../../Tests/UI/sql_raw_requires_gate.jet),
[Tests/Cases/SQL/raw_gate_and_transport.case](../../../Tests/Cases/SQL/raw_gate_and_transport.case)).
The schema route `db.migrate` requires `DB.Schema`
([Tests/UI/db_schema_authority_required.jet](../../../Tests/UI/db_schema_authority_required.jet),
[Tests/Cases/SQL/schema_authority_routes.case](../../../Tests/Cases/SQL/schema_authority_routes.case)).

## Opaque cryptographic values

`core.crypto` exposes opaque, move-only `Secret`, `SigningKey`,
`X25519SecretKey`, and `SharedSecret` values. They cannot be compared with
ordinary equality, cloned, hashed, printed, reflected, or serialized. Constant-
time operations are the comparison API. Raw bytes leave an opaque value only
through explicitly named expert exposure functions.

The expert surface names `xchacha20poly1305_seal/open`,
`aes256gcm_seal/open`, `ed25519_sign`, `ed25519_verify_strict`, `x25519_raw`,
`hkdf_sha256_raw`, `argon2id`, `secret_bytes`, `signing_key_bytes`,
`x25519_secret_bytes`, and `shared_secret_bytes`. Every expert call is
lexically inside `#Raw("reason")`; importing the module does not open that
gate. AEAD authentication failures use `CryptoError.OpenFailed`; X25519 rejects
an all-zero shared secret. HKDF output is at most 8160 bytes. Argon2id accepts
8192–262144 KiB, 1–10 iterations, 1–8 lanes, `memory >= 8 * lanes`, and
`memory * iterations <= 1048576`; salts are 8–64 bytes and output is 16–64
bytes. Invalid expert parameters use the `CryptoError` family.

A bound the compiler can see is checked at the call: an
argument outside one of the bounds above, or outside `hkdf_sha256`'s 0–8160-byte
length or `pbkdf2_hmac`'s 1–67108864-byte key length and at-least-one
iteration count, is E2702 (`Crypto API misuse`, with the operation, the bound
and the value), not a `CryptoError` at run time. The compiler sees a written
Int literal, and a byte argument's length when it is a list literal or a
fixed-length `[U8#N]` value; expert keys, secrets and public keys are 32
bytes, Ed25519 signatures 64, AES-GCM nonces 12 and XChaCha20 nonces 24.
E2702 is considered only once every other check passes: the argument's own
type error, an expert call's missing `#Raw` gate (E0510), an effect error,
or any other error is reported instead, and the call's own failure
propagation is not reported beside its E2702. A value only known at run time
still reaches the operation's own check.

`sealed.seal(recipients, source, destination)` and
`sealed.open(identity, source, destination)` (`core.files.sealed`) have unit success and the
explicit `FileCryptoError!` contract. The identity is read-borrowed rather than
moved. Both use the recipient-based JETC v2 envelope. The fixed prefix is `JETC`,
version 2, kind 1, suite 1, flags 0,
followed by little-endian header and body lengths. The authenticated header
contains a 16-byte file id, an ephemeral X25519 public key, a 16-byte nonce
prefix, a fixed 1 MiB chunk size, 1–256 canonical recipient stanzas, no
metadata, and its tag. Body records contain little-endian length, final flag,
ciphertext, and tag. Non-final records are exactly 1 MiB, and an exact multiple
has one empty final record. Readers bound declared sizes before allocation and
accept only safe-open v2.

Sealing snapshots and revalidates a no-follow regular source before requesting
randomness. Seal and open stream one authenticated chunk at a time, poll
cancellation between chunks, zeroize secret and plaintext buffers on every
exit, and publish with atomic no-overwrite semantics only after authentication
and durable staging. Safe-open identity, framing, recipient, and authentication
failures collapse to `FileCryptoError.OpenFailed`; no partial destination is
published. A target without the required native bridge fails closed rather than
claiming filesystem JETC support.

## HTTPS and graphics

`core.net.fetch` and `core.http.client` support `https://` through the rustls
bridge and system certificate roots. Plain `http://` remains available for
loopback and existing endpoints. Handshake, trust, and missing-root failures
are E4201, E4202, and E4203. Advanced client configuration belongs in
`core.net.tls`. HTTPS serving is an explicit labeled argument:
`Server.serve(addr, mux, tls: Server.tls(cert, key))`; an unlabeled TLS value is
rejected so the transport choice is visible at the call site.

`core.ui` windows draw through the `Frame` of each loop turn, rasterized in Jet
the same way on every backend.
`clear_background`, the 2D shapes (pixels, rectangles with outlines, gradients
and rounded corners, lines, circles, ellipses, rings and sectors, triangles and
regular polygons) and `draw_text` (anti-aliased Atkinson Hyperlegible Next at
any pixel size, whose width `measure_text` reports without an effect) paint a
premultiplied RGBA canvas the size of the window by core.ui's one blend rule,
source-over on the sRGB bytes (each byte becomes `s + (d * (255 - a) + 127) / 255`
for the premultiplied source byte `s`); the frame presents the
canvas when the next frame begins unless the program presented its own pixels.
`load_texture_atlas` decodes the atlas's PNG texture in Jet, and `draw_sprite`
blits a named region of it onto the canvas. The collision checks
(`check_collision_*` and `get_collision_rec`) are pure `Float` functions that
need no effect, as are the CPU image functions (`gen_image_*`,
`get_image_color` and `image_*`), which change an `Image` in place through `^`;
`window.load_image_from_screen()` copies the canvas. `core.game` is
scene-first: `game.Scene.new`, `scene.assets.image` and `sound` (each takes an
`Asset`, a file of a `#Dir` folder),
`scene.input.bind`, `scene.component<T>()`, `scene.query<T...>()`,
`game.Replay.record`, `game.Backend.headless`, and `game.run` provide
deterministic headless replay with a frame hook.


## `Bytes`

`Bytes` is a growable byte builder with one read cursor. End of input is
`position == len`.

```jet
buffer: Bytes.with_capacity(128)
buffer.write([65, 66])
print(buffer.string())
```

Its constructors and methods are the `Bytes` rows of the builtin registries,
[`BuiltinStatics.jet`](../../../Compiler/JetFoundation/Source/Registry/BuiltinStatics.jet)
and [`BuiltinMethods.jet`](../../../Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet).
String-like operations decode UTF-8 lossily and then use String behavior.

Consuming typed reads remain on `Reader` (core.term's cursor, which
`Reader.over` makes); terminal output remains on the `core.term` writer.
`Bytes` does not introduce a second reader or writer hierarchy. See
`Examples/Systems/Bytes.jet`.

## `core.math`

`core.math` supplies floating-point and whole-number helpers: the base libm
family, inverse hyperbolics and accurate near-zero forms, classification and
neighbor operations, decomposition pairs such as `sin_cos` and `frexp`,
special functions, checked/saturating/wrapping integer families, and exact
ratios. Exact ratio values expose numerator, denominator, string, float, zero,
and arithmetic operations.

The base libm family's transcendental functions (trigonometric, inverse
trigonometric, hyperbolic, inverse hyperbolic, exponential and logarithmic
functions, `cbrt`, `hypot` and Float `pow`) are correctly rounded Jet source in
Core, so each result has the same bits on every build level and on the web.
The runtime computes only the exactly rounded `floor`, `ceil`, `trunc`,
`round`, `fmod`, `fma` and `sqrt`, in Jet ported from musl 1.2.5, and imports
no C math symbol.

`round` returns the nearest integer with an exact half away from zero
(`-2.5` becomes `-3`, and `2.5` becomes `3`). For `min` and `max`, one NaN
operand yields the non-NaN operand; two NaN operands yield NaN. Examples are
`Examples/Math/MathAudit.jet`, `more_math.jet`, and `fraction.jet`.

## `core.sys` and process boundaries

System facts and process identity live in `core.sys`; environment variables and
cwd/home are also `core.sys`. Subprocess execution and exit status live in
`core.process`. Reading system facts, a process's IDs, CPU policy and time, and
the user and group databases needs no gate. POSIX process and session control
(forking, changing user, group, session, or scheduling, signals, waiting, pipes,
and the wall clock) requires an audited `#Raw("...")` region and a host-OS
target gate. [`Core/Sys/Sys.jet`](../../../Core/Sys/Sys.jet) declares each
operation with its effect row.

These helpers do not emulate POSIX semantics on Windows. Examples are
`Examples/Systems/Process/OSFacts.jet` and `os_process_control.jet`.

## Other core contracts

`core.compress.gzip` and `core.compress.zstd` are the byte-stream codec homes;
`core.archive` owns ZIP and tar container operations and does not re-export a
codec.

Core source boundaries preserve their ownership and failure contracts:
HTTP response construction moves each selected `Body` and `Headers` owner
once, without flattening streaming bodies. Cryptographic
envelopes reuse the private fixed-limb primitives without exposing new expert
exports, and data value serialization sorts owned object entries without a
closure that consumes the object it must subsequently render.

`Query<T>` is the typed carrier for ordinary list results, checked readers, and
checked SQL. `data.query(rows)` and the SQL form produce the same carrier;
`collect` materializes an ordinary `[T]`. Query operations retain typed
callbacks and plan order. `inner_join` preserves duplicate-key multiplicity;
`left_join` preserves every left row and uses `R?`; `group_by` produces one
`Group<K, V>` per key, in ascending key order, so `K` must be Comparable.
`DataStream<T>` is one-shot and fallible, and `DataLoader<T>` is
stateful and typed. There is no public `Table<T>`, `Series<T>`, `LazyFrame<T>`,
or `DataGroup` carrier.

