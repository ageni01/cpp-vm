#pragma once

// =============================================================================
// 闭包与 Upvalue（运行时）：
// - Upvalue：先指向调用栈上的槽；离开外层栈帧时「关闭」，值拷贝到 closed。
// - ClosureObject：函数原型 + 每个 upvalue 对应的 UpvalueObject 共享指针。
// =============================================================================

#include "value.h"
#include <cstddef>
#include <memory>
#include <vector>

struct FunctionObject;

/// 未关闭时通过 stack_index 读 VM 栈；关闭后读 closed。
struct UpvalueObject {
  std::size_t stack_index{static_cast<std::size_t>(-1)};
  bool is_closed{false};
  Value closed{Value::make_nil()};
};

struct ClosureObject {
  std::shared_ptr<FunctionObject> proto;
  std::vector<std::shared_ptr<UpvalueObject>> upvalues;
};
