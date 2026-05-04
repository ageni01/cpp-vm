# MiniLang

一门用于学习「词法 → 语法树 → 字节码 → 栈式虚拟机」的小型脚本语言，使用 **C++17** 实现。

## 功能概览

| 模块 | 路径 | 说明 |
|------|------|------|
| 词法分析 | `src/lexer.*` | Token、关键字、`//` 注释；记录 **行号与列号** |
| 语法分析 | `src/parser.*`、`src/ast.h` | 递归下降；解析错误带 **行:列** |
| 编译器 | `src/compiler.*` | AST → 字节码；支持 **upvalue 闭包** |
| 虚拟机 | `src/vm.*`、`src/closure_object.h` | 栈式 VM；`CallFrame` 绑定 `ClosureObject` |
| 值模型 | `src/value.*` | `nil` / 数字 / 布尔 / 字符串 / 数组 / 函数原型 / **闭包** |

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
git add CMakeLists.txt README.md .gitignore src examples
git commit -m "feat: MiniLang 解释器与虚拟机（for、数组、闭包、错误行列号）"
git branch -M main
git remote add origin https://github.com/YOUR_USER/YOUR_REPO.git
git push -u origin main
```

若仓库已存在，只需 `git remote add` / `git push` 即可。

## 源码阅读顺序建议

1. `main.cpp`：总流程。  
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
  src/           # 源码
  examples/      # 示例 .mini 脚本
```

## 参考

实现思路受经典解释器教程（如 *Crafting Interpreters* 中的闭包与 upvalue 模型）启发，做了适合本仓库体量的裁剪。
