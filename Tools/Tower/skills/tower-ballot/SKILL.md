---
name: tower-ballot
description: >-
  Prepare an unresolved owner-only Tower choice as a short or full ballot the
  owner can ratify from its reading surface. Use for new public syntax, APIs,
  commands, dependencies, invariant or product changes, visual direction, or
  another explicit owner gate; routine work under an approved contract is not a
  ballot.
---

# Tower — raise a ballot-ready decision

## Contract

- **Requested outcome:** A complete `short` or `full` ballot that lets the owner
  decide from the reading surface alone.
- **Supplied inputs:** The card and unresolved choice, ratified decisions,
  current and in-the-wild examples, project priorities, and the required
  profile.
- **Allowed child result:** One fresh adversarial reader from a different
  model family than the author reviews and repairs every ballot, short or
  full. The reader does not decide, publish, or open follow-on work.
- **Completion owner:** `tower-ballot` owns drafting and repair. The owner owns
  the choice and ratification.
- **Return point:** Reader results return to the ballot's readiness and
  recommendation checks.
- **Stopping condition:** Stop when the selected profile is complete, every
  loss is removed or reduced to a negligible cost with a mitigation, and Tower accepts the ready ballot. Do not
  implement the choice.

## The owner's bar: ballot only matters of taste

The owner sees a ballot only when all of these hold:

- **Taste, not implementation.** The question is one the owner's philosophy
  leaves open or ambiguous: surface feel, product direction, visual or
  developer-experience taste. Implementation belongs to the implementer, who
  decides it by the philosophy in `Docs/Spec/philosophy.md`. That means machine
  code that matches hand-optimized code; aggressive, rigorous engineering
  that finds provably better ways where convention causes friction; beginner
  magic with full expert control; the commonest work made frictionless first;
  safe, auditable defaults; and the compiler as an excellent interface to
  source code.
- **Not already answered.** Search every ratified, declined, and superseded
  decision, owner briefing, and card ruling in the area first. If a ruling
  already implies the answer, apply it and do not ask again.
- **Deduplicated.** One ballot per real choice. Merge overlapping questions,
  and batch routine criteria alignment (wording made stale by a later ruling)
  into one occasional ballot instead of a stream of them.
- **Far-and-away recommendation.** Option `A` is the clear choice. Every
  downside of `A` is engineered away or reduced to a negligible cost with a
  concrete mitigation. If the recommendation is not easy, keep researching
  and designing; the ballot is not ready.
- **Reworked across model families.** The draft goes through a fresh
  adversarial rework by a reviewer from another model family. The reviewer
  verifies every claim against code and the compiler, checks each cited
  ruling really says what the ballot claims, adds missing options, makes
  every changed criterion or acceptance term explicit, and repairs the draft.
  The owner judged ballots reworked this way substantially better; this is
  the standard for every ballot.

Typical owner gates that can meet this bar: new public syntax, API, command,
or external standard-library dependency; an I1–I9 carve-out; product, epoch,
or scope direction; visual or developer-experience direction. A
performance-motivated surface choice still needs an executable
candidate/plain two-program cell in the canonical gauntlet matrix before
ratification.

