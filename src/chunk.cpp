#include "chunk.h"
#include <stdexcept>

std::size_t FunctionObject::add_constant(Value v) {
  constants.push_back(std::move(v));
  return constants.size() - 1;
}

std::uint16_t FunctionObject::add_global_name(std::string symbol) {
  for (std::size_t i = 0; i < global_names.size(); ++i) {
    if (global_names[i] == symbol) return static_cast<std::uint16_t>(i);
  }
  global_names.push_back(std::move(symbol));
  if (global_names.size() > 65535) {
    throw std::runtime_error("too many global symbols");
  }
  return static_cast<std::uint16_t>(global_names.size() - 1);
}

void FunctionObject::write_byte(std::uint8_t b) { code.push_back(b); }

void FunctionObject::write_op(Op op) { write_byte(static_cast<std::uint8_t>(op)); }

void FunctionObject::write_u16(std::uint16_t v) {
  code.push_back(static_cast<std::uint8_t>(v & 0xff));
  code.push_back(static_cast<std::uint8_t>((v >> 8) & 0xff));
}

void FunctionObject::patch_jump(std::size_t offset, std::uint16_t jump) {
  code[offset] = static_cast<std::uint8_t>(jump & 0xff);
  code[offset + 1] = static_cast<std::uint8_t>((jump >> 8) & 0xff);
}
