# Design review: stop edges of different lines share no layout (#7071 c10)

## Symptom

`Tests/Run/Ownership/ReleaseDeferClosePanic.jet` printed its backtrace
frame as `fail at ReleaseDeferClosePanic.jet:20` on the golden O0 tier
and `:21` on O1, O2 and a plain `jet run`. `close(second)` panics while
`panic("stop")` on line 21 unwinds `fail`.

## Cause

The golden kit runs with `JET_OPT_VERIFY=1`. That turns off the
copy-and-patch fast O0 (`built.program.fast_o0 = false` in
`JetCLI/Source/CLI/Host.jet`), so the golden O0 tier compiles through
the full selector (`X64Select.jet`). A plain `jet run` uses fast O0.

The full selector lays out each stop edge (the cleanup after a stop
poll) once per distinct `ir_x64_pad_key`. That key covered "op and
operands, lines aside". `fail` has two stop polls, one after
`print("body")` on line 20 and one after `panic("stop")` on line 21.
Their cleanup edges are op-for-op alike (`jet_rt_cleanup_enter`,
`close(second)`, `close(first)`, leave, return), so the second edge
jumped into the first one's code. That code's line rows are line 20. The
return address of the deferred `close` call therefore names line 20 for
both stops, and the backtrace's `fail` frame reads `:20`.

O1 and O2 hide this because `close` is inlined there, so no call of the
shared code sits in the backtrace. The sharing itself happens on every
tier that uses the full selector.

## Fix

- `ir_x64_pad_key` now keys each instruction's code line (its source
  line, call-site row and inline site) next to its op code.
- The key starts with the source line in force at the key's first
  instruction. For a whole edge that is the edge's If line; for a shared
  tail it is the last line before the tail.
- `ir_x64_pads` starts each edge's code with a line row for its If, the
  stop point. An edge instruction with no line of its own is then named
  by the stop and not by whatever code was laid out just before it. The
  key's first word describes exactly that row.

So equal keys still mean equal edges, now including their line tables.
Edges on one line still share; edges of two lines never do. No other
part of the selector reads the key.

## Alternatives rejected

- **Key the line only for call instructions.** Any instruction that can
  stop (a bounds check or overflow trap in an edge) reports its line
  too, and a partial rule would leave "equal keys, different line
  tables" possible.
- **Share code but emit per-edge line tables.** One code address can
  have only one line row, so this cannot work.
- **Make golden O0 use fast O0.** That would hide the bug instead of
  fixing it. Which backend the golden O0 tier tests is a separate
  question, noted in the card evidence.

## Cost

Edges from different lines no longer share code, which grows text only
in functions with several identical stop edges on different lines. The
measured size delta is in the card evidence
(`close/Card7071-c10.md`).

## Invariants

- I9: one frame line on O0, O1 and O2.
- No diagnostics are added (I4 not engaged).
- Greenfield: no flag, no fallback.
