#pragma once

#include "ast.h"
#include "chunk.h"
#include <memory>
#include <string>
#include <vector>

std::shared_ptr<FunctionObject> compile_program(const std::vector<std::unique_ptr<Stmt>>& program);
