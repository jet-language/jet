;; One instance with state: `bump` adds one to a global and returns it, and
;; `trap` bumps it once and then executes `unreachable`.
(component
  (core module $m
    (memory 1)
    (global $count (mut i64) (i64.const 0))
    (func $bump (export "bump") (result i64)
      (global.set $count (i64.add (global.get $count) (i64.const 1)))
      (global.get $count))
    (func $trap (export "trap") (result i64)
      (drop (call $bump))
      unreachable))
  (core instance $i (instantiate $m))
  (type $result (func (result s64)))
  (func $bump (type $result) (canon lift (core func $i "bump")))
  (func $trap (type $result) (canon lift (core func $i "trap")))
  (export "bump" (func $bump))
  (export "trap" (func $trap)))
