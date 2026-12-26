# `core.crypto.password_hash` performance receipt — 2026-12-26

Host: Linux 7.2.8-cachyos, x86-64, AMD Ryzen 9 7950X3D (16 cores / 32 logical CPUs).
Compiler: `jet a0.0.47-dev`, executable SHA-256 `7ef0fd3ae2ca1306d9e4a8dd2d859b50c4d0816870079566ce0fc8e998c2e5bb`.
Base tree: `dev` (`3c595233950`) with `Core/Crypto/ExpertEngine.jet` updated so `C_BLAKE2B_IV` is `[U64]` and `argon2_mapping` multiplies in `U64`.

## Scope

`core.crypto.password_hash` runs RFC 9106 Argon2id with default parameters `m=65536` KiB (64 MiB), `t=3` passes, `p=1` lane, 16-byte random salt, and 32-byte key output. In `Core/Crypto/MD.jet` (`sha512_blocks`) and `Core/Crypto/ExpertEngine.jet` (`blake2b`, `blake2b_compress`, `argon2id_raw`), SHA-512, BLAKE2b, and Argon2id operate on `U64` words with pre-allocated scratch buffers, no bigint spill, and no per-block list allocation.

## Reproduction

Write a minimal package (`authority: { allow: [IO, Rand] }`) calling `core.crypto.password_hash` once:

```jet
use crypto: core.crypto

run: fn() {
    pw: crypto.Secret.from_text("correct horse battery staple")
    stored: crypto.password_hash(pw) !! panic("{err}")
    phc: stored.text.split("$").to_list()
    print("{phc[1]} {phc[2]} {phc[3]}")
}
```

Build and time three runs per optimization level pinned to CPU 8 (`taskset -c 8`), measuring wall time (`time.perf_counter_ns`) and peak RSS (`os.wait4` `ru_maxrss`):

```sh
JET_TOOLCHAIN_ROOT="$S" "$JET" build -O0 "$WORK/bench-pwhash" --output-dir "$WORK/out-o0"
JET_TOOLCHAIN_ROOT="$S" "$JET" build -O1 "$WORK/bench-pwhash" --output-dir "$WORK/out-o1"
JET_TOOLCHAIN_ROOT="$S" "$JET" build --release "$WORK/bench-pwhash" --output-dir "$WORK/out-o2"
JET_TOOLCHAIN_ROOT="$S" "$JET" build --release Examples/Crypto/PasswordAuth.jet --output-dir "$WORK/out-pwauth"
```

## Measurements

Each `password_hash` run prints `argon2id v=19 m=65536,t=3,p=1` (1 Argon2id call). `Examples/Crypto/PasswordAuth.jet` performs 1 `password_hash` and 3 `password_verify` calls (4 Argon2id calls at `m=65536,t=3,p=1`) plus X25519 sealing. Measurements were taken under `box.sh 4` (`nice -n 12`, CPU 8) on a shared active host.

| Program / Tier | Run 1 (ms) | Run 2 (ms) | Run 3 (ms) | Median (ms) | Peak RSS (KiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| `password_hash` (`-O0`) | 2892.74 | 2955.70 | 3094.79 | 2955.70 | 148184 |
| `password_hash` (`-O1`) | 1093.93 | 1047.48 | 1319.94 | 1093.93 | 147892 |
| `password_hash` (`--release`, O2) | 1280.24 | 1149.75 | 1267.08 | 1267.08 | 147932 |
| `PasswordAuth.jet` (`--release`, 4 calls) | 3528.18 | 3155.46 | 2878.06 | 3155.46 | 148172 |

## Verification

- `Core/Crypto/ExpertEngine.jet -O1`: 16 passed, 0 failed, 0 skipped.
- `Core/Crypto/MD.jet -O1`: 5 passed, 0 failed, 0 skipped.
- `jet test Compiler --profile golden --filter Crypto/`: 45 passed, 0 failed (15 programs on O0, O1 and O2). No hash golden changed. `CryptoErrorRun.err.out` names line 792 instead of 463: the same statement, moved by earlier edits to `Core/Crypto/Crypto.jet`.
