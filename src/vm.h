#pragma once

// =============================================================================
// 栈式虚拟机（VM）：解释执行 FunctionObject 字节码。
// - 每次函数调用增加一帧 CallFrame（闭包 + ip + 本帧在 value 栈上的起始下标）。
// - 全局变量用哈希表；局部量在当前帧 stack_base 起的连续槽位。
// =============================================================================

#include "chunk.h"
#include "closure_object.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class Vm {
 public:
  /// 用主脚本闭包启动执行，直到主函数 Return 结束。
  void run(std::shared_ptr<FunctionObject> main);

 private:
  struct CallFrame {
    std::shared_ptr<ClosureObject> closure;  // 当前执行的闭包（主程序也是无 upvalue 的闭包）
    std::size_t ip{0};                         // 下一条指令在 code 中的偏移
    std::size_t stack_base{0};                 // 本帧局部 slot0 在 stack_ 中的下标
    const FunctionObject* fn() const { return closure->proto.get(); }
  };

  std::vector<Value> stack_;  // 操作数栈 + 各帧局部槽位
  std::vector<CallFrame> frames_;
  std::unordered_map<std::string, Value> globals_;
  /// 仍「打开」、指向栈的 upvalue，返回时按槽位范围关闭。
  std::vector<std::shared_ptr<UpvalueObject>> open_upvalues_;

  std::uint8_t read_byte(CallFrame& frame);
  std::uint16_t read_u16(CallFrame& frame);
  Value pop();
  Value peek(std::size_t distance = 0);
  void push(Value v);
  void runtime_error(const std::string& msg);

  /// 为栈上某绝对下标创建或复用 UpvalueObject。
  std::shared_ptr<UpvalueObject> capture_upvalue(std::size_t stack_index);
  /// 离开一帧时，关闭所有指向本帧局部区域的打开 upvalue。
  void close_upvalues_for_return(const CallFrame& frame);
  /// CloseUpvalue 指令：关闭指向当前栈顶的 upvalue 并弹栈。
  void close_upvalue_at_top();
  /// 为闭包分配本帧局部区并入栈新调用帧（同步调用与 await Task 共用）。
  void begin_closure_call(std::shared_ptr<ClosureObject> closure, std::vector<Value> argv);
};
