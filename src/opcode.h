#pragma once

// =============================================================================
// 字节码操作码：虚拟机解释执行的最小指令单位。
// 带操作数的指令在注释中说明紧跟的字节（小端 u16 / u8）。
// =============================================================================

#include <cstdint>

enum class Op : std::uint8_t {
  Constant,  // u16 常量池下标
  Nil,
  True,
  False,
  Add,
  Subtract,
  Multiply,
  Divide,
  Negate,
  Not,
  Equal,
  Greater,
  Less,
  And,
  Or,
  Print,
  Pop,  // 丢弃栈顶（常用于表达式语句、for 的 inc）
  DefineGlobal,  // u16 全局名在 chunk.global_names 中的下标
  GetGlobal,
  SetGlobal,
  GetLocal,  // u8 槽位：相对当前栈帧基址的局部变量
  SetLocal,
  GetUpvalue,  // u8 闭包捕获变量槽
  SetUpvalue,
  Jump,          // u16 有符号偏移：相对「本条指令操作数读完之后」的 ip
  JumpIfFalse,   // 条件为假则跳转；真/假都会弹出条件值
  Call,          // u8 实参个数
  Await,         // 栈顶：Task 则开始执行，否则弹回再压入（恒等）
  Return,
  Closure,       // u16 常量池中的函数原型，运行时包装成闭包并捕获 upvalue
  CloseUpvalue,  // 将仍指向栈的 upvalue 关闭（与块结束/返回配合）
  BuildArray,    // u16 元素个数，从栈顶依次弹出构成数组
  GetIndex,
  SetIndex,      // 栈顶顺序：… object, index, value（value 在最上）
};
