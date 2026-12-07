;; A trapping, a denied and a spinning export, a `normal` one that succeeds,
;; and one scoped host import, `read: func(path: string) -> string`, lowered
;; with the memory module's bump `cabi_realloc` for its result.
;; wasm-tools parse failure_guest.wat -o failure_guest.wasm
(component
  (type $read-type (func (param "path" string) (result string)))
  (import "read" (func $read (type $read-type)))
  (core module $memory-module
    (memory (export "memory") 1)
    (data (i32.const 0) "/etc/passwd")
    (global $heap (mut i32) (i32.const 4096))
    (func $realloc (export "cabi_realloc") (param $ptr i32) (param $old i32) (param $align i32) (param $new i32) (result i32)
      (local $at i32)
      (local $pages i32)
      (local.set $at (global.get $heap))
      (global.set $heap (i32.add (local.get $at) (local.get $new)))
      (local.set $pages (i32.shr_u (i32.add (global.get $heap) (i32.const 65535)) (i32.const 16)))
      (if (i32.gt_u (local.get $pages) (memory.size))
        (then (drop (memory.grow (i32.sub (local.get $pages) (memory.size))))))
      (local.get $at)))
  (core instance $memory-instance (instantiate $memory-module))
  (alias core export $memory-instance "memory" (core memory $memory))
  (core func $read-lowered (canon lower (func $read) (memory $memory) (realloc (func $memory-instance "cabi_realloc"))))
  (core module $failure_guest
    (import "host" "read" (func $read (param i32 i32 i32)))
    (import "host" "memory" (memory 1))
    (func $trap (export "trap") (result i64) unreachable)
    (func $read-folder (export "read") (result i64)
      (call $read (i32.const 0) (i32.const 11) (i32.const 64))
      (i64.extend_i32_u (i32.load (i32.const 68))))
    (func $spin (export "spin") (result i64)
      (loop (br 0)) (i64.const 0))
    (func $normal (export "normal") (result i64) (i64.const 42)))
  (core instance $guest (instantiate $failure_guest
    (with "host" (instance
      (export "read" (func $read-lowered))
      (export "memory" (memory $memory))))))
  (type $result (func (result s64)))
  (func $trap (type $result) (canon lift (core func $guest "trap")))
  (func $read-folder (type $result) (canon lift (core func $guest "read")))
  (func $spin (type $result) (canon lift (core func $guest "spin")))
  (func $normal (type $result) (canon lift (core func $guest "normal")))
  (export "trap" (func $trap))
  (export "read" (func $read-folder))
  (export "spin" (func $spin))
  (export "normal" (func $normal)))
