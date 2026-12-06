;; One instance with state: `bump` adds one to a global and returns it, so
;; each call shows whether the instance the failed calls ran in still holds
;; its state. `trap` executes `unreachable`, `oob` loads past the end of its
;; one-page memory and `spin` never ends, each after bumping the global once.
(component
  (core module $m
    (memory 1)
    (global $count (mut i64) (i64.const 0))
    (func $bump (export "bump") (result i64)
      (global.set $count (i64.add (global.get $count) (i64.const 1)))
      (global.get $count))
    (func $trap (export "trap") (result i64)
      (drop (call $bump))
      unreachable)
    (func $oob (export "oob") (result i64)
      (drop (call $bump))
      (i64.load (i32.const 65532)))
    (func $spin (export "spin") (result i64)
      (drop (call $bump))
      (loop (br 0))
      (i64.const 0)))
  (core instance $i (instantiate $m))
  (type $result (func (result s64)))
  (func $bump (type $result) (canon lift (core func $i "bump")))
  (func $trap (type $result) (canon lift (core func $i "trap")))
  (func $oob (type $result) (canon lift (core func $i "oob")))
  (func $spin (type $result) (canon lift (core func $i "spin")))
  (export "bump" (func $bump))
  (export "trap" (func $trap))
  (export "oob" (func $oob))
  (export "spin" (func $spin)))
