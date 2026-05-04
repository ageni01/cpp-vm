#pragma once

#include "opcode.h"
#include "value.h"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

struct FunctionObject {
  std::string name;
  int arity{0};
  int local_count{0};
  std::vector<std::uint8_t> code;
  std::vector<Value> constants;
  /// Names for DefineGlobal / GetGlobal / SetGlobal operands.
  std::vector<std::string> global_names;

  std::size_t add_constant(Value v);
  std::uint16_t add_global_name(std::string symbol);
  void write_byte(std::uint8_t b);
  void write_op(Op op);
  void write_u16(std::uint16_t v);
  std::size_t current_offset() const { return code.size(); }
  void patch_jump(std::size_t offset, std::uint16_t jump);
};
