# MiniLang

一门用于学习「词法 → 语法树 → 字节码 → 栈式虚拟机」的小型脚本语言，使用 **C++17** 实现。

**想独立吃透实现？**  
- **[《项目实现导读》](docs/项目实现导读.md)**：整体流水线、入口与 CMake 区别、各阶段思路、自学顺序。  
- **[《源码逐行详解》](docs/源码逐行详解.md)**：按文件、按行号（及大函数内子区间）对照说明每一部分在做什么，便于逐行啃代码。  
- **[分步教学（`docs/teaching/`）](docs/teaching/00-总览与路线图.md)**：按课拆成多篇讲义，每课含教学目标、概念分析、与源码对应关系及思考题，适合按顺序系统学习。

## 基础环境

| 项目 | 要求 |
|------|------|
| 语言标准 | **C++17** |
| 构建 | **CMake 3.15+** |
| Windows | Visual Studio 2019+ 或「使用 C++ 的桌面开发」工作负载；已用 **MSVC `/utf-8`** 避免中文注释告警 |
| Linux / macOS | GCC / Clang 支持 C++17；`cmake` + `make` 或 `ninja` |

克隆仓库后在项目根执行构建即可，无需额外依赖库。

## 主类 `MiniLang`（代码怎么用）

对外入口在 **`src/minilang.h` / `src/minilang.cpp`**：把「读源码 → 解析 → 编译 → VM」收成三个接口，便于你在**自己的 C++ 程序**里嵌入脚本引擎。

```cpp
#include "minilang.h"
#include <iostream>

int main() {
  try {
    MiniLang lang;
    // 方式一：执行字符串
    lang.run_source("print 1 + 2;");

    // 方式二：执行文件（路径为 UTF-8 或本地窄字节路径，依平台而定）
    // lang.run_file("examples/demo.mini");

    // 方式三：只读文件，自行处理再 run_source
    // std::string src = MiniLang::read_file("script.mini");
    // lang.run_source(src);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
```

说明：

- **`run_source`**：适合从内存、网络、配置里拿到的一段 MiniLang 源码。  
- **`run_file`**：内部先 `read_file` 再 `run_source`。  
- 异常：解析/编译/运行期错误会 **`throw std::exception`**（多为 `std::runtime_error`），由调用方 `try/catch`。  
- 若要把 `MiniLang` 接到你自己的工程：把本仓库 `src` 下相关 `.cpp` 加进目标，并 `target_include_directories(..., "path/to/mydemo/src")`，与当前 `mini_lang` 可执行文件用法相同。

命令行工具 **`mini_lang`** 的 `main.cpp` 已改为只调用 `MiniLang`，逻辑与上面一致。

## 功能概览

| 模块 | 路径 | 说明 |
|------|------|------|
| 词法分析 | `src/lexer.*` | Token、关键字、`//` 注释；记录 **行号与列号** |
| 语法分析 | `src/parser.*`、`src/ast.h` | 递归下降；解析错误带 **行:列** |
| 编译器 | `src/compiler.*` | AST → 字节码；支持 **upvalue 闭包** |
| 虚拟机 | `src/vm.*`、`src/closure_object.h` | 栈式 VM；`CallFrame` 绑定 `ClosureObject` |
| 值模型 | `src/value.*` | `nil` / 数字 / 布尔 / 字符串 / 数组 / 函数原型 / **闭包** |
| 主类入口 | `src/minilang.*` | **`MiniLang`**：文件 / 字符串执行，供嵌入或 `main` 调用 |

## 构建与运行

```bash
cmake -S . -B build
cmake --build build --config Release
```

Windows 可执行文件默认在 `build/Release/mini_lang.exe`。

```bash
# 运行脚本文件
./build/Release/mini_lang.exe examples/demo.mini

# 从标准输入运行（Windows 下可用 Ctrl+Z 结束输入）
./build/Release/mini_lang.exe < examples/demo.mini
```

## 语言语法（摘要）

