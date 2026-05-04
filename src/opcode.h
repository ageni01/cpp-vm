#pragma once

#include <cstdint>

enum class Op : std::uint8_t {
  Constant,  // u16 index into constant pool
  Nil,
  True,
  False,
  Add,
  Subtract,
  Multiply,
  Divide,
  Negate,
  Not,
  Equal,
  Greater,
  Less,
  And,
  Or,
  Print,
  Pop,
  DefineGlobal,  // u16 name index
  GetGlobal,
  SetGlobal,
  GetLocal,  // u8 slot
  SetLocal,
  Jump,           // u16 offset from next instruction
  JumpIfFalse,
  Call,   // u8 argc
  Return,
};
