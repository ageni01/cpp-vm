#pragma once

// 将 Token 的起始位置格式化为 "行:列"，拼进解析错误信息里。

#include "lexer.h"
#include <sstream>
#include <string>

inline std::string format_token_location(const Token& t) {
  std::ostringstream oss;
  oss << t.line << ':' << t.column;
  return oss.str();
}