- **语句**：`let`、`func`、`if` / `else`、`while`、**`for (init; cond; inc)`**、`return`、`print`、`{ ... }`、表达式语句（以 `;` 结束）。
- **字面量**：数字、`"字符串"`、`true` / `false` / `nil`、**数组** `[e0, e1, ...]`。
- **下标**：`a[i]` 读取；`a[i] = expr` 赋值（要求 `a` 为数组）。
- **运算**：`+ - * /`（数字；`+` 亦可拼接两个字符串）、比较、`==` `!=`、`&&` `||`、`!`、一元 `-`。
- **函数**：`func name(a, b) { ... }`。支持 **嵌套函数** 与 **闭包**（内层读取外层 `let` / 参数，通过 upvalue 与运行时捕获的栈槽或已关闭 upvalue 共享数据）。
- **注释**：`//` 到行尾。

### `for` 循环

```text
for ( [ let 名 = 表达式 ] | 表达式 ; ; [ 表达式 ] ; [ 表达式 ] ) 语句
```

- 三段均可省略部分：无 **条件** 时等价于无限循环。
- 第一段为 `let` 时，变量作用域为整个 `for` 语句（与 `while` 外单语句声明一致，由编译器按块处理）。

## 字节码指令（节选）

完整枚举见 `src/opcode.h`。除原有算术、跳转、`Call`/`Return`、全局与局部外，主要包括：

- **`Closure`**：从常量池取出函数原型，按 `FunctionObject::upvalue_descriptors` 捕获外层局部或外层 upvalue，压入 **闭包** 值。
- **`GetUpvalue` / `SetUpvalue`**：读写闭包中的 upvalue。
- **`CloseUpvalue`**：将仍指向栈的 upvalue 关闭并拷贝到堆（在 `return` 离开帧时批量关闭本帧相关 upvalue）。
- **`BuildArray`** + **`GetIndex` / `SetIndex`**：数组字面量与下标访问。

## 示例

- `examples/demo.mini`：基础 IO、函数、`if`、`while`。
- `examples/for_array_closure.mini`：`for`、数组下标与赋值、闭包 `make_adder`。

## 已知限制（教学向）

- 数组元素类型任意，但下标须为 **非负整数**（运行时检查）。
- 被闭包捕获的外层变量，在 **子闭包仍存活时** 依赖 VM 在 `return` 时关闭 upvalue；极窄场景下若语言层允许「块级局部被闭包引用且块已结束」而未显式关闭，行为依赖实现；当前推荐将捕获变量放在 **外层函数体** 或更外层作用域。
- 无 `break`/`continue`、无用户自定义运算符、无模块系统。

## 推送到 GitHub

在项目根目录初始化并推送（将 `YOUR_REPO` 换成你的仓库 URL）：

```bash
git init
git add CMakeLists.txt README.md .gitignore src examples docs
git commit -m "feat: MiniLang 解释器与虚拟机（for、数组、闭包、错误行列号）"
git branch -M main
git remote add origin https://github.com/YOUR_USER/YOUR_REPO.git
git push -u origin main
```

若仓库已存在，只需 `git remote add` / `git push` 即可。

## 源码阅读顺序建议

1. `minilang.*` + `main.cpp`：对外主类与命令行入口。  
2. `lexer.*` → `parser.*` + `ast.h`：词法、语法树。  
3. `opcode.h`、`chunk.*`：字节码与函数块。  
4. `compiler.cpp`：AST 如何变成指令（含跳转回填、闭包、for）。  
5. `vm.*`、`closure_object.h`、`value.*`：运行时与数据模型。  

各文件头与关键分支处已加 **中文注释**，便于对照学习。

## 目录结构

```text
mydemo/
  CMakeLists.txt
  README.md
  .gitignore
  src/
    minilang.h / minilang.cpp   # 主类 MiniLang（嵌入入口）
    main.cpp                    # 命令行 mini_lang
    lexer / parser / compiler / vm / ...
  examples/                     # 示例 .mini 脚本
```

## 参考

实现思路受经典解释器教程（如 *Crafting Interpreters* 中的闭包与 upvalue 模型）启发，做了适合本仓库体量的裁剪。
