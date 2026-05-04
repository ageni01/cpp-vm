#pragma once

#include "chunk.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class Vm {
 public:
  void run(std::shared_ptr<FunctionObject> main);

 private:
  struct CallFrame {
    const FunctionObject* fn{};
    std::size_t ip{0};
    std::size_t stack_base{0};
  };

  std::vector<Value> stack_;
  std::vector<CallFrame> frames_;
  std::unordered_map<std::string, Value> globals_;

  std::uint8_t read_byte(CallFrame& frame);
  std::uint16_t read_u16(CallFrame& frame);
  Value pop();
  Value peek(std::size_t distance = 0);
  void push(Value v);
  void runtime_error(const std::string& msg);
};
