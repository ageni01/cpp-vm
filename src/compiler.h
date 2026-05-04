#pragma once

// 编译器入口：AST → 主函数 FunctionObject（内含字节码与常量池）。

#include "ast.h"
#include "chunk.h"
#include <memory>
#include <string>
#include <vector>

/// 编译整个程序；返回的 main 含 <main> 体，交给 Vm::run 执行。
std::shared_ptr<FunctionObject> compile_program(const std::vector<std::unique_ptr<Stmt>>& program);
