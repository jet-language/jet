# What Actually Trips People Up Writing Jet Today

*Date: 2026-11-27*  
*Source: Unfiltered feedback from three engineering agents who wrote thousands of lines of Jet across the standard library (`Core/`), the compiler & runtime (`Compiler/`), and developer tools (REPL, formatter, LSP).*

This note skips compiler jargon and shows **what a programmer actually tries to write**, **what breaks**, **why it slows them down**, and **what would make it cleaner**.

---

## Quick Overview

| # | Issue (Plain English) | Kind | How Much It Hurts |
|---|---|---|---|
| 1 | No `else` fallback when matching a big `enum` | Language design | **Huge** — forces 50-item copy-paste lists |
| 2 | Casts like `Int{x}` clash with `if ... {` blocks | Language design | **Huge** — breaks normal conditions with confusing errors |
| 3 | `if` uses `->` for values but `{}` for statements | Language design | **High** — pushes you toward mutable variables |
| 4 | No way to write `name: Type = expr` | Language design | **High** — forces dummy helper functions |
| 5 | `1.0 - x` fails while `x - 1.0` works (`Decimal` vs `Float`) | Language design | **High** — litters math code with `Float{1.0}` |
| 6 | Implicit errors, `#Error` boilerplate, and `Result` vs `Option` mix-ups | Language + Diagnostics | **High** — #1 source of confusion |
| 7 | Every `"..."` string treats `{` as code interpolation | Language design | **Medium-High** — turns JSON & tests into `{{{{` soup |
| 8 | Ownership surprises (`_: x` tries to move, strict borrow rules) | Language design | **Medium-High** — forces awkward temp variables & disguised copies |
| 9 | Multi-statement `task { ... }` blocks can't easily return a value | Compiler bug/gap | **Medium** — forces extracting throwaway functions |
| 10 | CLI & test runner friction (warning floods, silent `--filter` bugs) | Tooling | **High — easy quick wins** |

---

## Part 1: Language Design Friction

These are places where Jet works *as currently designed*, yet repeatedly tripped up everyone writing real code.

### 1. No `else` / wildcard when matching a large `enum`

**What you try to write:**  
You have a big `enum` (like `Type` or `Expr`, with 25–100 cases) and only care about 2 of them:

```jet
is_list: fn(t: Type) -> Bool {
    if t == {
        .List(_) | .FixedList(_, _) -> true
        else -> false
    }
}
```

**What happens instead:**  
Jet refuses `else ->` on enums (`Jet.ClosedSetElse`). You have to manually list **every single other variant** and its exact number of fields on a giant line:

```jet
is_list: fn(t: Type) -> Bool {
    if t == {
        .List(_) | .FixedList(_, _) -> true
        .Int | .Float | .Bool | .String | .Char | .Fn(_, _, _, _, _, _) | .Map(_, _, _) | ... -> false
    }
}
```

**Why it hurts:**  
- Every tiny helper function gets buried under a 1,500-character list of cases it is ignoring.
- Whenever someone adds *one* new case to the enum, dozens of unrelated helpers break and cause merge conflicts.

**What would fix it:**  
Keep exhaustiveness as the default, but allow an explicit opt-in catch-all (like `else ->` or `_ ->`) when a function genuinely only cares about 1 or 2 variants.

---

### 2. Casts like `Int{x}` and `Float{0.0}` collide with `if` and `loop` braces `{`

**What you try to write:**  
In Jet, converting a byte to an `Int` or writing a `Float` literal uses curly braces (`Int{b}`, `Float{0.0}`). So you naturally write:

```jet
if Int{bytes[i]} == 126 {
    handle_tilde()
}
```

**What happens instead:**  
The parser sees `{` after `Int` and thinks you started the body of the `if` statement! Instead of saying "wrap `Int{...}` in parentheses", it gives a confusing error: *"This line computes a value but doesn't do anything with it / found `==`"*.

You are forced to wrap every cast in extra parentheses or create throwaway variables:

```jet
// Forced workarounds:
if (Int{bytes[i]}) == 126 { ... }

// or:
code: Int{bytes[i]}
if code == 126 { ... }
```

**Why it hurts:**  
Byte-level, parsing, and math code uses `Int{...}`, `U8{...}`, and `Float{...}` inside `if` and `loop` conditions constantly.

**What would fix it:**  
Either let the parser recognize `TypeName{expr}` inside `if`/`loop` conditions (looking ahead past the closing `}` for an operator or `{`), or give a clear error suggesting parentheses.

---

### 3. `if` uses `->` when returning a value, but `{}` when doing statements

**What you try to write:**  
You want an immutable variable chosen from a two-line `if`/`else`:

```jet
hint: if raw_mode {
    "Press Tab to complete, F1 for docs, Ctrl-C to stop."
} else {
    "Type :help for commands or :quit to exit."
}
```

**What happens instead:**  
Compile error: *`Expected -> after the condition of a value-producing if, found {`*.

You have to write `if raw_mode -> "..." else -> "..."` on one giant line (which breaks the 100-column formatter limit), **or** give up on immutability and rewrite it as a mutable variable:

```jet
^hint: ""
if raw_mode {
    hint = "Press Tab to complete, F1 for docs, Ctrl-C to stop."
} else {
    hint = "Type :help for commands or :quit to exit."
}
```

**Why it hurts:**  
It breaks muscle memory constantly and actively nudges people to write mutable `^x` boilerplate instead of clean immutable `x: if ... { ... } else { ... }`.

**What would fix it:**  
Allow standard `{ ... } else { ... }` blocks on value-producing `if` expressions too.

---

### 4. No way to write a type annotation on a normal variable (`x: Type = expr`)

**What you try to write:**  
Sometimes the compiler needs to know what type you want for a variable — like a task that can return a domain error, or an `Ok(...)` / `Err(...)`:

```jet
job: Task<Int DomainError!> = task { parse_number(input) }
```

**What happens instead:**  
Syntax error! Jet lets you write `Type{literal}` for containers and literals (like `^items: [Int]{}`), but has **no general `name: Type = expression` syntax**.

To tell the compiler what type you want, you have to invent a throwaway helper function purely for its return type:

```jet
// Forced workaround just to give `task { ... }` a type:
spawn_parse: fn(input: String) -> Task<Int DomainError!> {
    task { parse_number(input) }
}
job: spawn_parse(input)
```

**Why it hurts:**  
Creates noisy helper functions just to steer type inference on a single local line.

**What would fix it:**  
Support a clear local type-ascription form (or typed binding form) for arbitrary expressions.

---

### 5. `Decimal` vs `Float` math asymmetry (`x - 1.0` works, `1.0 - x` fails)

**What you try to write:**  
In Jet, plain decimals like `0.0` and `1.0` default to `Decimal`, while math, graphics, and geometry functions use `Float`. You write standard math formulas:

```jet
// Linear interpolation (c and t are Float):
blend: (1.0 - t) * a + t * b

// Conditional returning a Float:
val: if use_y -> component else -> 0.0
```

**What happens instead:**  
- `t - 1.0` compiles, **but `1.0 - t` fails** (`Jet.FloatDecimalMix`)!
- `if use_y -> component else -> 0.0` fails (`BranchTypeMismatch: Float and Decimal`), even though the other branch is clearly `Float`.

You end up littering formulas with casts: `(Float{1.0} - t) * a + t * b` and `else -> Float{0.0}`.

**Why it hurts:**  
Left-vs-right order dependence (`x - 1.0` vs `1.0 - x`) feels arbitrary and makes numeric formulas noisy to read and write.

**What would fix it:**  
Make contextual `Float` adoption symmetric: if either side of a math operator or either branch of an `if` is `Float`, let an untyped decimal literal (`0.0`, `1.0`) adopt `Float`.

---

### 6. Every `"..."` string interprets `{...}` as interpolation

