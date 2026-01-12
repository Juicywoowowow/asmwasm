(module
  ;; Linear memory for testing load/store operations
  (memory (export "memory") 1)

  ;; Store an i32 at given offset
  (func (export "store32") (param $offset i32) (param $value i32)
    (i32.store (local.get $offset) (local.get $value))
  )

  ;; Load an i32 from given offset
  (func (export "load32") (param $offset i32) (result i32)
    (i32.load (local.get $offset))
  )

  ;; Store an i8 at given offset
  (func (export "store8") (param $offset i32) (param $value i32)
    (i32.store8 (local.get $offset) (local.get $value))
  )

  ;; Load an i8 (unsigned) from given offset
  (func (export "load8_u") (param $offset i32) (result i32)
    (i32.load8_u (local.get $offset))
  )

  ;; Load an i8 (signed) from given offset
  (func (export "load8_s") (param $offset i32) (result i32)
    (i32.load8_s (local.get $offset))
  )

  ;; Sum array of i32s: sum(ptr, count)
  (func (export "sum_array") (param $ptr i32) (param $count i32) (result i32)
    (local $sum i32)
    (local $i i32)

    (local.set $sum (i32.const 0))
    (local.set $i (i32.const 0))

    (block $done
      (loop $loop
        ;; if i >= count, exit
        (br_if $done (i32.ge_s (local.get $i) (local.get $count)))

        ;; sum += memory[ptr + i*4]
        (local.set $sum
          (i32.add
            (local.get $sum)
            (i32.load
              (i32.add
                (local.get $ptr)
                (i32.mul (local.get $i) (i32.const 4))
              )
            )
          )
        )

        ;; i++
        (local.set $i (i32.add (local.get $i) (i32.const 1)))

        (br $loop)
      )
    )

    (local.get $sum)
  )

  ;; Copy memory: memcpy(dest, src, len)
  (func (export "memcpy") (param $dest i32) (param $src i32) (param $len i32)
    (local $i i32)

    (local.set $i (i32.const 0))

    (block $done
      (loop $loop
        (br_if $done (i32.ge_s (local.get $i) (local.get $len)))

        ;; dest[i] = src[i]
        (i32.store8
          (i32.add (local.get $dest) (local.get $i))
          (i32.load8_u (i32.add (local.get $src) (local.get $i)))
        )

        (local.set $i (i32.add (local.get $i) (i32.const 1)))
        (br $loop)
      )
    )
  )
)
