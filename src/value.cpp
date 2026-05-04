#include "value.h"
#include "chunk.h"
#include <sstream>

std::string Value::to_string() const {
  switch (kind) {
    case Kind::Nil:
      return "nil";
    case Kind::Number: {
      std::ostringstream oss;
      oss << std::get<double>(data);
      return oss.str();
    }
    case Kind::Bool:
      return std::get<bool>(data) ? "true" : "false";
    case Kind::String:
      return std::get<std::string>(data);
    case Kind::Function: {
      const auto& fn = *std::get<std::shared_ptr<FunctionObject>>(data);
      return "<fn " + fn.name + ">";
    }
  }
  return "?";
}

bool values_equal(const Value& a, const Value& b) {
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case Value::Kind::Nil:
      return true;
    case Value::Kind::Number:
      return std::get<double>(a.data) == std::get<double>(b.data);
    case Value::Kind::Bool:
      return std::get<bool>(a.data) == std::get<bool>(b.data);
    case Value::Kind::String:
      return std::get<std::string>(a.data) == std::get<std::string>(b.data);
    case Value::Kind::Function:
      return std::get<std::shared_ptr<FunctionObject>>(a.data) ==
             std::get<std::shared_ptr<FunctionObject>>(b.data);
  }
  return false;
}
