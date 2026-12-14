# 函数

函数声明结果类型、名称、参数和函数体。以下示例默认相互独立；一个文件只能选择一个程序入口。

## 声明与入口

```kinal
Function int Add(int left, int right)
{
    Return left + right;
}
```

无结果使用 `void`，提前退出 void 函数使用 `Return;`。非 void 函数应在所需路径上返回值；void 函数不能返回一个值。支持普通顶层函数与 `Static Function` 工具函数；类中的 Static 用于区分类方法与实例方法。

Hosted 入口选择一个签名，不要同时放入同一文件：

```kinal
Static Function int Main()
{
    Return 0;
}
```

另一种形式是 `Static Function int Main(string[] args)`。`kinal run file.kn -- first second` 转发程序参数。Freestanding 通常使用 `KMain` 或显式入口符号。参见[编译器 CLI](../cli/compiler.md)。

## 默认值与命名参数

```kinal
Unit Docs.Arguments;
Get IO.Console;

Function int Add(int left = 1, int right = 2)
{
    Return left + right;
}

Static Function int Main()
{
    IO.Console.PrintLine(Add());                       // 3
    IO.Console.PrintLine(Add(10));                       // 12
    IO.Console.PrintLine(Add(right = 5, left = 10));    // 15
    IO.Console.PrintLine(Add(right = 5));               // 6
    IO.Console.PrintLine(Add(default(int), 5));         // 5
    Return 0;
}
```

固定形参中，必填项在前，可选项在后。省略实参会使用形参声明的默认值。`default(int)` 显式传入零。旧写法 `Add(10, default)` 仍选用形参默认值，并产生警告 `W-SYN-00003`。可以改成 `Add(10)`。

函数、实例方法、静态方法、泛型调用和构造函数都可按声明中的参数名绑定。例如 `This.Scale(factor = 3)` 和 `New Window(height = 480, width = 640)`。名称不存在、重复绑定或缺少必填参数都会报错。通过函数值调用时按位置传参。

先求值接收者，再按调用处从左到右的顺序对每个显式实参求值一次，最后按声明顺序补齐省略的默认值。假设 `Next()` 依次返回 1 和 2，`Pair(b = Next(), a = Next())` 总会得到 `b = 1`、`a = 2`，与形参声明顺序无关。迁移依赖旧求值顺序的代码时，可以先用独立语句保存有副作用的结果。

参数遵守普通值／引用语义。`Swap<T>(T a, T b)` 交换两个标量时只改变局部副本。需要修改调用方状态时，应使用明确的可变引用、返回更新值（例如 Package），或支持的低层指针 API。参见[内存与生命周期](../advanced/memory-management.md)。

## 可变参数与 Expand

在函数、实例方法、静态方法或构造函数上标记 `[Variadic]`，最后一个形参就会收集零个或多个实参。这个形参必须是未指定长度的数组，如 `int[]`、`T[]` 或 `any[]`，且不能有默认值。调用时用 `Expand pair` 逐个传入 `pair` 的元素。

```kinal
Unit Docs.Expansion;
Get IO.Console;

[Variadic]
Function int Count<T>(T[] items) { Return items.Length(); }

[Variadic]
Function void Log(string level = "info", any[] values)
{
    IO.Console.PrintLine(level, Expand values);
}

Static Function int Main()
{
    int[] pair = {2, 3};
    IO.Console.PrintLine(Count(pair), Count(Expand pair), Count<int>());
    Log(Expand pair);
    Log(level = "debug", Expand pair);
    Log("trace", 1, Expand pair, 4, Expand pair);
    Return 0;
}
```

```text
1 2 0
info 2 3
debug 2 3
trace 1 2 3 4 2 3
```

`Count(pair)` 收到一个数组，推断出 `T` 为 `int[]`。`Count(Expand pair)` 收到两个整数，推断出 `T` 为 `int`。没有实参可供推断时，需要显式写出类型。`Log` 再用一次 `Expand`，把收到的值逐个转发给 [PrintLine](../stdlib/console.md)。

- **参数绑定。** 先提供必填的固定参数。可选的固定参数可以省略，也可以按名称传入。遇到 `Expand` 就进入可变部分，剩余可选参数使用默认值。只有固定参数可以按名称传入，且必须写在第一个 `Expand` 之前。命名实参后不能再接普通位置实参。
- **元素类型。** 可变部分可以混用单个值和多次展开。定长和不定长数组都只展开一层，空数组贡献零个元素。字面量 `Expand {}` 使用目标形参提供的类型。元素类型要与目标匹配。目标为 `any[]` 时，编译器按需装箱。要把 `any[]` 展开给 `int[]`，应先逐个显式转换元素。
- **求值和复制。** 先求值接收者，再按书写顺序从左到右求值所有显式实参，每项只执行一次，包括 `Expand Make()` 中的调用。随后按实参顺序把元素复制到新的外层数组，最后按声明顺序计算省略的默认值。给 `items[0]` 赋值不会改写源数组的对应位置，元素引用的对象仍然共享。
- **语法和范围。** `Expand` 只在实参开头按上下文识别。`Expand(pair)` 会调用名为 `Expand` 的函数。Kinal 不使用 `...` 语法。展开适用于 Hosted 环境下能直接解析到声明的 Kinal 调用，不能用来填充固定参数、通过函数值调用或传递 [C 可变参数](ffi.md)。

常见误用及修正见[参数诊断](../advanced/error-codes/arguments.md)。

## 泛型与递归

```kinal
Function T Identity<T>(T value)
{
    Return value;
}

Function int Fibonacci(int n)
{
    If (n <= 1) { Return n; }
    Return Fibonacci(n - 1) + Fibonacci(n - 2);
}
```

