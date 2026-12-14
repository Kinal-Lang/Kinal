# 运算符

Kinal 提供完整的算术、逻辑、比较、位运算以及类型转换运算符。

## 算术运算符

```kinal
int a = 10;
int b = 3;

int sum  = a + b;    // 13
int diff = a - b;    // 7
int prod = a * b;    // 30
int quot = a / b;    // 3（整数除法）
int rem  = a % b;    // 1（取余）
```

浮点数除法：

```kinal
float x = 10.0;
float y = 3.0;
float result = x / y;  // 3.333...
```

最终整数类型为无符号类型时，`/` 与 `%` 在 Native 和 VM 构建中都使用无符号
除法与取余语义。
有符号整数相除时向零取整。例如，`-7 / 3` 得到 `-2`，`-7 % 3` 得到 `-1`。

在 `hash = (hash * 31 + [int](bytes[i])) % 1000000007` 这样的 Native 循环中，
当累积值位于零到模数减一之间，且编译器能证明合并后的运算不会溢出时，
可以把连续几次更新合并后再取余。负数种子、超出该范围的初值，以及末尾不足一组的元素，
都按源码逐次计算。

### 字符串拼接

`+` 运算符可用于字符串拼接：

```kinal
string s = "Hello" + ", " + "World!";  // "Hello, World!"
```

### 自增/自减

```kinal
int i = 0;
i++;   // i = 1（后置自增）
i--;   // i = 0（后置自减）
```

### 复合赋值运算符

```kinal
int n = 10;
n += 5;   // 15
n -= 3;   // 12
n *= 2;   // 24
n /= 4;   // 6
n %= 4;   // 2
```

## 比较运算符

所有比较运算符返回 `bool`：

```kinal
int a = 5;
int b = 3;
bool eq = a == b;   // false
bool ne = a != b;   // true
bool lt = a < b;    // false
bool le = a <= b;   // false
bool gt = a > b;    // true
bool ge = a >= b;   // true
```

字符串比较使用 `==` 和 `!=` 进行内容比较：

```kinal
string s1 = "hello";
string s2 = "hello";
bool same = s1 == s2;  // true
```

aggregate 值（包括数组、结构体和 Package）以及 `any` 不支持直接使用
`==` 或 `!=`。应显式比较所需的字段/元素，或者先把 `any` 转换/解包为可比较的具体
类型。不受支持的相等比较在 Native 和 VM 构建中都会产生编译期错误。

数值转换后的整数比较类型为无符号类型时，`<`、`<=`、`>`、`>=` 在两个后端中
都使用无符号排序语义。

## 逻辑运算符

| 运算符 | 含义 | 说明 |
|--------|------|------|
| `&&` | 逻辑与 | 短路求值 |
| `\|\|` | 逻辑或 | 短路求值 |
| `!` | 逻辑非 | 翻转布尔值 |

```kinal
bool a = true;
bool b = false;

bool and_result = a && b;   // false
bool or_result  = a || b;   // true
bool not_result = !a;       // false
```

**短路求值**：`&&` 若左侧为 `false` 则不求值右侧；`||` 若左侧为 `true` 则不求值右侧。

```kinal
Function bool SafeCheck(string s)
{
    Return s != null && s.Length() > 0;  // s 为 null 时不会调用 Length()
}
```

## 位运算符

适用于整数类型（`int`、`i8`~`i64`、`u8`~`u64`、`byte`）：

```kinal
int a = 5;   // 0101
int b = 3;   // 0011

int and = a & b;    // 0001 = 1（按位与）
int or  = a | b;    // 0111 = 7（按位或）
int xor = a ^ b;    // 0110 = 6（按位异或）
int shl = a << 1;   // 1010 = 10（左移）
int shr = a >> 1;   // 0010 = 2（右移）
int inv = ~a;       // 按位取反（结果依平台）
```

最终整数类型为无符号类型时，`>>` 是逻辑右移，高位补零；有符号整数右移会保留
符号位。

位运算复合赋值暂不支持（需展开写：`n = n & mask`）。

## 类型转换运算符

Kinal 使用 `[目标类型](表达式)` 语法进行显式类型转换：

```kinal
// 数值类型间转换
int i = 65;
char c = [char](i);       // 'A'
float f = [float](i);     // 65.0
u8 u = [u8](i);            // 65

// string 与数值互转
string s = [string](42);  // "42"
int n = [int]("100");     // 100
bool b = [bool]("1");     // true

// any 解包
any a = 3.14;
float pi = [float](a);

// 字符串到字符数组
Var chars = [c]"abc";      // char[3] = ['a', 'b', 'c']
```

