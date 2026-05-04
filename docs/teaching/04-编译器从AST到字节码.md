# 第 4 课：编译器——从 AST 到字节码

## 1. 教学目标

读完本课，你应该能够：

- 说明 **`Compiler`**（`compiler.cpp`）与 **`Parser`**、**`Vm`** 的边界。  
- 理解 **局部变量槽位（locals）**、**作用域深度（scope_depth）**、**块起止**如何配合 `GetLocal` / `SetLocal`。  
- 解释 **`upvalue`** 在**编译期**如何被解析为「外层第几层、第几个槽或再上值」。  
- 对照 **`for`**、**数组字面量**、**下标读写** 的发码顺序。

---

## 2. 编译器做什么、不做什么

**做**：遍历 AST，向当前 **`FunctionObject::chunk`** 写入 **Op + 操作数**；维护**符号环境**（全局名、局部栈、上值描述列表）。  
**不做**：不执行算术；不维护 VM 的运行栈（那是 `Vm` 的事）。

入口通常是 **`compile_program(const vector<StmtPtr>&)`**，创建根 **`FunctionObject`**（即 `<main>`），再对每条顶层语句 `compile_stmt`，最后 **`emit_return`** 保证函数有出口。

---

## 3. 表达式编译：访问者模式

`Compiler` 对每种 `Expr` 有 **`visit_...`** 方法，对每种 `Stmt` 有 **`compile_...`**（或统一经 `compile_stmt` 分发）。

**模式优点**：新增一种表达式时，增加一个 `visit` 与若干 `emit`，不易漏分支。  
**注意**：C++ 里若 `Expr` 基类用 `virtual`，要保证析构与 `dynamic_pointer_cast` 使用一致（本项目用 `shared_ptr` + `enum class ExprKind` 辅助分发，细节以代码为准）。

---

## 4. 局部变量与作用域

**`begin_scope` / `end_scope`**：

- 进入块：`scope_depth++`，新局部变量标记当前深度。  
- 离开块：`end_scope` 弹出所有 **当前深度** 的 locals，并对每个被关闭的局部若「被闭包捕获」则发 **`CloseUpvalue`**（见闭包），否则发 **`Pop`** 丢弃栈槽。

**变量解析 `resolve_variable`**：

- 从内层 locals 向外找同名；找到则发 **`GetLocal`/`SetLocal`** 带槽位索引。  
- 找不到则当 **全局** `GetGlobal`/`SetGlobal`。

**槽位索引**：在同一帧内，**参数占前几个槽**，再是块内依次声明的局部。编译器在 `declare_variable` 时分配 `index`。

---

## 5. Upvalue：编译期的「捕获链」

当内层引用外层**非全局**局部时：

1. 在当前函数 **`upvalues`** 向量里**新增或复用**一条 **`UpvalueDescriptor`**（`index` + `is_local`）。  
2. `is_local == true` 表示捕获的是**直接外层函数栈**上的某个 **local slot**；`false` 表示捕获的是**外层的某个 upvalue**（间接链）。  
3. 内层函数对象记录 **`upvalue_count`**；内层字节码里用 **`GetUpvalue`/`SetUpvalue`** 带**本层 upvalue 索引**。

**分析**：这是 Lua 系 **flat closure** 思路的简化版：每个闭包持有**固定长度**的上值数组，避免深层访问时链表遍历（实现细节各有差异）。

---

## 6. 函数与闭包

**`compile_function`**：

- 新建内层 **`Compiler`**（或嵌套状态），`enclosing` 指向外层编译器。  
- 形参写入 locals， **`arity`** 记录。  
- 编译 body，`emit_return`。  
- **`emit_closure`**：把 **`FunctionObject`** 作为常量，再依次发出「捕获哪些上值」的操作数（运行时 VM 据此构建 `ClosureObject`）。

---

## 7. 控制流：`if` / `while` / `for`

共同点：**跳转占位**。

- **`emit_jump`**：先写 **`JumpIfFalse`** 或 **`Jump`**，**偏移量暂填 0**。  
- **`patch_jump(offset)`**：回填到「当前 code 大小」的相对偏移。

**`while`**：循环头标号 + 条件 + 体末尾 **`emit_loop`** 跳回头。

**`for`**：

- **initializer** 在循环外执行一次。  
- **condition**：若为空，发 **`true` 常量**或等价「恒真」；否则编译条件表达式 + **`JumpIfFalse` 跳出** + **`Pop`**（条件值用完弹出）。  
- **body** 后执行 **increment**（若有），再 **`emit_loop`** 回条件头。  
- 跳出补丁：把 `break` 语义需要多个 **`patch_jump`** 时，用 **`break_jumps_`** 栈收集（若实现中有）。

（具体行号与补丁点以 `compile_for_statement` 为准。）

---

## 8. 数组与下标

- **数组字面量**：对每个元素 `visit`（右到左或左到右需与 **`BuildArray`** 约定一致），最后发 **`BuildArray` + 元素个数**。  
- **下标读**：先 **`visit`** object，再 index，发 **`GetIndex`**（VM 弹栈顺序：先 index 再 object 或相反——**必须与 VM 一致**，历史上常见 bug 是顺序反了）。  
- **下标写**：**求值顺序**应为 **object → index → value**；编译器通过调整 `visit` 顺序与临时槽或栈操作保证 VM 看到正确栈序。

---

## 9. 常见实现错误（教学向）

1. **`Jump` 偏移**算错：多减/少减指令长度，导致死循环或跑到指令外。  
2. **`for` 空条件**未处理，第一次就跳出。  
3. **`SetIndex`** 与 VM 弹栈顺序不一致，出现「写到错误下标」。  
4. 内层 `Compiler` 的 **`fn_`** 命名与外层 `fn` 冲突（MSVC 关键字）——应用 `fn_` 等别名。

---

## 10. 小结

- Compiler = **AST → Chunk** + **符号/upvalue 元数据**。  
- 控制流 = **emit + patch_jump + loop**。  
- 数组/闭包 = **特殊指令 + 元数据** 与 VM 成对设计。

---

## 11. 思考题

1. `if` 带 `else` 时，为何「then 分支末尾」通常需要 **`Jump` 跳过 else**？  
2. 若 `break` 只出现在 `for` 里，编译器最少要维护几种「待回填跳转」列表？  
3. 为什么说 upvalue 的 `is_local` 为 false 时表示「传递捕获」？

---

## 12. 下一课

请阅读 **[第 5 课：虚拟机执行与闭包](./05-虚拟机执行与闭包.md)**。
