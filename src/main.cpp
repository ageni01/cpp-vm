#include "compiler.h"
#include "lexer.h"
#include "parser.h"
#include "vm.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open file: " + path);
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

static void run_source(std::string source) {
  Parser parser(std::move(source));
  auto ast = parser.parse();
  auto main_fn = compile_program(ast);
  Vm vm;
  vm.run(std::move(main_fn));
}

int main(int argc, char** argv) {
  try {
    if (argc > 1) {
      std::string src = read_file(argv[1]);
      run_source(std::move(src));
      return 0;
    }
    std::cout << "MiniLang 交互模式（输入空行结束一行，Ctrl+Z 回车结束输入）\n";
    std::string line;
    std::ostringstream program;
    while (std::getline(std::cin, line)) {
      program << line << '\n';
    }
    std::string src = program.str();
    if (!src.empty()) run_source(std::move(src));
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "错误: " << e.what() << '\n';
    return 1;
  }
}
