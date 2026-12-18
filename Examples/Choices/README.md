# Choices

Automatic compiler choices, how to inspect them with `jet inspect choices`, and
how markers lock a choice so later changes fail the build instead of drifting.

| Lesson | What it shows |
| --- | --- |
| [`StorageForm.jet`](StorageForm.jet) | Reactive signal storage form: synchronized on task crossing, `#Local` locked to one thread. |
| [`Inlining.jet`](Inlining.jet) | Optimizer inlining decisions across levels and `#Inline(Always)` locks. |
| [`WebPlacement.jet`](WebPlacement.jet) | Web partition JS/Wasm placement, caller propagation, and `#Target(JS)` / `#Target(Wasm)` locks. |
| [`CollectionLayout.jet`](CollectionLayout.jet) | Bounded `Slots<T, N>` index-width layout choices and `ID<T>` width selection. |
| [`LiveReads.jet`](LiveReads.jet) | Live-query update notification narrowing: SQL predicate vs whole-table re-run. |
