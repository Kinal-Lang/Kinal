# 变量与常量

## 变量声明

Kinal 的变量声明有两种形式：**显式类型** 和 **类型推断**。

### 显式类型声明

```kinal
int count = 0;
string name = "Kinal";
bool flag = true;
float pi = 3.14159;
```

格式：`类型 变量名 = 初始值;`

### 类型推断（Var）

使用 `Var` 关键字，让编译器从初始值推断类型：

```kinal
Var count = 0;       // 推断为 int
Var name = "Kinal";  // 推断为 string
Var flag = true;     // 推断为 bool
Var obj = New MyClass();  // 推断为 MyClass
```

`Var` 仅在初始值类型明确时可用，不能声明未初始化的 `Var` 变量。

### 声明时不初始化

显式类型声明可以不提供初始值：

```kinal
int x;          // 数值存储从零开始；显式初始化更清楚
string text;
```

数值存储初始为零。兼容模式下，Native 和 KNC 将未初始化的字符串设为 `null`。需要空字符串时写 `string text = "";`。严格模式会检查非空引用是否在读取前已赋值。

### 数组声明

```kinal
int[3] nums;             // 定长数组，元素清零
int[] vals = { 1, 2, 3 }; // 动态数组
```

在托管环境下，`int[2][4] grid;` 创建四行，每行有两个整数，各行独立存储。最右侧的长度对应最外层。写成 `int[2][4] grid = {{7}};` 时，首行为 `{7, 0}`，其余三行均为 `{0, 0}`。写成 `int[][4] grid;` 时，四行初始长度均为零。如果使用已有数组变量初始化某一行，该行与原变量共享元素。声明、赋值、传参和返回时，定长目标都会逐层补齐较短的数组字面量。`string` 数组中未赋值的元素默认为 `null`，可与空串 `""` 区分。

在托管环境下，每个默认初始化的结构体都有自己的定长数组字段。例如，声明 `Struct Row { int[3] Cells; }` 后，`Row[2] rows;` 会创建两组独立的三个元素。写入 `rows[0].Cells[1]` 不会影响 `rows[1].Cells[1]`。复制已有的行时，数组描述符也随之复制，因此副本与原行共享元素。

这项规则适用于局部变量、全局变量、静态字段和新对象的字段。构造函数可以直接使用这些数组。全局初始化表达式也可以写入后面声明的默认数组。如果后面的声明带有显式初始化表达式，该表达式仍按声明顺序执行。

在托管环境下，有类型的 Package 按每一项的声明类型初始化。例如，声明 `<int[2], int> pair;` 后，`pair[0].Length()` 为 2，`pair[1]` 为 0。给定长数组、结构体或有类型的 Package 赋 `default` 时，其中的定长数组会获得新的存储。此前已保存的数组引用仍指向原数组。

递归结构可以使用动态数组，例如 `Struct Node { Node[] Children; }`。如果将该字段改成长度大于零的定长数组，默认初始化就会无限展开，编译器在生成默认值时会报错。

## 常量

使用 `Const` 声明不能重新赋值的绑定：

```kinal
Const int MaxSize = 100;
Const string Version = "1.0.0";
Const bool Debug = true;
```

`Const` 必须有初始化表达式，并禁止重新赋值。初始化可以是函数调用等运行时表达式，`Const` 本身不保证编译期求值。数组长度等要求整数常量表达式的上下文，仍要求表达式可在编译期求值。

## 变量赋值

```kinal
count = 10;
name = "World";
```

复合赋值运算符：

```kinal
count += 5;    // count = count + 5
count -= 2;    // count = count - 2
count *= 3;    // count = count * 3
count /= 2;    // count = count / 2
count %= 7;    // count = count % 7
```

自增/自减：

```kinal
count++;   // 后置自增
count--;   // 后置自减
```

前置（`++i`、`--i`）和后置（`i++`、`i--`）形式均支持。前置表达式返回更新后的值，后置表达式返回更新前的值。

## 作用域

变量的作用域遵循块作用域规则：

```kinal
Get IO.Console;

Static Function int Main()
{
    int x = 1;          // 函数作用域

    If (x > 0)
    {
        int y = 2;      // If 块作用域
        x = y;          // 合法：x 在外层可见
    }
    // y 在此处不可访问

    For (int i = 0; i < 3; i++)
    {
        IO.Console.PrintLine(i);  // i 仅在 for 内部可见
    }

    Return x;
}
```

## 零值和省略参数

```kinal
Function int Read(int count = 12) { Return count; }

int a = Read();              // 12
int b = Read(default(int));  // 0
int c = default;             // 0
```

`default(T)` 表示 `T` 的零值，传参时含义相同。调用中的裸 `default` 仍使用形参声明的默认值，并产生警告 `W-SYN-00003`。将 `Read(default)` 改成 `Read()`。需要跳过前面的可选参数时可用[命名实参](functions.md)。

## 可空引用

构建时加 `--strict-null`，或在所选 Profile 的 `Build` 块中设置 `StrictNull = true;`。严格模式要求 `User` 和 `string` 有值，`User?` 和 `string?` 允许 `null`。可空引用沿用原引用的存储表示。

```kinal
Function string Display(User? user)
{
    If (user == null) Return "guest";
    Return user.Name;
}
```

空值判断在后续可达路径上收窄局部变量和形参的类型。重新赋值、调用可能修改捕获变量的函数都会影响判断结果。对属性做判空时，建议先将读取结果保存在局部变量中。

- 所有正常退出构造函数的路径，包括提前返回，都要完成非空字段初始化。使用隐式构造函数时需在字段声明处初始化。
- `User[2]` 要提供全部元素。允许元素初始为空时可写 `User?[10] users;`。
- `Optional<User>.Some(null)` 会报错。`Optional<User?>.Some(null)` 表示存在一个值，值为 `null`。
- `any` 保留动态语义。`int`、`bool` 等原始值类型不能为 `null`。

迁移时可在读取可空结果的地方处理缺失情况。例如 `string text = IO.File.ReadIfExists(path) ?? "";` 在文件不存在时使用空字符串。参见[空值运算符](operators.md)。

## 全局变量

在函数外部声明的变量为全局变量：

```kinal
Unit App;

int GlobalCounter = 0;   // 全局变量

Static Function void Increment()
{
    GlobalCounter++;
}
```

全局引用类型默认可设为 `null` 并在使用前初始化：

```kinal
list GlobalList = null;

Static Function void Init()
{
    GlobalList = list.Create();
}
```

## 变量遮蔽

内层作用域中可以声明与外层同名的变量（遮蔽），但实际上不推荐这样做：

```kinal
int x = 1;
If (true)
{
    int x = 2;  // 遮蔽外层 x，在此块内 x = 2
    IO.Console.PrintLine(x);  // 2
}
IO.Console.PrintLine(x);  // 1（外层 x 未被修改）
```

## 下一步

- [运算符](operators.md)
- [控制流](control-flow.md)
- [函数](functions.md)

