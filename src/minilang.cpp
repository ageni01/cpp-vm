// MiniLang 主类实现。

#include "minilang.h"
#include "compiler.h"
#include "parser.h"
#include "vm.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

std::string MiniLang::read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open file: " + path);
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void MiniLang::run_source(const std::string& source) {
  Parser parser(source);
  auto ast = parser.parse();
  auto main_fn = compile_program(ast);
  Vm vm;
  vm.run(std::move(main_fn));
}

void MiniLang::run_file(const std::string& path) {
  run_source(read_file(path));
}
