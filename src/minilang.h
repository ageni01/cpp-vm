#pragma once

// =============================================================================
// MiniLang 主类：对外统一入口（读文件 / 读字符串 → 解析 → 编译 → VM 执行）。
// 命令行 main 或你自己的程序里都可以只包含本头并调用。
// =============================================================================

#include <string>

class MiniLang {
 public:
  /// 从磁盘路径读取 .mini 源码并执行（失败抛 std::exception，消息为英文/混排）。
  void run_file(const std::string& path);

  /// 直接执行一段源码字符串（无需写临时文件）。
  void run_source(const std::string& source);

  /// 工具：读整个文件为 string（UTF-8 按字节读入即可）。
  static std::string read_file(const std::string& path);
};