使用 `IO.Type.*` 前缀也可用于转换（等价于 `[type](...)`）：

```kinal
string s = IO.Type.string(42);   // "42"
int n = IO.Type.int("100");      // 100
```

类 / 接口层级内的引用转换也使用同一套语法：

```kinal
Animal a = New Dog();
Dog d = [Dog](a);            // 受检向下转型
IRunner r = [IRunner](a);    // 受检接口转型
Animal b = [Animal](r);      // 受检转回基类
Dog none = [Dog](null);      // null 仍然是 null
```

规则：

- 向上转型仍然可以直接赋值，所以显式 cast 通常只在向下转型或接口之间转换时需要。
- 受检对象转换只有在运行时对象真实匹配目标类型时才会成功。
- 受检对象转换失败会抛出 `IO.Error`。
- Hosted native 与 bootstrap VM/KNC 后端在这里保持同样的受检转换语义。
- 如果你希望走分支而不是异常，优先用 `Is`。

类也可以声明多个自定义转换入口 `[Cast]`：

```kinal
Class User
{
    Public string Name;

    [Cast]
    Public Static Function User From(dict value)
    {
        User user = New User();
        user.Name = [string](value.TryFetch("name", ""));
        Return user;
    }
}

dict data = IO.Json.Parse("{\"name\":\"kinal\"}");
User user = [User](data);
```

自定义转换规则：

- `[Cast]` 写在类方法上，不是写在类声明上。
- 一个类可以声明多个 `[Cast]` 方法。
- 该方法必须是 `Public Static`。
- 该方法的返回类型必须是它所属的类。
- 该方法必须正好接收一个参数。
- `[Target](value)` 会选择那个“参数类型可以接收源值”的唯一 `[Cast]` 方法。
- 如果同一个源值同时匹配多个 `[Cast]` 方法，编译器会报 `Ambiguous Cast`。
- 如果本来就是类 / 接口层级内的受检转换，编译器仍然优先走原有的层级 cast 语义。

## Is 类型检查运算符

```kinal
Animal a = New Dog();
bool isDog = a Is Dog;      // true
bool isCat = a Is Cat;      // false
bool hasValue = a Is any;   // true
```

结合 `If` 实现模式匹配：

```kinal
If (a Is Dog d)
{
    d.Bark();   // d 类型为 Dog
}
```

## 条件表达式

支持三元和 If 表达式，只求值所选结果分支：

```kinal
int left = 3;
int right = 7;
int maximum = left > right ? left : right;
int same = If (left > right) { left } Else { right };
```

条件为布尔值，两个分支的结果类型需要兼容。

## 安全访问和空值回退

```kinal
string name = user?.Name ?? "guest";
int age = user?.Age ?? 0;
user?.Rename(NextName());
```

`?.` 只求值一次接收者。接收者为空时会跳过访问，方法实参也不会求值。返回引用时可以继续链式访问。返回标量时需紧接 `??` 提供回退值。返回 `void` 的方法可以单独调用。

`a ?? b` 只在 `a` 为空时求值 `b`。空字符串是有效值。`a ?? b ?? c` 按 `a ?? (b ?? c)` 结合。混用 `??` 和 `?:` 时建议加括号。

## 集合下标

类实例的 `items[key]` 调用 `Fetch(key)`，`items[key] = value` 调用 `Store(key, value)`。普通方法的参数类型、重载和访问权限规则均适用。接收者、键和值各求值一次。`List<T>` 和 `Dict<K,V>` 的 `Store` 返回 `void`。集合下标不支持 `++`、`--` 和复合赋值。需要更新时先保存接收者和键，再显式读写。参见[泛型集合](../stdlib/collections.md)。

## 运算符优先级

从高到低排列。空值回退、条件表达式和赋值从右向左结合。

| 优先级 | 运算符 |
|--------|--------|
| 1（最高）| `!`、`~`、`-`（一元负号） |
| 2 | `*`、`/`、`%` |
| 3 | `+`、`-` |
| 4 | `<<`、`>>` |
| 5 | `<`、`<=`、`>`、`>=` |
| 6 | `==`、`!=` |
| 7 | `&` |
| 8 | `^` |
| 9 | `\|` |
| 10 | `&&` |
| 11 | `\|\|` |
| 12 | `??`、`? :` |
| 13（最低） | `=`、`+=`、`-=`、`*=`、`/=`、`%=` |

建议使用括号明确优先级：

```kinal
int result = (a + b) * (c - d);
bool check = (x > 0) && (y < 100);
```

## 下一步

- [控制流](control-flow.md)
- [类型系统](types.md)

