#pragma once

#include <memory>
#include <string>
#include <variant>

struct FunctionObject;

struct Value {
  enum class Kind { Nil, Number, Bool, String, Function } kind{Kind::Nil};
  std::variant<std::monostate, double, bool, std::string, std::shared_ptr<FunctionObject>> data{};

  static Value make_nil() {
    Value v;
    v.kind = Kind::Nil;
    v.data = std::monostate{};
    return v;
  }
  static Value make_number(double n) {
    Value v;
    v.kind = Kind::Number;
    v.data = n;
    return v;
  }
  static Value make_bool(bool b) {
    Value v;
    v.kind = Kind::Bool;
    v.data = b;
    return v;
  }
  static Value make_string(std::string s) {
    Value v;
    v.kind = Kind::String;
    v.data = std::move(s);
    return v;
  }
  static Value make_function(std::shared_ptr<FunctionObject> fn) {
    Value v;
    v.kind = Kind::Function;
    v.data = std::move(fn);
    return v;
  }

  bool is_truthy() const {
    switch (kind) {
      case Kind::Nil:
        return false;
      case Kind::Bool:
        return std::get<bool>(data);
      case Kind::Number:
        return std::get<double>(data) != 0.0;
      case Kind::String:
        return !std::get<std::string>(data).empty();
      case Kind::Function:
        return true;
    }
    return false;
  }

  std::string to_string() const;
};

bool values_equal(const Value& a, const Value& b);
