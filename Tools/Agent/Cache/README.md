# Agent runtime and cache maintenance

All mutable development output belongs under `$JET_STATE_ROOT`.
`$HOME/.cache/jet` is reserved for Jet's own cache. Code lives in this repository;
cache script copies remain temporarily for running agents, not as new tooling homes.
`JET_REPO` overrides the checkout derived from these tools.

```sh
jet Tools/Agent/Cache/Lanes.jet small node your-small-job.mjs
jet Tools/Agent/Cache/Lanes.jet heavy 8 command args
jet Tools/Agent/Cache/Lanes.jet jet check path/to/program.jet
```

- `Lanes.jet small` gives four capped small-job slots (`LANES_MEM`, 1G..8G,
  default 3G); `Lanes.jet heavy GB` gives two heavy slots capped at GB (at most
  12). `Lanes.jet jet` runs `$JET` (default the frozen `scratch/jet-current`
  binary) in three serialized slots; `SAFE_JET_MEM` (default 6G) and
  `SAFE_JET_TIMEOUT` (default 300 s, exit 124) override it. Each job runs in a
  memory scope of its own (a cgroup v2 scope, `memory.max` = the cap, no
  swap); where this user has no cgroup v2 scope it runs directly with each
  process's address space capped at the cap (exit 125 at the cap). Slots are exclusive file
  locks under `$JET_STATE_ROOT`.
- `Lanes.jet guard` is an opt-in long-running emergency guard: below 7 GiB available
  RAM it kills the largest eligible compiler/build process and logs the action.
  Only Main should start it; it is not a substitute for job memory caps.

Do not remove compatibility symlinks or old cache script copies until Main has
rolled over live agents and rebuilt the coupled bootstrap host.

Jet/Jetpack product state in `~/.config/jet` and `~/.cache/jet` is not agent
scratch; any product-storage relocation requires a separate owner decision.
