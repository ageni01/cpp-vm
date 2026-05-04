// =============================================================================
// 程序入口：读 .mini 文件或 stdin → 解析 → 编译 → 虚拟机执行。
// =============================================================================
#include "compiler.h"
#include "lexer.h"
#include "parser.h"
#include "vm.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

/// 读入整个源文件为字符串（UTF-8 按字节存储即可）。
static std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open file: " + path);
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

/// 流水线：源码 → AST → 主函数字节码 → VM。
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
