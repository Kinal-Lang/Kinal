# 泛型

Kinal 支持泛型函数、类、结构体、接口、方法和 Kinal 委托。编译器为实际用到的具体类型生成实现。

## 泛型函数

使用 `<T>` 声明类型参数：

```kinal
Function T Identity<T>(T value)
{
    Return value;
}
```

顶层函数可以显式传入类型，也可以让编译器根据实参推断。

```kinal
int i = Identity<int>(42);
string s = Identity("hello");
int nested = Identity<int>(Identity(42));
```

显式类型实参使用调用处的导入解析，声明中的参数和返回类型使用定义处的导入解析。
例如，库可以用自己的 `Model` 别名声明
`Function Model.Box Select<T>(T[] tags, Model.Box[] boxes)`。
调用方如果把同一个模块命名为 `Data`，就可以传入 `Data.Box[]`，并以 `Data.Box` 接收结果。
库中的函数可以分布在同一 Unit 的多个源码文件里。

类方法和属性访问器里可以直接调用泛型函数。下面的 getter 会以 `Counter` 实例化 `ReadCount`。编译器会检查 `Counter.Count` 是否存在，以及它的类型是否符合返回类型。

```kinal
Function int ReadCount<T>(T item) { Return item.Count; }

Class Counter
{
    Public int Count;
    Public Property int Total { Get { Return ReadCount<Counter>(This); } }
}
```

## 多类型参数

```kinal
Function T First<T>(T a, T b)
{
    Return a;
}

Function void Swap<T>(T a, T b)
{
    T tmp = a;
    a = b;
    b = tmp;
}
```

多个类型参数用逗号分隔：

```kinal
Function void Pair<A, B>(A first, B second)
{
    IO.Console.PrintLine([string](first));
    IO.Console.PrintLine([string](second));
}

Pair<int, string>(42, "hello");
```

## 泛型与类型安全

类型参数在编译期被具体化，每种类型组合会生成独立的实现，保持类型安全：

```kinal
Function bool AreEqual<T>(T a, T b)
{
    Return a == b;
}

AreEqual<int>(1, 1);          // true
AreEqual<string>("a", "b");   // false
AreEqual<bool>(true, false);  // false
```

## 值语义与调用组合

`Swap<T>(T a, T b)` 只交换形参副本，不修改调用方的标量变量。需要修改调用方状态时，返回 Package 或使用明确的可变引用。实例化后的函数体接受正常检查，例如数组不支持直接聚合相等，因此 `AreEqual<int[]>(...)` 无效。


## 类型推断与重载

对[可变参数函数](functions.md) `[Variadic] Function int Count<T>(T[] items)`，普通尾部实参按自身类型推断，`Expand` 按数组的元素类型推断。给定 `int[] xs`，`Count(xs)` 推断出 `T = int[]`，`Count(Expand xs)` 和 `Count(1, Expand xs)` 都推断出 `T = int`。没有实参时可以写 `Count<int>()`。

有类型的空数组仍能提供元素类型，空字面量则不能。`Count(1, Expand {})` 从 `1` 推断出 `int`，只有空字面量时可写 `Count<int>(Expand {})` 明确指定类型。

函数和方法根据声明签名和调用实参推断类型，支持嵌套的 `List<T>`、`Dict<K,V>`、数组、Package、`IO.Async.Task<T>` 和 `Function<U(T)>` 回调。命名参数先按形参名对应。同一类型参数的多次推断结果必须一致。仅在返回类型里出现的参数需要显式指定。显式类型实参必须一次给全。

```kinal
Function T First<T>(List<T> items) { Return items[0]; }
Function V Lookup<K,V>(Dict<K,V> table, K key) { Return table[key]; }
```

导入 `Get IO.Collections;` 后，`First(numbers)` 可从 `List<int>` 推断出 `int`。在 `Keep<T>(T value)` 的函数体内新增 `List<T>` 后仍可调用 `Keep(42)`。约束检查通过后，编译器按声明所属单元、所属类型和具体类型实参生成实例。显式调用与推断调用可以复用同一个实例。参见[重载选择](functions.md#显式重载)。

## 类型、方法与约束

泛型类型名使用显式类型实参，例如 `Box<int>` 和 `Box<Box<int>>`。方法 `Pick<U>(U value)` 可以写成 `box.Pick("ok")` 或 `box.Pick<string>("ok")`。

```kinal
Interface IValue { Function int Read(); }
Class Number By IValue { Public Function int Read() { Return 42; } }
Class Holder<T> Where T : IValue { Public T Item; }
Function int Read<T>(T item) Where T : IValue { Return item.Read(); }
Function Holder<T> Wrap<T>(T item) Where T : IValue
{
    Holder<T> box = New Holder<T>();
    box.Item = item;
    Return box;
}
```

`Read(New Number())` 返回 42。`Read<int>(1)` 和 `Holder<int>` 在编译时失败。多个约束写作 `Where T : ILeft, U : IRight`。每个参数支持一个类型约束。未声明约束时，成员访问等操作在实例化时检查。

## 函数值与委托

`Identity<int>` 表示具体函数，可以赋给 `Object.Function`。在顶层声明 `Delegate Function T Forward<T>(T value) By Kinal;` 后，`Forward<int> = Identity<int>;` 绑定整数实例。字符串实例有独立的绑定。C ABI 委托仍须声明具体签名。

## 完整示例

```kinal
Unit App.Generics;
Get IO.Console;

Interface Reader<T> { Function T Read(); }
Struct Pair<A,B> { A Left; B Right; }
Class Box<T> By Reader<T>
{
    Public T Value;
    Public Constructor(T value) { This.Value = value; }
    Public Function T Read() { Return This.Value; }
    Public Function U Pick<U>(U item) { Return item; }
}
Class Converter
{
    Public Function T Keep<T>(T value) { Return value; }
}
Function T Identity<T>(T value) { Return value; }

Static Function int Main()
{
    Box<int> number = New Box<int>(42);
    Box<string> name = New Box<string>("ok");
    Reader<int> reader = number;
    If (reader.Read() != 42 || name.Read() != "ok") Return 1;
    Pair<int,string> pair;
    pair.Left = number.Value;
    pair.Right = name.Value;
    Box<Box<int>> nested = New Box<Box<int>>(number);
    If (pair.Left != nested.Value.Read() || pair.Right != "ok") Return 2;
    If (number.TypeOf() != "App.Generics.Box<int>") Return 4;
    If (nested.TypeOf() != "App.Generics.Box<Box<int>>") Return 5;
    Converter converter = New Converter();
    If (converter.Keep<int>(3) != 3 || number.Pick<string>("yes") != "yes") Return 3;
    IO.Console.PrintLine(Identity(Identity<int>(reader.Read())));
    Return 0;
}
```

程序输出 `42`。同一模板的相同类型实参复用已生成的实例。不同的具体类型可能增大产物。泛型不会自动将值转换为 `any`。KNC 中的具体函数体也要满足 [VM 支持范围](../advanced/backend-support.md)。参见[类型化集合](../stdlib/collections.md)和[函数](functions.md)。
