(module
  ;; Simple addition of two i32 values
  (func (export "add") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.add)

  ;; Subtraction
  (func (export "sub") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.sub)

  ;; Multiplication
  (func (export "mul") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.mul)

  ;; Integer division (signed)
  (func (export "div") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.div_s)

  ;; Remainder (signed)
  (func (export "rem") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.rem_s)

  ;; Bitwise AND
  (func (export "and") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.and)

  ;; Bitwise OR
  (func (export "or") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.or)

  ;; Bitwise XOR
  (func (export "xor") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.xor)
)
