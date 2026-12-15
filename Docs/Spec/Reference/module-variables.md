# Module variables

A module variable is a `^name: value` binding at file scope or in an inline
or generic module body, `#Persist ^name: value` included; each instance of a
generic module has its own. It belongs to the program's main task: ordinary
code reads and changes it like a local, and the checker refuses only the
accesses that could race or dangle. This page collects those rules;
`spec.md` (module globals, structured tasks and the `State` effect root) is
the normative text.

## Reading and changing

Any function may assign a module variable, edit it in place or lend it `^` to
a call, on every tier:

```jet
^score: 0
^enemies: [String]{"imp"}

hit: fn(points: Int) {
    score += points
}

spawn: fn(name: String) {
    enemies.push(name)
}
```

Field, element and map-entry writes (`player.lives -= 1`, `frame[at] = value`)
change the one stored value in place. The start value is computed while
building; a start value that reads another module value in a cycle is E0338.
A `:` module constant, `#Static` included, can't be changed (E0111).

`Examples/Basics/ModuleVariables.jet` shows each form.

## Touches

A function touches a module variable when it reads or changes it, itself or
through any function it calls or takes as a value. The checker solves these
touches once per program into each function's touch set, a fact no signature
writes, and every rule below reads that one record. `jet inspect rights`
shows each function's set (`Touches:`, `touches` in `--json`), and `jet doc`
lists it on each function that touches one, after its failure line:

```text
play: fn()
failure: Never! (no errors)
touches: score
```

A raw word (below) is left out of the set, as the rules leave it out.

When a function calls a value whose row admits module state without naming each
variable (an erased callback), its touch set is a lower bound: `touches_unknown`
is `true`, `jet inspect rights` prints `Touches: … unresolved (an erased call
may reach more)` (`touches_unknown: true` in `--json`), and `jet doc` appends
`unresolved` on the `touches:` line. Every task and callback check fails closed
when a touch set is unresolved.

## Scoped `State(g)` entries

A function row or callback type may narrow `State` to one visible `^` module
variable:

- `State(g)` admits reading and changing `g`.
- `State.Read(g)` admits reading `g` only.
- `State.Replace(g)` admits changing `g` (which includes reading it).

Bare `State`, `State.Read`, and `State.Replace` cover every scoped entry of the
same or narrower mode (`State` covers `State(g)`, `State.Read(g)` and
`State.Replace(g)`; `State.Read` covers `State.Read(g)`; `State.Replace` covers
`State.Replace(g)`). A scoped entry covers only entries for the same variable
(`State(g)` covers `State(g)`, `State.Read(g)` and `State.Replace(g)`, while
`State.Read(g)` covers only `State.Read(g)` and `State.Replace(g)` covers only
`State.Replace(g)`), and never covers a bare `State`, `State.Read`, or
`State.Replace` need. Naming anything other than a visible `^` module variable
in `State(…)`, `State.Read(…)` or `State.Replace(…)` is refused (E0788).
Calling a callback whose row names `State(g)` or `State.Read(g)` keeps the
caller's touch set resolved for `g` instead of marking it unresolved.

|Access|Result|Code|
|---|---|---|
|a loop over the variable, with a call in its body that may change it|refused|E0212|
|a call that lends the variable `^` to a function that also changes it by name|refused|E0212|
|a task started outside a lexical `#Task(.Group)`, a detached task or a child spawned through a `Group` parameter that touches it|refused, naming the variable and the call chain|E1102|
|`#Task(.Group)` children that change the same variable, or the group's opener touching what a child changes|refused|E1101|
|`#Task`, `#Task(.Race)`, `#Task(.Any)` branches or `.para()` workers that change it|refused|E1101|
|an `#Export(c)` function or a C callback that touches it|refused: C may call it on any thread|E3219|
|a `-[]>` function or a `#Memo` function that reads or changes it|refused|E0740, E0938|
|a local `#run` value that reads it|computed when the program runs it, never while building|—|

Reading a module variable from group children, combinator branches and
parallel workers is allowed with no copy.

## Tests

Under `jet test`, every module variable starts each test from its start value
after the previous test's tasks settle, so two tests that write the same
variable pass in either order, in parallel or with `--serial`
(`Examples/Concurrency/GlobalStateSafety.jet`).

## Shared state

To share changing state between tasks, keep it in `Shared{…}`; for low-level
synchronization, use a raw word whose every write sits inside `#Unsafe`.
