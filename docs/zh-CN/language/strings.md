# 字符串特性

Kinal 的字符串支持多种字面量前缀、格式化字符串和字符数组转换。

## 基本字符串

双引号字符串需要在同一行闭合。要在字符串值中加入换行，请写 `\n`。如果行末是反斜杠，编译器会在起始引号处报告字符串未闭合，并从下一行继续解析。

```kinal
string s = "Hello, World!";
string path = "C:\\Users\\test";  // 使用转义序列
```

标准转义序列：

| 转义 | 含义 |
|------|------|
| `\n` | 换行 |
| `\r` | 回车 |
| `\t` | 制表符 |
| `\b` | 退格 |
| `\\` | 反斜杠 |
| `\"` | 双引号 |
| `\'` | 单引号 |
| `\0` | 仅可用于字符字面量。二进制数据请使用 `byte[]` |

## 字符串前缀

### `[r]` — 原始字符串

原始字符串中，反斜杠不作为转义字符处理：

```kinal
string raw = [r]"C:\Users\test\n";
// raw 的值为字面量 "C:\Users\test\n"（15 字节，不含换行）
Console.PrintLine(raw.Length());  // 15 字节
```

等价别名：`[raw]`

### `[f]`/`[format]` — 格式化字符串（字符串插值）

在单层花括号中插入表达式；双花括号转义为字面的花括号：

```kinal
int value = 42;
string name = "Kinal";
string msg = [f]"value={value}, name={name}";
Console.PrintLine(msg);  // value=42, name=Kinal
```

表达式插值：

```kinal
int x = 5;
Console.PrintLine([f]"x squared = {x * x}");  // x squared = 25
Console.PrintLine([format]"sum={1 + 2 + 3}");  // sum=6
```

花括号转义（双花括号输出单花括号）：

```kinal
Console.PrintLine([f]"{{{value}}}");  // {42}
```

等价别名：`[format]`

### `[c]`/`[chars]` — 字符数组

内容在编译期已知时，字面量的类型是可写的 `char[N]`。N 按转义和插值处理后的 UTF‑8 字节数计算，不计结尾的 NUL。空字面量的类型是 `char[0]`。声明的长度更大时，剩余元素补零。长度不足时编译器报错。

```kinal
Var bytes = [c]"abc";                // char[3]
char[3] snow = [chars]"雪";          // E9 9B AA
char[5] padded = [c]"abc";           // a b c 0 0
char[] view = bytes;                 // 与 bytes 共享存储
view[0] = 'X';
Var fresh = [c]"abc";                // fresh[0] 仍为 'a'
```

字符串不可变。需要改写字节时，请先取得字符数组。`text.ToChars()` 和 `IO.Type.string.ToChars(text)` 的返回类型始终是 `char[]`，即使输入是字面量。`Const` 限制数组变量重新赋值，数组元素仍然可写。

### 前缀组合

前缀可以交换顺序。raw 控制反斜杠转义，format 负责插值，字符数组前缀使用处理后的字节。

```kinal
Var raw = [chars][raw]"\n";          // char[2]，反斜杠和 n
Var line = [c]"\n";                  // char[1]，换行符
Const int n = 7;
Var known = [f][c]"z={n}";           // char[3]
Function char[] Label(int value)
{
    Return [chars][format]"z={value}";  // 运行时文本，char[]
}
```

### 编译期求值

生成 Native 或 VM 代码前，编译器会折叠常量字符串拼接、已知长度、范围内的常量字节读取和字符数组转换。无需开启优化选项。例如 `[c]"a雪".Length()` 得到 `4`，`[c]"abc".Index(1)` 得到 `'b'`。越界的数组读取仍在执行时抛出可捕获的错误。

插值可折叠字符串、字符、布尔值、整数字面量、简单整数运算和已知的 `Const` 值。用运行时函数初始化的 `Const` 仍需执行该调用。动态表达式按源码顺序各执行一次。浮点数格式化保留在运行时。