**What you try to write:**  
A JSON payload, a code snippet in a test, or a Unicode escape:

```jet
msg: "{\"textDocument\":{\"uri\":\"file:///a.jet\"}}"
assert(!is_complete("if true {"))
esc: "\\u{7f}"
```

**What happens instead:**  
- `"if true {"` fails to compile (*unterminated `{`*).
- `"\\u{7f}"` fails with *"f isn't a unit in scope"* (because `{7f}` was parsed as `7` with unit suffix `f`!).
- JSON and brace-heavy strings turn into doubled/quadrupled braces (`"{{\"textDocument\":...}}"` or `"{{{{g}}}}"`).
- Backtick raw strings (`` `...` ``) avoid `{}` interpolation, **but** they cannot contain `\n`, `\t`, or `\u{...}` escapes — so any string needing *both* escapes and literal braces has no clean spelling.

**What would fix it:**  
Provide a clean non-interpolating escaped string form (or opt-in interpolation), so JSON, regexes, and test code don't need `{{{{` escaping.

---

## Part 2: Confusing Rules & Surprising Traps

These are the areas where agents had to guess, run the compiler, or read compiler internals to understand what Jet was doing.

### 7. Error handling: implicit `Err!`, `#Error` ceremony, and `Result` vs `Option`

Four related things combined to make error handling the **#1 most confusing** part of Jet:

1. **Unmarked functions silently default to `Err!`:** Writing `fn(n: Int) -> Int` actually means `fn(n: Int) -> Int Err!`, not "cannot fail" (which requires writing `Never!`).
2. **New `?` marks fixed a huge pain point:** Before the recent `?` failure-mark cutover, calling a fallible function like `Int.parse(s)` silently propagated its error 4 functions up the call stack and exploded in an unrelated file (`run.jet`) with a mysterious `MissingErrorConversion`. Requiring `?` at call sites directly addresses this!
3. **`#Error` types still fail in `#Test` / `run` without boilerplate:** Defining a `#Error MyErr` enum with `Display` and `Describe` still fails with `MissingErrorConversion` when used inside `run` or `#Test` unless you also write `impl Err.From(MyErr)`. Meanwhile `SendError` converts automatically, and `TaskFailure` does not.
4. **Confusing error when mixing up `Result` and `Option`:** Some APIs return `Option` (`core.tasks.recv(rx)` → `T?`) while similar ones return `Result` (`rx.receive()` → `T Closed!`, `Int.parse()` → `Int ParseError!`). If you accidentally write `if rx.receive() == .Val(x)`, the error complains about `MissingErrorConversion` or `Pattern Val doesn't match Int` instead of simply saying *"this returns a `Result` (`.Ok`/`.Err`), not an `Option` (`.Val`/`.None`)"*.

---

### 8. Ownership, borrowing, and `Copy` surprises

- **`_: param` tries to move instead of discarding:** Writing `_: unused_arg` to silence an unused-parameter warning fails with *"`unused_arg` was not moved here"*. It looks like "ignore this variable", not "take ownership of it".
- **Too-strict borrow conflict on nested calls:**
  ```jet
  // Fails with UseWhileWriteActive, even though the inner read finishes first:
  write_text(^buf, format_number(buf, n))

  // Forced workaround:
  text: format_number(buf, n)
  write_text(^buf, text)
  ```
- **Small structs don't copy automatically:** Returning a tiny all-number struct like `Complex` (two `Float`s) from a read parameter fails unless you write `z.copy()` — unless that struct was hand-added to the compiler's internal `Copy.jet` list.
- **Hidden string copies caused by `.copy()` bans:** Returning a borrowed `String` parameter (`if empty -> return line`) fails (`ReadOnlyValueNotOwned`). In compiler code where `.copy()` is strictly capped, people get nudged into writing `return "{line}"`, which still allocates a copy — just disguised as string interpolation.
- **Hard-to-discover `.in_place()`:** Mutating a value inside an `Option` requires knowing to write `if x.in_place() == .Val(v) { ... }`.

