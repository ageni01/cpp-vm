// 可执行程序入口：委托给 MiniLang 主类；无参时从 stdin 读入一整段源码再执行。

#include "minilang.h"
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
  try {
    MiniLang lang;
    if (argc > 1) {
      lang.run_file(argv[1]);
      return 0;
    }
    std::cout << "MiniLang 交互模式（输入空行结束一行，Ctrl+Z 回车结束输入）\n";
    std::string line;
    std::ostringstream program;
    while (std::getline(std::cin, line)) {
      program << line << '\n';
    }
    std::string src = program.str();
    if (!src.empty()) lang.run_source(src);
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "错误: " << e.what() << '\n';
    return 1;
  }
}
