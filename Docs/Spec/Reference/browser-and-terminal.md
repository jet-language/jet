# Browser effects, events, and terminal contracts

This reference documents the `core.web`, `core.browser`, `core.events`, and
`core.term` surfaces alongside
[the language specification](../spec.md) and
[the vocabulary](../vocabulary.md).

## Browser effects and web values

`core.web` is the server-rendered web application surface over `core.http`; its
`App`, pages, sessions, forms, and live records are Jet values. Browser-owned
operations carry the `Browser` effect and are lowered by the web target. The
source authority is [`Core/Web/Web.jet`](../../../Core/Web/Web.jet), while the
browser test controller is [`Core/Browser/Browser.jet`](../../../Core/Browser/Browser.jet).

### Browser events, values, and storage

Use `core.browser.host` and `core.browser.storage` for the checked browser
operations:

- `host.on(target, event, handler)` registers a DOM event handler. The handler
  receives `WebEvent`; a handler that does not need it can ignore the argument.
- `host.value(target) -> String` reads the selected input or element value.
- `core.browser.storage.local.get(key) -> String?` and
  `core.browser.storage.session.get(key) -> String?` read origin-local and
  tab-scoped storage. `set`, `remove`, and `clear` mutate the corresponding
  namespace, and `get_or` composes a missing key with a fallback.

For example, the browser conformance surface imports `host: core.browser.host`
and `core.browser.storage.local`, then uses
`host.on("#new-task", "input", handler)` and
`local.set("draft", host.value("#new-task"))`. The generated web
runtime uses `addEventListener`, DOM selection, `localStorage`, and
`sessionStorage`; native codegen provides inert checked routes for the browser
APIs. The round-trip is exercised by
[`Tests/Cases/WebBuild`](../../../Tests/Cases/WebBuild).

### Web queries

A `WebQuery` has one explicit cache key. The key is the record identity; the
current Core query source does not make a separate public footprint parameter.
`query.load(key, data, url, loader)` creates an initial fresh query and calls
`loader` when `url` is nonempty. `query.new(key, seed)` creates a seeded query,
and `query.watch(key)` creates a stale entry with one watcher. Live bindings,
their subscriptions and invalidation belong to `core.reactive` (`core.reactive.live`,
`core.reactive.subscribe`, `core.reactive.invalidate`); a `WebQuery` is one client cache entry.

The lifecycle states are `Pending`, `Fresh`, `Stale`, `Fetching`, `Error`, and
`Offline`. Mutation states are `Idle`, `Pending`, `Success`, `Error`, and
`Settled`; network modes are `Online`, `Always`, and `OfflineFirst`. `get`,
`show`, `state`, `state_signal`, `mutation_state`, `mutation_signal`, and
`facts` read values and bounded lifecycle facts. `mark_stale(q)` marks a
query stale and advances its generation. `refresh(q)`, `queue(q, data)`, and
`retry(q, replay)` are fallible operations, and a failure of `replay` is
`retry`'s, unchanged; `cancel(q)` returns whether an in-flight operation was
canceled. `mutate` checks the key and optional
expected value, applies the mutation, and returns a `WebMutationState`; its
labeled `invalidations:` target keys are validated too, and a success that
names them is settled.

Keys are at most 256 bytes, payloads at most 1 MiB, and subscribers and
invalidation targets are bounded by the Core limit of 1,000,000. Reusing a key
with a different dependency footprint is a runtime contract error: a key must have one invalidation declaration. Offline mode reports
`WebQueryError.Offline` rather
than pretending that a mutation was durable. The offline-first runtime persists
queued payloads and invalidation targets under
`$JET_WEB_QUERY_QUEUE_PATH`, `$XDG_STATE_HOME/jet/web-query-queue.v1`, or
`$HOME/.local/state/jet/web-query-queue.v1`; it uses a temporary file and atomic
rename and reports a durability error when no usable state directory or queue
file is available. Query state and queue transitions are defined by
[`Core/Web/Query.jet`](../../../Core/Web/Query.jet).

### Events and hooks

`use event: core.events` exposes typed compiler-known event values; it does
not add an event declaration syntax. `event.new<T>()` creates an infallible
synchronous `Event<T>`. `event.scope()` creates an owner for subscriptions;
`scope.cancel()` is idempotent, unsubscribes every owned listener, and makes
later subscriptions through that scope inactive. `scope.active_count()` counts
active subscriptions.

`Event<T>.on(scope, handler)`, `.once(scope, handler)`, and
`.on_priority(scope, priority, handler)` return a `Subscription`. Priority sorts
higher values first and registration order breaks ties. `once` deactivates its
subscription before invoking the handler. `emit(payload)` returns an
`EventTrace` with delivered, queued, dropped, and summary accessors.

Synchronous emission snapshots the active listeners at dispatch start, sorts by
priority and registration order, and dispatches that snapshot depth-first.
Unsubscribing before a listener's turn skips it; subscribing during delivery
affects a later or nested emission. A `once` listener cannot run twice through
reentrant emission. The beginner event path is infallible; typed failure
aggregation belongs to the asynchronous event surface.

