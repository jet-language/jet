;; One Net host import, `connect: func(address: string) -> s64`, behind a core
;; start function that calls it and then traps. The package needs Net and the
;; load authority holds it, but the host has no Net adapter: the load is
;; refused before the start function runs, so no name is resolved and the
;; trap never happens.
(component
  (type $connect-type (func (param "address" string) (result s64)))
  (import "connect" (func $connect (type $connect-type)))
  (core module $memory-module
    (memory (export "memory") 1))
  (core instance $memory-instance (instantiate $memory-module))
  (alias core export $memory-instance "memory" (core memory $memory))
  (core func $connect-lowered (canon lower (func $connect) (memory $memory)))
  (core module $dialer
    (import "host" "connect" (func $connect (param i32 i32) (result i64)))
    (import "host" "memory" (memory 1))
    (data (i32.const 0) "unresolvable.invalid:80")
    (func $start
      (drop (call $connect (i32.const 0) (i32.const 23)))
      unreachable)
    (start $start)
    (func $seven (export "seven") (result i64)
      (i64.const 7)))
  (core instance $guest (instantiate $dialer
    (with "host" (instance
      (export "connect" (func $connect-lowered))
      (export "memory" (memory $memory))))))
  (type $result (func (result s64)))
  (func $seven (type $result) (canon lift (core func $guest "seven")))
  (export "seven" (func $seven)))
