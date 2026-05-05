#pragma once

// =============================================================================
// 异步任务（Task）：对已绑实参的闭包的延迟调用；await 时再入栈执行。
// =============================================================================

#include "closure_object.h"
#include <memory>
#include <vector>

struct TaskObject {
  std::shared_ptr<ClosureObject> closure;
  std::vector<Value> arguments;
};