`event.async_result<T, E>(policy, failures)` returns
`AsyncEvent<T, E> EventConfigError!`. Its policy has a positive queue capacity
and one overflow mode: `Block`, `DropNewest`, or `DropOldest`. Its failure
policy is `StopFirst`, `Collect`, `Log`, or `Ignore`. `on`, `once`, and
`on_priority` handlers may return unit or `Result<(), E>`; `emit_async` returns
a task whose `DispatchReport<E>` records acceptance, terminal state, delivered
handlers, failures, and ordered trace. `queued_count`, `running_count`, and
`blocked_count` expose bounded lifecycle facts. Close and scope cancellation
make queued, blocked, or running entries terminate with explicit states rather
than silently dropping the report.

`event.hook<T, R>(fallback)` creates an ordered intervention point. Its
`.run(payload, fallback)` returns the last active handler result, or the
call-site fallback when no handler is active. `event.decision_hook<T, E>(HookPolicy.FirstCancelElseTransform)`
creates a typed fold. Handlers return `HookDecision.Continue`,
`.Transform(value)`, `.Cancel`, or `.Fail(error)`; `run(payload)` returns
`HookOutcome.Continue(value)`, `.Cancel`, or `.Fail(error)`. Hooks use the same
scope, priority, and once rules as events.

```jet
use event: core.events

run: fn() {
    scope: event.scope()
    clicked: event.new<Int>()
    clicked.on(scope, fn(n) { print("clicked {n}") })
    clicked.once(scope, fn(n) { print("once {n}") })
    print(clicked.emit(1).summary())
    scope.cancel()
}
```

With `JET_OBSERVE=1`, the runtime publishes one bounded, payload-free sequence
for Event, AsyncEvent, and DecisionHook transitions. `jet inspect live` and a
Canvas session attached to the live Jet identity consume that validated source;
a source-call match alone is not a runtime observation. The observation writer
bounds event history and does not include channel values, task locals,
environment, or credentials. Observation is pay-for-use: a
program built without tasks, channels, live values or events links no writer,
so `JET_OBSERVE=1` publishes nothing for it; `jet run --observe` links the
writer into any program and runs it with `JET_OBSERVE=1`. A live value is
named by the identity of the module-level static it carries, `static:` and its
dotted module path and name (`static:app.counter`), the kind-prefix scheme of
the semantic index and `jet expand`; a snapshot with any other value id is
refused. The public API is
[`Core/Events/Events.jet`](../../../Core/Events/Events.jet); the executable event
example has no running test yet.

## Terminal direct input

A `#Live { ... }` block enters unbuffered, no-echo terminal input for its body.
An RAII guard restores the terminal on normal return, `?` propagation, and panic
unwind. The marker itself does not require an import; `term.keys()` does.

```jet
use term: core.term

#Live {
    loop key in term.keys() {
        if key == Enter { return }
        print("got: {key}")
    }
}
```

`term.keys()` returns a `Receiver<Key>` that gives one whole key per receive,
in the order typed: keys typed or pasted together arrive one at a time, and an
arrow or function key arrives whole. Inside `#Live` each key arrives as it is
typed; outside it the terminal hands its input over a line at a time. From the
call on, a reader task owns standard input: it closes the receiver when the
input ends and stops at the next key once the receiver is gone. `Key` is the
enum [`Core/Term/Term.jet`](../../../Core/Term/Term.jet) declares: printable
characters, the editing and arrow keys, function keys, Ctrl chords, and an
`Unknown` case for an unrecognized byte sequence. Pattern tests can bind
payloads with `==`, and enum literals may use the qualified form such as
`Key.Char('a')` or `Key.Enter`.

The standard streams answer whether they are terminals:
`term.stdin().is_terminal()`, `term.stdout().is_terminal()` and
`term.stderr().is_terminal()`.

A live block is impure: E3401 rejects it in a `-[]>` function. E3301 rejects it
for a target without an OS terminal device, and the interactive REPL rejects
it. The implementation uses inline `extern "C"` for POSIX termios and
`extern "system"` for the Windows console API; it does not require an external
crate.

## Terminal commands

`term.execute(commands...)` writes any number of `term.Command` values to the
terminal in one write, so a frame never shows half drawn. The commands cover
raw input (`EnableRawMode`, `DisableRawMode`, and `CaptureSignalKeys`, which
also makes Ctrl-C and Ctrl-Z arrive as keys), the alternate screen, mouse,
bracketed paste and focus reporting, line wrap, the cursor (show, hide, move,
save, shape), clearing, scrolling and a scroll region, colors as `TUIColor`
(`ANSI16`, `ANSI256`, `RGB`), the title, hyperlinks, the clipboard, kitty
images, synchronized updates, the bell, and `Bytes(bytes, undo)` for any other
sequence. Named payloads are built with braces:
`term.Command.MoveTo{col: 2, row: 1}`.

```jet
use term: core.term

term.execute(.EnterAlternateScreen, .EnableRawMode, .HideCursor, .Print("hello")) !! panic("{err}")
undone: term.restore() !! panic("{err}")
term.execute(...undone) !! panic("{err}")
```

Every lasting setting a command turns on (raw mode, the alternate screen, mouse
and paste reporting, a hidden cursor, a cursor shape, a scroll region, a title,
an undoable `Bytes`) goes into one process-wide ledger. Turning a setting on
twice keeps one entry, and turning off a setting that is off writes nothing.
`term.restore()` undoes the ledger, newest first, in one write and returns the
commands that turn the same settings back on. The ledger is also undone when
the program returns, exits, panics or stops, before any panic report is
written. When standard output is not a terminal, only `Print` and the text of
a `Link` are written, and raw mode is refused with an `IOError`.

