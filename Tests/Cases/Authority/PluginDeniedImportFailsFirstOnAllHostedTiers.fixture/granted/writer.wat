;; One FS.Replace host import, `write: func(path: string)`, behind a core start
;; function that traps. The load authority does not hold FS.Replace, so the
;; load is refused before the start function runs and the trap never happens.
(component
  (type $write-type (func (param "path" string)))
  (import "write" (func $write (type $write-type)))
  (core module $memory-module
    (memory (export "memory") 1))
  (core instance $memory-instance (instantiate $memory-module))
  (alias core export $memory-instance "memory" (core memory $memory))
  (core func $write-lowered (canon lower (func $write) (memory $memory)))
  (core module $writer
    (import "host" "write" (func $write (param i32 i32)))
    (import "host" "memory" (memory 1))
    (data (i32.const 0) "written.txt")
    (func $start
      (call $write (i32.const 0) (i32.const 11))
      unreachable)
    (start $start)
    (func $seven (export "seven") (result i64)
      (i64.const 7)))
  (core instance $guest (instantiate $writer
    (with "host" (instance
      (export "write" (func $write-lowered))
      (export "memory" (memory $memory))))))
  (type $result (func (result s64)))
  (func $seven (type $result) (canon lift (core func $guest "seven")))
  (export "seven" (func $seven)))
