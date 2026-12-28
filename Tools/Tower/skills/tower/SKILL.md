---
name: tower
description: >-
  Operate one Tower card or the general board when no focused Tower skill owns
  the request. Use for board reads and writes such as status, questions,
  criteria, phases, logs, and ratified decisions; route setup, ballots, prep,
  ranking, and burndown to their focused skills.
---

# Tower — route board operations

Tower is the shared project board and the source of truth for work state. This
skill handles a bounded board read or write. It does not preload campaign,
maintenance, or sibling-skill procedures.

## Contract

- **Requested outcome:** The requested board operation is recorded and read back
  with truthful state and authority.
- **Supplied inputs:** The user's board request, fresh state, card or decision
  context, owner guidance, and the nearest project rules.
- **Allowed child result:** Focused Tower skills return only their declared
  queue, plan, ballot, setup, closeout, or proof result. They do not become a
  second board owner or create competing state.
- **Completion owner:** `tower` owns board reads and writes. Owner guidance
  owns shared dispatch, integration, proof, and closure authority.
- **Stopping condition:** Stop after the requested operation is written, read
  back, and accounted for. Do not implement, start a server for the owner, or
  hand-edit Tower state.

## Route first

Load only the route that matches the request:

| Request | Route |
|---|---|
| Initialize, import, or inspect first-run `config.json` | [tower-setup](../tower-setup/SKILL.md) |
| Resolve a genuine owner-only choice | [tower-ballot](../tower-ballot/SKILL.md) |
| Prepare plans or ballots for a requested scope | [tower-prep](../tower-prep/SKILL.md) |
| Rank or reorder the requested `workOrder` queue | [tower-rank](../tower-rank/SKILL.md) |
| Execute an explicitly requested scope and close cards | [tower-burndown](../tower-burndown/SKILL.md) |
| Dispatch workers, integrate, prove, or run milestone closeout | [orchestration](../../../../.agents/skills/orchestration/SKILL.md) |

If no focused route matches, keep the operation here. A board-only close or
read is not an execution request; a routine implementation detail under an
approved contract is not a ballot.

## Board law

- Never edit `Tools/Tower/.tower/*.json` by hand. Use the non-serve Tower
  CLI, which validates, locks, versions, backs up, and logs writes.
- Agents use the non-serve CLI against the main board. **Only the owner starts
  `tower serve`**. Use HTTP only when the owner already started the server and
  the task explicitly requires it. Never start it or open a browser for the
  owner.
- Pass `--by <agent>` on every write. Pass `--expect-rev REV` for a
  read-modify-write; on a conflict, re-read and retry from the new revision.
- Read every requested write back. Confirm the affected state, revision,
  attribution, and linked card or decision before calling the operation done.
- The owner alone ratifies. Before any claim or execution, inspect the computed
  actor as well as the lane. Skip `who: owner`, including owner-acceptance
  `verify` cards with `needsAcceptance`, and skip frozen cards. An agent may
  supply requested evidence, but cannot approve, dispatch, or close the owner's
  acceptance work. Fresh ungated agent work needs no activation step; ratified
  decisions are immutable history.
- Close only after integrated focused proof supplies concrete criterion
  evidence and no contradictory blocker remains. Do not add a per-card review,
  duplicate proof, broad suite, or technical `verify` step.
- Criterion evidence names the landed commit on `dev` or `master`; scratch
  output alone is refused (`E_EVIDENCE`), at `--meet` as at close. A row with
  no code to land declares `--kind decision|duplicate|obsolete` and names the
  ratified decision, the surviving card, or the reason. A row that belongs on
  another card moves with `--move n --to '#M'`, which keeps both rows linked.
- Name a row by its stable `n` (`--meet n`, `--reopen n`, `--edit n`, `#N cK`),
  read from `tower card show`. `n` equals the row's place in the list only
  until a row is deleted.
