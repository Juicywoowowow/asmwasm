(module
  ;; Iterative Fibonacci using local variables
  (func (export "fib") (param $n i32) (result i32)
    (local $a i32)
    (local $b i32)
    (local $i i32)
    (local $temp i32)

    ;; Handle base cases
    (if (result i32) (i32.le_s (local.get $n) (i32.const 1))
      (then (local.get $n))
      (else
        ;; a = 0, b = 1, i = 1
        (local.set $a (i32.const 0))
        (local.set $b (i32.const 1))
        (local.set $i (i32.const 1))

        ;; while (i < n) { temp = a + b; a = b; b = temp; i++; }
        (block $done
          (loop $loop
            ;; if i >= n, exit
            (br_if $done (i32.ge_s (local.get $i) (local.get $n)))

            ;; temp = a + b
            (local.set $temp
              (i32.add (local.get $a) (local.get $b)))

            ;; a = b
            (local.set $a (local.get $b))

            ;; b = temp
            (local.set $b (local.get $temp))

            ;; i++
            (local.set $i
              (i32.add (local.get $i) (i32.const 1)))

            (br $loop)
          )
        )

        ;; return b
        (local.get $b)
      )
    )
  )

  ;; Recursive Fibonacci (less efficient, but tests recursion)
  (func (export "fib_recursive") (param $n i32) (result i32)
    (if (result i32) (i32.le_s (local.get $n) (i32.const 1))
      (then (local.get $n))
      (else
        (i32.add
          (call $fib_recursive
            (i32.sub (local.get $n) (i32.const 1)))
          (call $fib_recursive
            (i32.sub (local.get $n) (i32.const 2)))
        )
      )
    )
  )

  ;; Internal recursive function
  (func $fib_recursive (param $n i32) (result i32)
    (if (result i32) (i32.le_s (local.get $n) (i32.const 1))
      (then (local.get $n))
      (else
        (i32.add
          (call $fib_recursive
            (i32.sub (local.get $n) (i32.const 1)))
          (call $fib_recursive
            (i32.sub (local.get $n) (i32.const 2)))
        )
      )
    )
  )
)
