;; One FS.Read host import, `read: func(path: string) -> string`, lowered with
;; the memory module's bump `cabi_realloc` for its result. Each export reads
;; one fixed path below `granted` and returns the byte length the host handed
;; back: `note` a small file, `pipe` a named pipe with no writer, and `big` a
;; file over the plugin wire budget.
(component
  (type $read-type (func (param "path" string) (result string)))
  (import "read" (func $read (type $read-type)))
  (core module $memory-module
    (memory (export "memory") 1)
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
  (core module $reader
    (import "host" "read" (func $read (param i32 i32 i32)))
    (import "host" "memory" (memory 1))
    (data (i32.const 0) "granted/note.txt")
    (data (i32.const 16) "granted/pipe")
    (data (i32.const 32) "granted/big.txt")
    (func $length (param $path i32) (param $size i32) (result i64)
      (call $read (local.get $path) (local.get $size) (i32.const 64))
      (i64.extend_i32_u (i32.load (i32.const 68))))
    (func $note (export "note") (result i64)
      (call $length (i32.const 0) (i32.const 16)))
    (func $pipe (export "pipe") (result i64)
      (call $length (i32.const 16) (i32.const 12)))
    (func $big (export "big") (result i64)
      (call $length (i32.const 32) (i32.const 15))))
  (core instance $guest (instantiate $reader
    (with "host" (instance
      (export "read" (func $read-lowered))
      (export "memory" (memory $memory))))))
  (type $result (func (result s64)))
  (func $note (type $result) (canon lift (core func $guest "note")))
  (func $pipe (type $result) (canon lift (core func $guest "pipe")))
  (func $big (type $result) (canon lift (core func $guest "big")))
  (export "note" (func $note))
  (export "pipe" (func $pipe))
  (export "big" (func $big)))