---

### 9. Multi-statement `task { ... }` blocks returning values *(Compiler gap)*

**What you try to write:**

```jet
handle: task {
    ^sum: 0
    loop n in items -> sum += n
    sum
}
```

**What happens instead:**  
`sum` at the end fails with *"This line computes a value but doesn't do anything with it"*. Changing it to `return sum` fails with *"This needs `Unit`, but the value is `Int`"*. You have to move the body out into a named top-level function just to return an `Int` from a multi-statement `task { ... }`.

---

### 10. Small syntax gotchas for anyone coming from other languages

| What you write | What happens | What Jet actually uses |
|---|---|---|
| `a ^ b` (bitwise XOR) | Parse error (no hint!) | `a ~ b` (`^` is write/mutability) |
| `10 / 3` on `Int` | Returns a `Fraction`, not `Int` | `10 /% 3` for integer division |
| `1..=10` | Syntax error | `1..<11` |
| `Int` overflow test | Never overflows (`Int` is arbitrary-precision) | `I64{...}` for 64-bit hardware overflow |
| Enum payloads | Hard to guess `(x)` vs `{field: x}` | Have to look up each variant (`Val(x)` vs `Type.List{element: x}`) |

---

## Part 3: Tooling & Workflow Quick Wins (Zero Language Changes Needed)

All three agents hit the **exact same** day-to-day CLI friction — these are fast, high-leverage wins:

1. **`jet check` warning floods bury real errors:**  
   Checking a compiler package dumps 1,100 to 4,300 warnings (`PositionalBoolParameter`, etc.), hiding the 1 or 2 real errors.  
   *Quick win:* Add `--errors-only` (and/or always print errors together at the bottom).

2. **`jet test --filter` silently passes when 0 tests match:**  
   `--filter` is plain substring matching (not regex). Running `jet test foo.jet --filter "a|b"` (or making a typo) prints `0 passed, 0 failed` and **exits 0** — looking like a pass! (By contrast, `--profile golden` exits 2.)  
   *Quick win:* Exit non-zero or print a loud warning whenever `--filter` matches 0 tests.

3. **Running a single `.case` test file is awkward:**  
   Running `jet test Tests/Cases/Foo/bar.case` tries to parse the `.case` file as Jet source code and crashes on `#` comments. You have to know to run `jet test Compiler --profile cases --filter bar`.  
   *Quick win:* Let `jet test path/to/file.case` recognize `.case` files automatically.

4. **Editing `Core/` is easy to mis-test:**  
   Because `Core/` is baked into the `jet` compiler binary, `jet test Core/Math/Math.jet` tests your edited file, while `jet run my_test.jet` silently uses the **old copy baked into the compiler** until you rebuild the compiler. Adding one new Core type also requires editing 6 separate compiler registries (`Core.rows`, `CoreModules.jet`, `Copy.jet`, `Loader.jet`, `CoreUsage.jet`, plus a bare vs `<corelib>/...` name mismatch bug).

5. **Overly strict style lints on tiny examples:**  
   On a 10-line example, `boom: fn() -> Int { panic("..."); 0 }` triggers `L2421` ("declare `Never`"), and changing it to `boom: fn(should_panic: Bool)` triggers `L2401` ("positional `Bool` parameter") — forcing ugly workarounds like `boom: fn(mode: Int)` just to keep examples warning-free.

---

## Part 4: What Already Works Really Well

Worth calling out so it never regresses: **when Jet's compiler errors are local, the `Why:` / `Fix:` blocks are genuinely best-in-class.** Examples the agents specifically praised:
- `Jet.UnknownArgumentLabel` suggesting the exact labeled spelling to write.
- `Jet.ClosedSetElse` listing the exact missing enum variants.
- `Jet.UseWhileWriteActive` pinpointing the exact column of the conflicting borrow.

The pain only shows up when an error points at the wrong symptom (like `Int{x}` in an `if` condition, `^` used for XOR, or `Result` vs `Option` pattern mismatches).