可以写 `Identity<int>(42)`，也可以让编译器从 `Identity(42)` 推断类型。实例化后的函数体必须对所选类型和输出后端有效。递归消耗运行时栈／存储，不代表无限递归或尾调用保证。参见[泛型](generics.md)。

## 带签名的函数值

```kinal
Function int Apply(Function<int(int)> op, int value)
{
    Return op(value);
}

Function Function<int(int)> Offset(int n)
{
    Return Function int(int x) { Return x + n; };
}
```

`Apply(Offset(3), 4)` 返回 7。`Function<R(P1,P2)>` 描述返回类型和参数类型。无参且无返回值的动作写作 `Function<void()>`。函数引用、捕获变量的匿名函数必须与签名完全匹配，且允许在安全代码中调用。不能传入异步函数、Unsafe 函数或委托槽。

Native 按签名直接传递捕获环境和参数，KNC 使用虚拟机寄存器。带签名的值可以交给 `Object.Function` 动态调用。动态值缺少静态签名保证，禁止反向转换。

## 匿名函数与闭包

```kinal
Unit Docs.Callables;
Get IO.Console;

Function IO.Type.Object.Function MakeCounter(int start)
{
    int count = start;
    Return Function int()
    {
        count++;
        Return count;
    };
}

Static Function int Main()
{
    Var add = Function int(int left, int right)
    {
        Return left + right;
    };
    IO.Console.PrintLine(add(3, 4)); // 7

    IO.Type.Object.Function counter = MakeCounter(10);
    IO.Console.PrintLine(counter()); // 11
    IO.Console.PrintLine(counter()); // 12
    Return 0;
}
```

函数字面量采用 `Function 结果类型(参数) { ... }`。捕获变量共享对应声明的托管存储，逃逸可调用对象可在创建函数返回后继续保留和更新状态。复制可调用引用仍共享状态。Block 对象使用不同控制流操作，参见[Block](blocks.md)。

导入 `IO.Console` 后，也可将 `IO.Console.PrintLine` 等函数引用存入 `IO.Type.Object.Function`。可调用值是托管 Kinal 对象，不会自动变成任意 C 函数指针；Unsafe 表示转换不能替代 C 委托适配 ABI。

## 显式重载

每个重载参与者都需要两个属性，并具有不同的参数类型签名：

```kinal
[Overload]
[SymbolName("DescribeInt")]
Static Function string Describe(int value) { Return "int"; }

[Overload]
[SymbolName("DescribeText")]
Static Function string Describe(string value) { Return "string"; }
```

调用写作 `Describe(...)`，`SymbolName` 标识编译后的符号。仅返回类型不同无法区分重载。方法使用相同属性，构造函数直接按参数签名区分。

对每个显式实参分别比较可行候选，优先级从高到低如下。

1. 具体类型精确匹配。
2. 泛型推断后精确匹配。
3. 转为基类或接口。
4. 无损数值转换，包括可表示的整数字面量。
5. 装入 `any`。
6. 从 `any` 隐式取值并检查类型。

候选必须在每个实参上都不差于对手，且至少一处更好，才会胜出。转换完全相同时，优先选择固定参数签名。如果仍然并列，优先选择非泛型声明。转换更好的候选仍然胜出。例如，传入 `1` 时，可变的 `int[]` 重载优于固定的 `any` 重载。不同实参分别偏向不同候选时会报歧义。有损隐式转换不能用于选择重载。显式类型实参只匹配类型参数个数相同的泛型声明。

同一 Unit 分布在多个文件时，顶层函数仍共享一个命名空间。普通函数在该 Unit 内只能定义一次。每个重载都需要不同的参数类型列表，并使用该 Unit 内尚未占用的编译后符号名。例如，在 `Unit Models` 中，`Box` 和 `Models.Box` 表示同一个参数类型。不同 Unit 可以各自定义同名函数。

## 多个返回值

```kinal
Unit Docs.Results;
Get IO.Console;

Function <int, string> Status()
{
    Return <200, "OK">;
}

Static Function int Main()
{
    Object.Package status<code, message> = Status();
    IO.Console.PrintLine(status.code);
    IO.Console.PrintLine(status.message);
    Return 0;
}
```

Package 别名属于声明，不属于类型。使用常量索引或声明别名访问；Package v1 不支持解构。参见[类型系统](types.md)。

## 安全、异步、Extern 与 Delegate

| 形式 | 用途 |
|------|------|
| `Safe Function` | 安全实现，可调用 Safe 和 Trusted 函数 |
| `Trusted Function` | 允许调用 Unsafe 操作的受审计桥接层 |
| `Unsafe Function` | 显式不安全实现，包括原始指针操作 |
| `Async Function` | 产生任务，声明的结果类型是 Await 后的值类型 |
| `Extern ... By C` | 由原生链接器绑定的外部符号 |
| `Delegate ... By C` | 运行时可绑定的 C ABI 可调用槽 |
| `Delegate ... By Kinal` | 运行时可绑定的 Kinal 可调用槽 |

Extern 和 C 委托签名使用显式 C ABI 编组。Kinal 委托支持泛型。C 委托需要具体签名。委托不支持异步。Async 的返回包装和调用也不同于普通函数。参见[异步](async.md)、[安全](safety.md)、[FFI](ffi.md)。

Block 内局部声明参见[Block](blocks.md)。跨 Unit 函数需要先导入，再使用可见限定名或显式符号别名调用；普通 `Get` 不会将所有函数注入裸名称作用域。