Substantive owner decisions, including durable choices awaiting approval, live
in Tower ballots. A card log or briefing may link one, never record a substitute
decision. Use the [Tower distinction](../tower/SKILL.md#board-model) for transient
or minimally impactful chat questions.
Apply the [ten clarity rules](references/clarity.md) before drafting; these
owner rules are stricter than schema maxima, not permission to omit required
fields. Research the proven approaches and failures first.

## Write user-visible prose simply

Use the `simple` skill for every user-visible word: headings, context, stories,
option names and details, technical notes, comparisons, recommendations,
review summaries, instructions, and prose inside examples. Code stays valid
code. Use common words, one idea per sentence, define needed terms, expand an
acronym once, and lead with user impact. General Tower limits are 32 words per
sentence and 90 words per paragraph; the reading surface has stricter caps
below.

## Choose the profile

Every new ballot, short or full, gets one fresh cross-family adversarial
rework before it is posted (see the owner's bar above). Stored ballots from
earlier processes keep their historical review records and render unchanged;
never rewrite them.

- **`short`** is the default for one mechanism with at most three options. It
  is one complete base draft: reading surface, every decision field, complete
  options, and recommendation, plus the cross-family rework. Set
  `ballotMode: "short"`; `shortAuthorizedBy` is not needed.
- **`full`** is required for new syntax (anything touching
  `Compiler/JetFoundation/Data/Syntax/`), an I1–I9 invariant carve-out, or a
  card the owner marks `full`. It is the same base draft, with the rework
  recorded in `reviewPasses.adversarial`.

The first line of the `adversarial` summary must begin exactly:
`Author model family: <family>. Adversarial model family: <family>.` It must
identify the actual reviewer with `Fresh agent: <agent-id>.` The reviewer did
not author the ballot and comes from a different model family.

## Situation summary

Every full ballot opens with a top-level `situation` string (not inside
`surface`). Tower shows it first on every ballot view, as the headline summary
above the question and lesson. Write it for someone who has read no code, in
at most four short plain sentences that cover:

1. What is the thing? Everyday words first, technical name second.
2. What happens today, and what problem does it cause? Give one concrete
   example of where it bites.
3. Why does it matter, and who feels it?
4. What exactly is the owner deciding?
5. What do we recommend, in one sentence?

Tower requires it for `ballotMode: "full"` and validates it whenever present:
300–1200 characters, plain prose with no bullet or numbered lines, headings,
or code blocks, and at most 32 words per sentence. It is never a list of
facts, files, decision IDs, or card numbers; those belong in `detail`.

## Reading surface

Write the surface before long-form fields. The owner decides from the surface
alone; long form is folded provenance and must not re-decide it. Tower refuses
a ballot without a valid `surface`.

- **`gist`** — one question under 22 words.
- **`lesson`** — one plain paragraph under 70 words: needed concepts, what Jet
  has today, and what remains owed whichever option wins.
- **`trio.current`** — `{note, code}` showing what a Jet user types and sees
  today, including the real error or workaround.
- **`trio.wild`** — `{lang, note, code}` showing a real tool doing the same
  job. Cite the source in a code comment or note.
- **`options[]`** — each option has the same ordered keys:
  `{key, name, gist, gains[1-3], losses[0-3], proposed: {code}}`. Show one tiny
  before/after per option using the same workload as current and in-the-wild
  code, at most six lines per snippet. Gains and losses are concrete facts,
  never padding. The recommendation keeps at most two mitigated losses.
- **`recommendation`** — `{rec, why, gains[], losses[{loss, mitigation}],
  whyNot[{key, reason}], tradeoff}`. `rec` equals the ballot `rec`; `why` is
  under 40 words; `whyNot` names every losing option. Every remaining loss has
  a concrete, beginner-checkable `mitigation` in plain prose under 24 words.

For every new ballot, list the recommended option as `A` first and set `rec` to
`A`. Tower rejects another new recommendation. Existing open ballots keep
their letters. Keep losses as plain strings in `surface.options[*]`.

Keep the complete short surface around 250 words, even though Tower's schema
allows more: sentences under 24 words and bullets under 14 words. At most three
genuine options; narrow or split a larger question. Avoid project jargon such
as "ratchet," "seam," "facet," "substrate," "tier parity," or "Ring 0/1."
Say the plain thing, such as "core owns the meaning" or "field group."
File paths, decision IDs, and citations belong only in `detail` and `technical`;
keep situation, gist, story, option names/gists, and recommendation free of them.
Exemplar: `D-M-SIGNAL1`.

## Long form and readiness

Long form restates and grounds the surface. It never introduces a new choice:

- `gist`, `lesson`, `story` (a named person and why this exists), and realistic
  `inWild` code;
- `options[]` with `{key, name, detail, code}` for every genuine alternative;
- optional `technical` for exact protocol, type, ABI, schema, or lowering law;
- `comparisons[]` as `{lang, note, code}` when comparison can inform the choice;
- `rec` and `recommendation:{why, gains, losses[{loss, mitigation}], whyNot, tradeoff}`.

Each option has a worked example of what the person types and sees, including
an error when that is the point. Do not offer several derivative spellings of
one idea or a separate hybrid that is not a real final design. The
recommendation explains why the winner serves this decision, why every other
option loses, and how each negligible downside is reduced after the loss pass.
`tradeoff` names only losses with concrete mitigations; implementation difficulty
never ranks an option.

A ballot is ready only when the owner can decide without asking the drafter,
all credible options are internally cohesive, source provenance is recorded,
and every recommended loss is removed or negligible with a concrete mitigation. Read
[authoring details](references/authoring.md) for the design-away acceptance
and contextual comparison evidence. Use the [complete exemplar](references/exemplar.md)
for the corrected JSON shape (`A` first, recommendation `A`, and `whyNot` for
`B`).

## Review and visual handoff

Do not repeat dispatch or closeout cadence in this skill. For full ballots, use
the canonical [fresh-reader mechanics](../../../../.agents/skills/orchestration/references/ballot-review.md)
for the complete-ballot brief, adversarial attack, receipts, and provenance.
After the fresh pass, repair material findings, re-check every loss, and
confirm `recommendation.whyNot` still covers every loser. The reader summary
is evidence, not a status label: state what was tested, added, removed, or
repaired. Preserve every loss mitigation after the adversarial pass. The
orchestration [closeout reference](../../../../.agents/skills/orchestration/references/closeout.md)
applies only when a later campaign reaches milestone closeout.

Tower Focus Mode and the ballot page show one quiet line naming the ballot and
its card, the `situation` summary, then the question, lesson, and code
stacked at full width without sideways scrolling: `Current`, `In the wild`
(side by side only when both fit), then `A` first and every option with the
same shape: name, gist, gains, losses, and proposed code. Recommendation and
long form follow. The adversarial pass is orange,
recommendation blue, and losing reasons muted red. Labels and icons carry the
same meaning without color.

For a two-option ballot, the ordering and recommendation agree:

```json
{
  "options": [{ "key": "A", "name": "TTL per entry" }, { "key": "B", "name": "Event-driven purge" }],
  "rec": "A",
  "recommendation": { "whyNot": [{ "key": "B", "reason": "It requires every writer to publish correctly." }] }
}
```

The [complete exemplar](references/exemplar.md) carries the full required
surface and long-form fields.

## Mechanics

Scaffold into a scratch file. Finish the applicable fields and required reader
evidence there before submission: even a full draft must pass Tower's
adversarial metadata validation. The scaffold retains `draft: true`; adding it does not
expose the ballot to the owner.

```sh
mkdir -p $JET_STATE_ROOT
tower decision scaffold '#12' --id D-CACHE1 --out $JET_STATE_ROOT/ballot.json
```
The scaffold may seed `surface.trio.current` from the card probe and
`surface.trio.wild` from cited evidence. The author still writes and checks
every word.

Submit the complete ballot as a draft. A fresh agent that did not write it
reviews it; the author posts it once it is reviewed:

```sh
tower decision add --file $JET_STATE_ROOT/ballot.json --draft --by <agent>
tower decision review D-CACHE1 --by <reviewer>
tower decision post D-CACHE1 --by <agent>
tower decision show D-CACHE1 --json
tower card show '#12' --json
```

A reviewer who finds a material gap runs `tower decision review D-CACHE1
--reject --reason "…" --by <reviewer>`; the author revises it with `tower
decision update`, which returns it to `drafted` for a new review. Any edit to
a reviewed draft also clears its review. `tower ballots` shows every ballot's
stage. Confirm the decision is posted and open, and the card's computed lane
and actor expose the choice to the owner. A stored draft is not owner-decide.
Post only when the owner can decide from the ballot alone. Nudge the owner
only when urgent. New ballots appear through the live SSE board; web push is
removed.

## Rules

- Check `tower decision list --json` before choosing a unique stable `D-…` id.
- Read ratified decisions first. Never invent an option that contradicts one.
- The owner alone ratifies. A ratification comment containing a question is
  not a clean pick; address it before building.
- An owner question requests a ballot edit:
  `tower decision update <id> --file …`, then reply on the board.
- Ratified decisions are immutable history. Leave the card in `decide` until
  the owner ratifies it.
- Use `short` only for one mechanism with at most three options. New syntax,
  invariant changes, and owner-tagged full cards require the full one-pass
  profile. Do not invent `shortAuthorizedBy`.
