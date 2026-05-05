#pragma once

// =============================================================================
// 函数 / 脚本 的字节码块：指令流 + 常量池 + 全局符号名表 + 闭包捕获描述。
// 主程序与每个 func 各对应一个 FunctionObject（主程序名为 "<main>"）。
// =============================================================================

#include "opcode.h"
#include "value.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/// 描述本函数第 i 个 upvalue 从哪来：外层函数的局部槽，或外层的第几个 upvalue。
struct UpvalueDescriptor {
  std::uint8_t index{0};
  bool is_local{true};  // true：外层局部槽 index；false：外层 upvalue 槽 index
};

struct FunctionObject {
  std::string name;
  int arity{0};         // 形参个数
  bool is_async{false}; // async func：调用时产生 Task，需 await 执行
  int local_count{0};   // 本帧在栈上占用的局部槽总数（含参数）
  std::vector<std::uint8_t> code;
  std::vector<Value> constants;  // 数字/字符串/子函数原型等
  /// GetGlobal/SetGlobal/DefineGlobal 操作数用的名字表，下标写入字节码。
  std::vector<std::string> global_names;
  /// 按顺序对应本函数每个 upvalue；与 Op::Closure 后 VM 捕获逻辑一致。
  std::vector<UpvalueDescriptor> upvalue_descriptors;

  std::size_t add_constant(Value v);
  std::uint16_t add_global_name(std::string symbol);
  void write_byte(std::uint8_t b);
  void write_op(Op op);
  void write_u16(std::uint16_t v);  // 小端写入 code
  std::size_t current_offset() const { return code.size(); }
  /// 回填跳转：offset 处占位的两字节写为有符号偏移的低位字节序。
  void patch_jump(std::size_t offset, std::uint16_t jump);
};