Native 可以直接读取常量存储中的局部只读数组。发生写入、别名引用、取址或逃逸时，每次求值保留独立的可写存储。KinalVM 为每次求值分配独立数组句柄，首次写入才复制字节。分发 KNC 文件时请查看[字节码兼容性](../cli/vm.md)。

## 字符串拼接

使用 `+` 拼接字符串：

```kinal
string greeting = "Hello" + ", " + "World" + "!";
```

数值转字符串再拼接：

```kinal
int n = 42;
string msg = "数字是: " + [string](n);
```

或使用格式化字符串：

```kinal
string msg = [f]"数字是: {n}";
```

自举编译器从左到右求值，每项只执行一次。对于字符串变量，`[f]"{a}{b}"` 与 `a + b` 都只拼接一次。单独使用 `[f]"{a}"` 时，如果 `a` 为 null，结果为空字符串。

对于 `[f]"{name}.{index}"` 或 `name + "." + [string](index)` 这样的多段表达式，Native 和标准 VM 可以将字符串、`int`、`i64` 和 `char` 直接写入同一个结果缓冲区。其他类型转换仍可能分配临时字符串。VM 会根据可用寄存器将过长的表达式分批拼接。这些优化无需开启编译优化选项。跨多轮循环追加文本时，也可以使用 [IO.Text.Builder](../stdlib/text.md)。

## 字符串方法

字符串方法通过 `IO.Text` 模块提供（详见 [IO.Text](../stdlib/text.md)）：

```kinal
Get IO.Text;

string s = "Hello, World!";

IO.Text.Length(s);          // 13
IO.Text.Contains(s, "World");  // true
IO.Text.StartsWith(s, "Hello"); // true
IO.Text.ToUpper(s);         // "HELLO, WORLD!"
IO.Text.Slice(s, 7, 5);     // "World"
IO.Text.Replace(s, "World", "Kinal"); // "Hello, Kinal!"
IO.Text.Split(s, ", ");     // list: ["Hello", "World!"]
```

字符串内置的方法（直接调用，无需 `IO.Text`）：

```kinal
s.Length();    // 字符长度
s.Equals(t);  // 内容比较
s.ToString(); // 返回自身（any 接口兼容）
```

## 字符串比较

```kinal
string a = "hello";
string b = "hello";
bool same = a == b;   // true（内容比较）
bool diff = a != b;   // false
```

## 字符与字符串互转

```kinal
// char 转 string
char c = 'A';
string s = [string](c);    // "A"（单字符字符串）

// int → char → string
int code = 65;
char ch = [char](code);    // 'A'

// 字符串转字符数组
char[] arr = IO.Type.string.ToChars("abc");  // ['a', 'b', 'c']
// 或
char[] arr2 = [c]"abc";
```

## char* 与 string 互操作

在 Unsafe 上下文中，`string` 可转换为 `char*` 或 `byte*`（C 字符串）：

```kinal
Unsafe Function void Demo(string s)
{
    byte* ptr = [byte*](s);   // 获取底层 C 字符串指针
}
```

`char*` 与 `byte*` 的拼接有限制：不能将 `char*` 与 `string` 直接拼接（编译器会报错），必须先转换回 `string`。

## 字符串到数值

```kinal
int n = [int]("42");       // 42
float f = [float]("3.14"); // 3.14
bool b = [bool]("1");      // true
bool b2 = [bool]("true");  // true
```

## 下一步

- [IO.Text 标准库](../stdlib/text.md)
- [类型系统](types.md)

当前 Native／运行时接口中的字符串是 NUL 结尾字节序列。长度、切片、索引按字节处理，不是 Unicode 码点或字素簇；普通字符串字面量中禁止使用 `\0`，写成 `"\\0"` 或 `[r]"\0"` 可保留反斜杠和数字零。ASCII 大小写转换不代表 Unicode case folding。原始字符串关闭转义解码，不会消除平台编码约束。借用 C 字符串指针和分配生命周期参见[FFI](ffi.md)、[内存与生命周期](../advanced/memory-management.md)。
