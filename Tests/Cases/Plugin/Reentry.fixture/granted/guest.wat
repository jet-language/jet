(component
  (type $read-type (func (param "path" string) (result string)))
  (import "read" (func $read (type $read-type)))
  (core module $storage
    (memory (export "memory") 1)
    (func (export "inner_alloc") (param i32 i32 i32 i32) (result i32)
      (i32.const 4098)))
  (core instance $store (instantiate $storage))
  (alias core export $store "memory" (core memory $memory))
  (core func $inner (canon lower (func $read) (memory $memory) (realloc (func $store "inner_alloc"))))

  ;; The host calls this guest allocator while returning the outer read.
  ;; It calls the host again, using a distinct result area and allocator.
  (core module $allocator
    (import "host" "read" (func $read (param i32 i32 i32)))
    (import "host" "memory" (memory 1))
    (data (i32.const 16) "granted/inner")
    (data (i32.const 32) "package.jet")
    (global $calls (mut i32) (i32.const 0))
    (func (export "outer_alloc") (param i32 i32 i32 i32) (result i32)
      (global.set $calls (i32.add (global.get $calls) (i32.const 1)))
      (if (i32.eq (global.get $calls) (i32.const 2))
        (then (call $read (i32.const 32) (i32.const 11) (i32.const 72)))
        (else (call $read (i32.const 16) (i32.const 13) (i32.const 72))))
      (i32.const 4096)))
  (core instance $alloc (instantiate $allocator
    (with "host" (instance (export "read" (func $inner)) (export "memory" (memory $memory))))))
  (core func $outer (canon lower (func $read) (memory $memory) (realloc (func $alloc "outer_alloc"))))
  (core module $reader
    (import "host" "read" (func $read (param i32 i32 i32)))
    (import "host" "memory" (memory 1))
    (data (i32.const 0) "granted/outer")
    ;; The two two-byte replies occupy adjacent guest allocations.
    (data (i32.const 80) "\00\10\00\00\04\00\00\00")
    (func (export "nested") (result i32)
      (memory.fill (i32.const 4096) (i32.const 0) (i32.const 4))
      (call $read (i32.const 0) (i32.const 13) (i32.const 64))
      (i32.const 80)))
  (core instance $guest (instantiate $reader
    (with "host" (instance (export "read" (func $outer)) (export "memory" (memory $memory))))))
  (type $op (func (result string)))
  (func $nested (type $op) (canon lift (core func $guest "nested") (memory $memory)))
  (export "nested" (func $nested)))
