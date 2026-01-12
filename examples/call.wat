(module
  ;; Helper function: double a number
  (func $double (param i32) (result i32)
    local.get 0
    local.get 0
    i32.add)

  ;; Helper function: square a number (uses double internally)
  (func $square (param i32) (result i32)
    local.get 0
    local.get 0
    i32.mul)

  ;; Add two numbers (simple helper)
  (func $add (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.add)

  ;; Test: call double
  (func (export "test_double") (param i32) (result i32)
    local.get 0
    call $double)

  ;; Test: call square
  (func (export "test_square") (param i32) (result i32)
    local.get 0
    call $square)

  ;; Test: call add
  (func (export "test_add") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    call $add)

  ;; Test: chained calls - double(double(x))
  (func (export "quadruple") (param i32) (result i32)
    local.get 0
    call $double
    call $double)

  ;; Test: compute (a + b) * 2
  (func (export "add_and_double") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    call $add
    call $double)
)
