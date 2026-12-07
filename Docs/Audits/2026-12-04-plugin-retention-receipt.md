# Plugin retention receipt (2026-12-04)

This receipt records what a Component plugin retains across 1,000 and 100,000 rounds of each phase. The phases are prepare, call, failure and release. It is the evidence for those numbers. Current behavior comes from rerunning `Tests/Cases/Authority/plugin_retention_flat_across_100k_rounds.case`, whose fixture is the measured program.

Findings: every phase is flat. At round 100,000 each phase's allocator blocks and bytes equal its round-1,000 values. No managed root holds a block. The mapping count is unchanged. Resident memory grows by at most 296 kB under the alloc lens and 132 kB without it.

Compiler: `jet a0.0.46-dev` (sha256 `e17990ff3c167eb0b8295185d103434776fc4f47c3ef0fffac946feb169089e2`), on Linux 7.2.8 x86_64. Every run used `NO_COLOR=1` and an empty `JETPACK_ROOT`.

## Method

The program is `PluginRetentionFlatAcross100kRounds.fixture/main.jet`. It loads `guest.wat`, a Component with one stateful instance. `bump` adds one to a global. `trap` bumps it, then executes `unreachable`.

| Phase | One round |
|---|---|
| prepare | load a fresh instance; it is released when the round ends |
| call | call `bump` on one instance loaded before the phase |
| failure | call `trap` on that same instance; the `PluginError.Guest` is dropped |
| release | load a fresh instance, call `bump` and `trap`, then release it |

After round 1,000 and after round 100,000 of each phase, the program measures three roots:

- **Allocator.** `perf.heap_mark` keeps a heap snapshot. Under `jet perf run --lens alloc` it counts every live block of the checked heap by the line that allocated it. That includes the runtime's plugin, instance, frame and failure blocks.
- **Managed.** The snapshot's `retained` list: the blocks a Jet value still reaches.
- **External.** This process's mapping count (`/proc/self/maps` lines) and `VmRSS` (`/proc/self/status`). The guest memories and tables a load maps live here, outside the allocator.

Commands, run from the fixture directory:

```
jet perf run -O0 --lens alloc main.jet --out O0.jettrace
jet perf run -O1 --lens alloc main.jet --out O1.jettrace
jet perf run -O2 --lens alloc main.jet --out O2.jettrace
jet run main.jet
jet run --release main.jet
```

Every run printed `one instance: 200001 bumps, 100000 failed calls`.

## Allocator and managed roots

The values are the same at -O0, -O1 and -O2.

| Phase | Blocks 1k → 100k | Bytes 1k → 100k | Retained 1k → 100k | Live sites at 100k |
|---|---|---|---|---|
| prepare | 1 → 1 | 64 → 64 | 0 → 0 | one runtime block, 64 B |
| call | 11 → 11 | 1,760 → 1,760 | 0 → 0 | the shared instance (its load in `run`), 10 blocks, 1,696 B; one runtime block, 64 B |
| failure | 11 → 11 | 1,760 → 1,760 | 0 → 0 | the same |
| release | 11 → 11 | 1,824 → 1,824 | 0 → 0 | the shared instance, 10 blocks, 1,696 B; one runtime block, 128 B |

The one runtime block has no Jet line. It is 64 B through the failure phase and 128 B in the release phase, and it does not change between 1k and 100k. The `exit` snapshot has 13 blocks (1,872 B) and one retained `Unit ! Err` block, which is the program's own final result.

## External roots

Each cell is the mapping count, then resident kB, written as round 1,000 → round 100,000.

| Phase | -O0 lens | -O1 lens | -O2 lens | `jet run` | `jet run --release` |
|---|---|---|---|---|---|
| prepare | 26 → 26, 12,952 → 13,224 | 26 → 26, 12,948 → 13,120 | 26 → 26, 12,948 → 13,128 | 23 → 23, 4,772 → 4,904 | 23 → 23, 2,464 → 2,596 |
| call | 27 → 27, 13,528 → 13,824 | 27 → 27, 13,436 → 13,740 | 27 → 27, 13,444 → 13,676 | 24 → 24, 4,968 → 4,968 | 24 → 24, 2,660 → 2,660 |
| failure | 27 → 27, 14,252 → 14,268 | 27 → 27, 14,156 → 14,180 | 27 → 27, 14,232 → 14,248 | 24 → 24, 4,968 → 4,968 | 24 → 24, 2,660 → 2,660 |
| release | 27 → 27, 14,292 → 14,308 | 27 → 27, 14,184 → 14,216 | 27 → 27, 14,264 → 14,292 | 24 → 24, 4,968 → 4,968 | 24 → 24, 2,660 → 2,660 |

The call phase adds one mapping, the shared instance's guest memory, and keeps it for the rest of the run. Prepare and release map a guest memory every round and return it, so 99,000 more loads leave the count unchanged.

The largest resident growth is 296 kB, in the -O0 lens call phase, where the checked heap keeps its own bookkeeping. Without the lens, only prepare grows (by 132 kB), and the later phases stay exactly flat. The case's bound is 1,024 kB over the 99,000 rounds between the marks. Keeping 11 bytes a round, or one 64 KiB page per 6,000 rounds, would exceed it.