- A row's proof is a field, not a sentence: `--proof "jet test Compiler
  --profile cases --filter F"` on `--add` or `--edit n`. `tower prove --card
  '#N'` prints the plan; add `--yes --jet PATH --tree DIR --commit SHA --by X`
  to run it at a landed commit and meet the passing rows.
- A speed, latency or size row whose tool also measures a peer is judged
  against that peer for each measure: Jet's value is at most the peer's
  (Jet/peer at most 1.00, the AGENTS.md performance gate). A fixed bar such as
  "under 100 ms" may sit beside the peer bar, never replace it; meeting it
  while the peer is faster leaves the row open.
- Board text names a Jet diagnostic by its name, `Jet.Name`, with its E-code
  at most as the alias beside it.
- A row that waits on other work says so: `--blocked-by '#M'|'#M cK'|D-ID` on
  `--add` or `--edit n`. The wait ends by itself when the blocker resolves;
  `--unblock n` ends it by hand.
- Work the epoch chain: `tower chain` names the active epoch (three agents) and
  the next (one agent); `tower closest` lists the cards nearest to done.
- Board text never names this machine's home, user, host, email or mounts
  (#6564 c5). Write `~`, `$JET_SCRATCH_ROOT`, `user` or `devhost` instead; a
  write that adds one is refused (`E_PERSONAL_INFO`) with the text to use.
- Make many board edits as one plan: `tower apply --file plan.json --dry-run
  --by <agent>`, then without `--dry-run`; it is all-or-nothing and one undo.
- End each batch of board writes with `tower board commit --by <agent>`;
  `tower board check` must pass before you hand off.

## Board model

Each card computes a lane and an actor. `decide` belongs to the owner;
`plan`/`implement`/`building` normally belong to agents. `verify` can belong to
an agent or the owner when an acceptance ballot is open. `blocked`/`frozen`/
`done` are inert. Never infer ownership from the lane name alone.
The board's open questions and decisions stay attached to their cards.

Epochs are the board's one planning axis. They are worked in `order`; each
epoch's `exitCriteria` say what finishing it means. Show an epoch as `E18` or
`E18 <name>`; the stored id stays `e18`. Milestones are targets inside an
epoch, worked in `order`; linked cards determine their progress. A milestone
is `open`, `met` or `retired`.

```sh
tower epoch list [--json]                 # in order, with exit criteria
tower epoch add e19 --name "…" --order 2 --exit-criteria "…" --exit-criteria "…" --by <agent>
tower epoch update e19 [--order N] [--exit-criteria "…" …] [--file plan.json] --by <agent>
tower epoch remove e19 --by <agent>      # refused while any card or milestone points at it
tower milestone add --epoch e19 --title "…" [--order N] [--exit-criteria "…" …] --by <agent>
tower milestone update <id> [--order N] [--epoch e20] --by <agent>   # --epoch moves its live cards too
tower milestone retire <id> --reason "…" --by <agent>                # kept for the record, out of lists
```

The owner's decisions are the only allowed bottleneck. Raise a ballot for an
unresolved owner gate, but do not wait for generic approval before working a
fresh ungated card. Use the current short/full ballot profile through
`tower-ballot`.

Substantive decisions (language/API/product behavior, scope, anything durable)
are Tower ballots. Transient or minimally impactful questions may be asked in
chat; record nothing durable from them as a decision. Card logs and briefings
may link a ballot, but cannot substitute for it.

Every ballot view opens with the decision's top-level `situation`: at most four
short plain sentences covering what a programmer sees today, the problem, and
the vote. Full ballots require it (300–1200 characters, no lists, headings, or
code blocks, at most 32 words per sentence); short ballots may add it under the
same schema. Keep evidence in `detail` and `technical`. Follow the stricter
[ballot clarity rules](../tower-ballot/references/clarity.md), then submit the
field in `--file` JSON or with `tower decision add|update --situation "…"`.
`tower brief` prints it first.

Design away the recommended option's downsides. Keep `recommendation.losses`
empty, or record each negligible remaining cost as `{loss, mitigation}` in both
the long form and reading surface. `mitigation` is plain prose explaining how we
reduce the cost; the surface requires fewer than 24 words. Tower migrates stored
loss explanations on load; do not edit board JSON by hand.

## Minimal discovery

Prefer the vendored CLI so state stays in this checkout:

```sh
node Tools/Tower/tower.mjs help
```

For an installed plugin, use the directory containing `tower.mjs` and `App/`:

```sh
node ${CLAUDE_PLUGIN_ROOT}/tower.mjs help
```

## Notifications and CLI reports

Use `notify post --title "…" --by Pip` for an update on **Now**. Briefings and
status snapshots are available through the CLI, not on **Now**.

Post the epoch chain as a **Current epochs and progress** briefing.
Refresh it at proven checkpoints and drop finished epochs. Derive progress
from card evidence, not elapsed time; a briefing summarizes Tower state and
never replaces cards or ballots. `publish` posts it, commits the board and
pushes the board branch, and exits non-zero unless `origin` then holds that
commit. A JSON status snapshot can accompany it:

```sh
node Tools/Tower/tower.mjs publish --file report.md --title "Current epochs and progress" --by Pip
node Tools/Tower/tower.mjs briefing list
node Tools/Tower/tower.mjs briefing show                 # latest; or supply its id
node Tools/Tower/tower.mjs status post --file status.json --by Pip
node Tools/Tower/tower.mjs status show
```

Use `Tools/Tower/Examples/status.sample.json` as the snapshot shape. Progress
maps labels to percentages (0–100); links use `{card:"#12"}` or
`{decision:"D-ID"}` with an optional `label`. References must exist when posted.
`updatedAt` is optional on the snapshot and each workstream; posting always
records its own timestamp and author. Snapshots replace the previous status,
not card gates. Briefings retain history; `--sections sections.json`
optionally adds an array of `{title,body,links}` markdown sections. The owner
action list always adds live, non-draft, unratified ballots (including visual
checks), so a snapshot never hides a new vote. Add `--json` for machine output.

## Contextual references

- [CLI, state, writes, and read-back](references/cli.md) when command or
  lifecycle detail is needed.
- [Maintenance and card minting](references/maintenance.md) for archive, lint,
  or new-card work.
- [Project Tower policy](../../AGENTS.md) for complete guards and authority.
- [Tower README](../../README.md) for product and installation context.
- [Orchestration closeout cadence](../../../../.agents/skills/orchestration/references/closeout.md)
  for dispatch, focused proof, and milestone tokens.

Do not read every reference by default. Return to this router after each
contextual read, then perform only the requested board operation.
