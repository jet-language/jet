# Hosted Jetpack engine build receipt — 2026-12-26

Linux 7.2.8-cachyos, x86-64, 32 logical CPUs. Source archive
`0c885051f26dda757e60d83394f8b76c66d0bcba`, verified against Git.
Jet a0.0.47-dev executable SHA-256
`da15ba6794574ad685d6c87a34cb9f47bf0c81105ca58e616a732705796c92f9`.
It was built from `84727070751ae2052f32bb0ba161dd0f8fc76b13`, whose
`Compiler`, `Core` and `Jetpack` trees are identical to those of the archive.

## Reproduction

Set `run` to a fresh absolute directory for each run. Give it empty home, cache, state,
scratch, target and temporary directories. Keep the OS file cache enabled.
Set `JET_BIN` to the compiler and `JET_TOOLCHAIN_ROOT` and
`JETPACK_TEST_REPO_ROOT` to the archive root. Run from that root with
the compiler on PATH and a 12-CPU quota.

```sh
export JET_BUILD_THREADS=12 JET_SCHEDULER_THREADS=12
export JET_TRACE_FILE="$run/trace-%p.json"
JETPACK_BOOTSTRAP_SCRATCH="$run" JETPACK_BOOTSTRAP_TEST_AREAS=Engine,Services,Image,CLI \
  jet Jetpack/Bootstrap/Assemble.jet hosted
(cd "$run/hosted/project" && unset JET_TOOLCHAIN_ROOT && jet build src/jetpack.jet)
```

## Measurements

All three fresh assemblies and builds finished within 30 seconds. Other
batch starts were held. An existing Process golden test and its child
continued running. The host was 90.9% idle over the two seconds before
the first assembly.

Wall time covers both commands, including the first run. CPU time includes
child processes. Peak RSS is the maximum reported in the build trace.
Load is the one-minute average before each run. Idle is
the host CPU idle share during each run. Jet counts include jet, jet-bare
and jetpack processes immediately before and after each pair.

| UTC | Assembly s | Build s | Total s | CPU s | Build peak RSS KiB | Load | Idle | Jet before/after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 11:01:57 | 3.047 | 15.881 | 18.928 | 80.976 | 4313056 | 7.97 | 78.5% | 2/2 |
| 11:02:16 | 2.642 | 15.917 | 18.559 | 81.276 | 4315508 | 6.82 | 77.5% | 2/2 |
| 11:02:35 | 2.651 | 15.918 | 18.569 | 81.492 | 4311984 | 6.82 | 77.0% | 2/2 |

Selected top-level build trace spans in wall seconds. Startup, teardown
and smaller spans account for the rest.

| Phase | Run 1 | Run 2 | Run 3 |
| --- | ---: | ---: | ---: |
| load + register | 2.119 | 2.009 | 2.044 |
| sema.check + comptime | 2.256 | 2.238 | 2.241 |
| sema.finalize | 5.348 | 5.388 | 5.374 |
| lower | 0.136 | 0.137 | 0.133 |
| ir.build | 1.326 | 1.275 | 1.299 |
| ir.opt | 2.022 | 2.141 | 2.132 |
| ir.x64 + ir.object | 0.772 | 0.815 | 0.818 |
| native.link | 0.139 | 0.148 | 0.139 |

All three engines had SHA-256
`e6edfcc537d7b77a6713808e2f5779bba1d26d0adf41fd15bb352d31167cd533`.
