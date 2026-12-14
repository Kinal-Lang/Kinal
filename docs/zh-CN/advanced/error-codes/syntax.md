# 语法诊断

缺少关键字、分隔符、括号、标识符或结构体边界时触发。

本页记录预注册模板。正确示例展示支持的写法；触发形态用于说明规则或解析状态，可能依赖外围声明，或在当前 C 编译器中先报告其他诊断。

---

## 错误码目录

| 错误码 | 标题 | 默认详情 |
|------|------|----------|
| `E-SYN-00001` | Expected '/>' | Missing '/>' after block body |
| `E-SYN-00002` | Unexpected Token | Unexpected token in expression |
| `W-SYN-00001` | Legacy Array Syntax | Use 'Type[] name' instead of 'Type name[]' |
| `W-SYN-00002` | Legacy Constructor Syntax | Use 'Constructor(...)' instead of 'Function ClassName(...)' |
| `W-SYN-00003` | Legacy Default Argument | Omit the argument to use the parameter default or pass default(Type) for the type default |
| `E-SYN-00003` | Expected '(' | Missing '(' |
| `E-SYN-00004` | Expected '(' | Missing '(' after Align |
| `E-SYN-00005` | Expected '(' | Missing '(' after Constructor |
| `E-SYN-00006` | Expected '(' | Missing '(' after If |
| `E-SYN-00007` | Expected '(' | Missing '(' after cast type |
| `E-SYN-00008` | Expected '(' | Missing '(' after class name |
| `E-SYN-00009` | Expected '(' | Missing '(' after function name |
| `E-SYN-00010` | Expected '(' | Missing '(' after function return type |
| `E-SYN-00011` | Expected '(' | Missing '(' after method name |
| `E-SYN-00012` | Expected ')' | Missing ')' |
| `E-SYN-00013` | Expected ')' | Missing ')' after Align |
| `E-SYN-00014` | Expected ')' | Missing ')' after If condition |
| `E-SYN-00015` | Expected ')' | Missing ')' after catch parameter |
| `E-SYN-00016` | Expected ')' | Missing ')' after for clause |
| `E-SYN-00017` | Expected ')' | Missing ')' after parameters |
| `E-SYN-00018` | Expected ')' | Missing ')' in attribute |
| `E-SYN-00019` | Expected ')' | Missing ')' in call |
| `E-SYN-00020` | Expected ')' | Missing ')' in cast expression |
| `E-SYN-00021` | Expected ')' | Missing ')' in constructor call |
| `E-SYN-00022` | Expected ')' | Missing ')' in member call |
| `E-SYN-00023` | Expected '/' | Missing '/>' after block body |
| `E-SYN-00024` | Expected '/' | Missing '</' before block body |
| `E-SYN-00025` | Expected ':' | Missing ':' in conditional expression |
| `E-SYN-00026` | Expected '<' | Missing '</' before block body |
| `E-SYN-00027` | Expected '<' | Missing '<' before generic type arguments |
| `E-SYN-00028` | Expected '>' | Missing '/>' after block body |
| `E-SYN-00029` | Expected '>' | Missing '>' after generic type arguments |
| `E-SYN-00030` | Expected '>' | Missing '>' after generic type parameter list |
| `E-SYN-00031` | Expected '[' | Missing '[' in cast expression |
| `E-SYN-00032` | Expected ']' | Missing ']' |
| `E-SYN-00033` | Expected ']' | Missing ']' after attribute |
| `E-SYN-00034` | Expected ']' | Missing ']' after index |
| `E-SYN-00035` | Expected ']' | Missing ']' in cast expression |
| `E-SYN-00036` | Expected '{' | Missing '{' |
| `E-SYN-00037` | Expected '{' | Missing '{' in Else expression |
| `E-SYN-00038` | Expected '{' | Missing '{' in If expression |
| `E-SYN-00039` | Expected '{' | Missing '{' in class |
| `E-SYN-00040` | Expected '{' | Missing '{' in enum |
| `E-SYN-00041` | Expected '{' | Missing '{' in interface |
| `E-SYN-00042` | Expected '{' | Missing '{' in struct |
| `E-SYN-00043` | Expected '}' | Missing '}' |
| `E-SYN-00044` | Expected '}' | Missing '}' in Else expression |
| `E-SYN-00045` | Expected '}' | Missing '}' in If expression |
| `E-SYN-00046` | Expected '}' | Missing '}' in array literal |
| `E-SYN-00047` | Expected '}' | Missing '}' in enum |
| `E-SYN-00048` | Unexpected End Of File | Unexpected end of file while parsing expression |
| `E-SYN-00049` | Unexpected End Of File | Unexpected end of file while parsing variable declaration |
| `E-SYN-00050` | Unterminated String Literal | String literal is missing a closing quote |
| `E-SYN-00051` | Expected Block | Expected 'Block' keyword |
| `E-SYN-00052` | Expected Catch | Missing 'Catch' after Try block |
| `E-SYN-00053` | Expected Class | Expected 'Class' keyword |
| `E-SYN-00054` | Expected Constructor | Expected 'Constructor' keyword |
| `E-SYN-00055` | Expected Else | If expression requires Else branch |
| `E-SYN-00056` | Expected Enum | Expected 'Enum' keyword |
| `E-SYN-00057` | Expected For | Expected 'For' keyword |
| `E-SYN-00058` | Expected Function | Expected 'Function' keyword |
| `E-SYN-00059` | Expected Get | Expected 'Get' keyword |
| `E-SYN-00060` | Expected Identifier | Expected block name |
| `E-SYN-00061` | Expected Identifier | Expected block variable name |
| `E-SYN-00062` | Expected Identifier | Expected catch variable name |
| `E-SYN-00063` | Expected Identifier | Expected class name |
| `E-SYN-00064` | Expected Identifier | Expected enum member |
| `E-SYN-00065` | Expected Identifier | Expected enum name |
| `E-SYN-00066` | Expected Identifier | Expected field name |
| `E-SYN-00067` | Expected Identifier | Expected function name |
| `E-SYN-00068` | Expected Identifier | Expected generic type parameter name |
| `E-SYN-00069` | Expected Identifier | Expected interface name |
| `E-SYN-00070` | Expected Identifier | Expected method name |
| `E-SYN-00071` | Expected Identifier | Expected name |
| `E-SYN-00072` | Expected Identifier | Expected parameter name |
| `E-SYN-00073` | Expected Identifier | Expected record name |
| `E-SYN-00074` | Expected Identifier | Expected remote name |
| `E-SYN-00075` | Expected Identifier | Expected specifier |
| `E-SYN-00076` | Expected Identifier | Expected struct name |
| `E-SYN-00077` | Expected Identifier | Expected variable name |
| `E-SYN-00078` | Expected Identifier | Extern binding requires an identifier (C/System) |
| `E-SYN-00079` | Expected If | Expected 'If' keyword |
| `E-SYN-00080` | Expected If | Expected 'If' keyword in expression |
| `E-SYN-00081` | Expected Interface | Expected 'Interface' keyword |
| `E-SYN-00082` | Expected Jump | Expected 'Jump' keyword |
| `E-SYN-00083` | Expected Number | Align requires a number |
| `E-SYN-00084` | Expected Number | Enum value requires a number |
| `E-SYN-00085` | Expected Record | Expected 'Record' keyword |
| `E-SYN-00086` | Expected Semicolon | Abstract method requires ';' |
| `E-SYN-00087` | Expected Semicolon | Extern function requires ';' |
| `E-SYN-00088` | Expected Semicolon | Missing ';' after Get |
| `E-SYN-00089` | Expected Semicolon | Missing ';' after Jump |
| `E-SYN-00090` | Expected Semicolon | Missing ';' after Throw |
| `E-SYN-00091` | Expected Semicolon | Missing ';' after Unit |
| `E-SYN-00092` | Expected Semicolon | Missing ';' after break |
| `E-SYN-00093` | Expected Semicolon | Missing ';' after continue |
| `E-SYN-00094` | Expected Semicolon | Missing ';' after declaration |
| `E-SYN-00095` | Expected Semicolon | Missing ';' after expression |
| `E-SYN-00096` | Expected Semicolon | Missing ';' after field |
| `E-SYN-00097` | Expected Semicolon | Missing ';' after for condition |
| `E-SYN-00098` | Expected Semicolon | Missing ';' after return |
| `E-SYN-00099` | Expected Semicolon | Missing ';' after variable declaration |
| `E-SYN-00100` | Expected Semicolon | Missing ';' in for initializer |
| `E-SYN-00101` | Expected Struct | Expected 'Struct' keyword |
| `E-SYN-00102` | Expected Throw | Expected 'Throw' keyword |
| `E-SYN-00103` | Expected Try | Expected 'Try' keyword |
| `E-SYN-00104` | Expected While | Expected 'While' keyword |
| `E-SYN-00105` | Expected '}' | Unexpected end of file while parsing block |
| `E-SYN-00106` | Unexpected Top-Level Token | Expected a top-level declaration (Function/Class/Struct/Enum/Interface/variable declaration) |
| `E-SYN-00107` | Invalid Global Modifier | Top-level global variables cannot use function modifiers like Static/Extern/Delegate/Safe/Trusted/Unsafe/Async |
| `E-SYN-00108` | Statement Too Deep | Statement nesting exceeds parser recursion limit |

---

## E-SYN-00001 — Expected '/>'

- 级别：错误
- 默认详情：Missing '/>' after block body
- 说明：Block 结束标记不完整。

错误示例：

```kinal
Block Demo</
    Record A;
>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：Block 使用一对特殊边界 `</` 和 `/>` 包住主体。

修复方式：把结束边界补成 `/>`。

---

## E-SYN-00002 — Unexpected Token

- 级别：错误
- 默认详情：Unexpected token in expression
- 说明：表达式里出现了解析器不期望的 token。

错误示例：

```kinal
int value = +* 1;
```

正确示例：

```kinal
int value = -1;
```

原因：当前 token 序列无法组成合法表达式。

修复方式：检查最近的运算符、括号和分隔符是否写错。

---

## W-SYN-00001 — Legacy Array Syntax

- 级别：警告
- 默认详情：Use 'Type[] name' instead of 'Type name[]'
- 说明：动态数组参数或变量仍在使用旧式 `Type name[]` 写法。

错误示例：

```kinal
Static Function int Main(string args[])
{
    Return 0;
}
```

正确示例：

```kinal
Static Function int Main(string[] args)
{
    Return 0;
}
```

原因：语言已经统一把动态数组类型写法收敛到 `Type[] name`。

修复方式：把所有旧式 `Type name[]` 批量改成 `Type[] name`。

---

## W-SYN-00002 — Legacy Constructor Syntax

- 级别：警告
- 默认详情：Use 'Constructor(...)' instead of 'Function ClassName(...)'
- 说明：命名构造函数旧写法仍可识别，但已不再推荐。

错误示例：

```kinal
Class Counter
{
    Public Function Counter(int start)
    {
    }
}
```

正确示例：

```kinal
Class Counter
{
    Public Constructor(int start)
    {
    }
}
```

原因：`Constructor(...)` 关键字形式更清晰，也更不容易和普通函数混淆。

修复方式：把旧式同名函数构造器改成 `Constructor`。

---

## W-SYN-00003 — Legacy Default Argument

若声明为 `Function int Add(int a, int b = 5)`，旧写法 `Add(1, default)` 会选择 `5` 并产生警告。要保留该行为，写 `Add(1)`。`Add(1, default(int))` 会显式传入零。参见[函数](../../language/functions.md)。

---

## E-SYN-00003 — Expected '('

- 级别：错误
- 默认详情：Missing '('
- 说明：当前位置的 token 序列不符合当前语法规则。

触发形态（依赖上下文）：

```kinal
// 当前写法无法组成合法语法
???
```

正确示例：

```kinal
// 改成语言文档中已定义的对应语法形式
Function int Main()
{
    Return 0;
}
```

原因：解析器在当前上下文中没有找到能够继续归约的合法语法。

修复方式：优先检查最近的关键字、括号、花括号、尖括号和分号。

---

## E-SYN-00004 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after Align
- 说明：`Align` 后缺少左括号。

错误示例：

```kinal
Struct Pair By Align 8)
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair By Align(8)
{
    int Left;
}
```

原因：`Align` 需要用函数式参数形式写成 `Align(n)`。

修复方式：在 `Align` 后补上完整的括号对。

---

## E-SYN-00005 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after Constructor
- 说明：构造函数参数列表前缺少左括号。

触发形态（依赖上下文）：

```kinal
Public Constructor int value)
{
}
```

正确示例：

```kinal
Class User
{
    Public Constructor(int value) {}
}
```

原因：构造函数签名的参数部分必须用圆括号包裹。

修复方式：在构造函数名后补上 `(`。

---

## E-SYN-00006 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after If
- 说明：`If` 条件前缺少左括号。

触发形态（依赖上下文）：

```kinal
If true)
{
    Return 1;
}
```

正确示例：

```kinal
If (true)
{
    Return 1;
}
```

原因：`If` 条件表达式必须写在括号内。

修复方式：补上 `(` 并保证条件表达式完整。

---

## E-SYN-00007 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after cast type
- 说明：显式转换在闭合类型方括号后缺少左括号。

触发形态（依赖上下文）：

```kinal
int value = [int]42);
```

正确示例：

```kinal
int value = [int](42);
```

原因：Kinal 的 cast 语法固定为 `[type](expr)`。

修复方式：把被转换表达式放进圆括号。

---

## E-SYN-00008 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after class name
- 说明：构造调用在类名后缺少左括号。

错误示例：

```kinal
User user = New User;
```

正确示例：

```kinal
Class User {}

User user = New User();
```

原因：`New Type(...)` 的参数列表必须显式出现。

修复方式：在类名后补上参数括号。

---

## E-SYN-00009 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after function name
- 说明：函数或方法调用缺少左括号。

触发形态（依赖上下文）：

```kinal
PrintLine "hello");
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：调用表达式需要用括号包住参数列表。

修复方式：在被调目标后补上 `(`。

---

## E-SYN-00010 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after function return type
- 说明：函数声明在返回类型后缺少参数列表左括号。

触发形态（依赖上下文）：

```kinal
Function int Add int a, int b)
{
    Return a + b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}
```

原因：函数签名要求在函数名后立即开始参数列表。

修复方式：为参数列表补上左括号。

---

## E-SYN-00011 — Expected '('

- 级别：错误
- 默认详情：Missing '(' after method name
- 说明：函数或方法调用缺少左括号。

触发形态（依赖上下文）：

```kinal
PrintLine "hello");
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：调用表达式需要用括号包住参数列表。

修复方式：在被调目标后补上 `(`。

---

## E-SYN-00012 — Expected ')'

- 级别：错误
- 默认详情：Missing ')'
- 说明：当前位置的 token 序列不符合当前语法规则。

触发形态（依赖上下文）：

```kinal
// 当前写法无法组成合法语法
???
```

正确示例：

```kinal
// 改成语言文档中已定义的对应语法形式
Function int Main()
{
    Return 0;
}
```

原因：解析器在当前上下文中没有找到能够继续归约的合法语法。

修复方式：优先检查最近的关键字、括号、花括号、尖括号和分号。

---

## E-SYN-00013 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' after Align
- 说明：`Align` 参数列表缺少右括号。

错误示例：

```kinal
Struct Pair By Align(8
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair By Align(8)
{
    int Left;
}
```

原因：`Align` 必须形成完整的 `Align(n)` 结构。

修复方式：补上缺失的右括号。

---

## E-SYN-00014 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' after If condition
- 说明：`If` 条件结尾缺少右括号。

触发形态（依赖上下文）：

```kinal
If (value > 0
{
    Return 1;
}
```

正确示例：

```kinal
int value = 1;
If (value > 0)
{
    Return 1;
}
```

原因：条件表达式没有被完整闭合。

修复方式：在条件末尾补上 `)`。

---

## E-SYN-00015 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' after catch parameter
- 说明：`Catch` 参数列表缺少右括号。

触发形态（依赖上下文）：

```kinal
Catch (IO.Error err
{
}
```

正确示例：

```kinal
Get IO.Error;

Try
{
    Throw New IO.Error("Example", "message");
}
Catch (IO.Error err)
{
}
```

原因：catch 参数声明必须完整闭合后才能进入语句块。

修复方式：在 `Catch (...)` 末尾补上 `)`。

---

## E-SYN-00016 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' after for clause
- 说明：`For` 头部缺少右括号。

错误示例：

```kinal
For (int i = 0; i < 10; i = i + 1
{
}
```

正确示例：

```kinal
For (int i = 0; i < 10; i = i + 1)
{
}
```

原因：循环头部没有完整闭合。

修复方式：在 `For (...)` 末尾补上 `)`。

---

## E-SYN-00017 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' after parameters
- 说明：形参列表缺少右括号。

错误示例：

```kinal
Function int Add(int a, int b
{
    Return a + b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}
```

原因：参数列表没有完成闭合。

修复方式：在最后一个参数后补上 `)`。

---

## E-SYN-00018 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' in attribute
- 说明：属性参数列表缺少右括号。

触发形态（依赖上下文）：

```kinal
[Route("/ping"]
```

正确示例：

```kinal
Meta Route(string path)
{
    On @function;
    Keep @runtime;
}

[Route("/ping")]
Function void Ping()
{
}

Static Function int Main()
{
    Ping();
    Return 0;
}
```

原因：属性调用和普通调用一样需要完整括号对。

修复方式：补上属性参数列表的右括号。

---

## E-SYN-00019 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' in call
- 说明：调用参数列表缺少右括号。

错误示例：

```kinal
PrintLine("hello";
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：调用表达式没有完整闭合。

修复方式：在参数列表末尾补上 `)`。

---

## E-SYN-00020 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' in cast expression
- 说明：显式转换缺少右括号。

错误示例：

```kinal
int value = [int]("42";
```

正确示例：

```kinal
int value = [int]("42");
```

原因：cast 语法必须完整符合 `[type](expr)`。

修复方式：在转换表达式末尾补上 `)`。

---

## E-SYN-00021 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' in constructor call
- 说明：调用参数列表缺少右括号。

触发形态（依赖上下文）：

```kinal
PrintLine("hello";
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：调用表达式没有完整闭合。

修复方式：在参数列表末尾补上 `)`。

---

## E-SYN-00022 — Expected ')'

- 级别：错误
- 默认详情：Missing ')' in member call
- 说明：调用参数列表缺少右括号。

触发形态（依赖上下文）：

```kinal
PrintLine("hello";
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：调用表达式没有完整闭合。

修复方式：在参数列表末尾补上 `)`。

---

## E-SYN-00023 — Expected '/'

- 级别：错误
- 默认详情：Missing '/>' after block body
- 说明：Block 结束标记不完整。

错误示例：

```kinal
Block Demo</
    Record A;
>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：Block 使用一对特殊边界 `</` 和 `/>` 包住主体。

修复方式：把结束边界补成 `/>`。

---

## E-SYN-00024 — Expected '/'

- 级别：错误
- 默认详情：Missing '</' before block body
- 说明：Block 起始边界不完整。

错误示例：

```kinal
Block Demo
    Record A;
/>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：Block 主体前必须先进入块体分隔符。

修复方式：在 Block 名后补上 `</`。

---

## E-SYN-00025 — Expected ':'

- 级别：错误
- 默认详情：Missing ':' in conditional expression
- 说明：条件表达式缺少 `:` 分隔真假分支。

错误示例：

```kinal
int value = ok ? 1 0;
```

正确示例：

```kinal
bool ok = true;
int value = ok ? 1 : 0;
```

原因：三元条件表达式需要 `?` 和 `:` 成对出现。

修复方式：在真假分支之间补上 `:`。

---

## E-SYN-00026 — Expected '<'

- 级别：错误
- 默认详情：Missing '</' before block body
- 说明：Block 起始边界不完整。

错误示例：

```kinal
Block Demo
    Record A;
/>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：Block 主体前必须先进入块体分隔符。

修复方式：在 Block 名后补上 `</`。

---

## E-SYN-00027 — Expected '<'

- 级别：错误
- 默认详情：Missing '<' before generic type arguments
- 说明：泛型调用缺少左尖括号。

触发形态（依赖上下文）：

```kinal
Identity int>(1);
```

正确示例：

```kinal
Function T Identity<T>(T value)
{
    Return value;
}

int result = Identity<int>(1);
```

原因：显式类型参数必须完整包在尖括号里。

修复方式：在类型参数列表前补上 `<`。

---

## E-SYN-00028 — Expected '>'

- 级别：错误
- 默认详情：Missing '/>' after block body
- 说明：Block 结束标记不完整。

错误示例：

```kinal
Block Demo</
    Record A;
>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：Block 使用一对特殊边界 `</` 和 `/>` 包住主体。

修复方式：把结束边界补成 `/>`。

---

## E-SYN-00029 — Expected '>'

- 级别：错误
- 默认详情：Missing '>' after generic type arguments
- 说明：泛型类型参数列表缺少右尖括号。

触发形态（依赖上下文）：

```kinal
Identity<int(1);
```

正确示例：

```kinal
Function T Identity<T>(T value)
{
    Return value;
}

int result = Identity<int>(1);
```

原因：尖括号必须成对闭合。

修复方式：在类型参数列表末尾补上 `>`。

---

## E-SYN-00030 — Expected '>'

- 级别：错误
- 默认详情：Missing '>' after generic type parameter list
- 说明：泛型类型参数列表缺少右尖括号。

触发形态（依赖上下文）：

```kinal
Identity<int(1);
```

正确示例：

```kinal
Function T Identity<T>(T value)
{
    Return value;
}

int result = Identity<int>(1);
```

原因：尖括号必须成对闭合。

修复方式：在类型参数列表末尾补上 `>`。

---

## E-SYN-00031 — Expected '['

- 级别：错误
- 默认详情：Missing '[' in cast expression
- 说明：显式转换缺少左方括号。

触发形态（依赖上下文）：

```kinal
int value = int](1);
```

正确示例：

```kinal
int value = [int](1);
```

原因：Kinal 用方括号包住转换目标类型。

修复方式：在类型前补上 `[`。

---

## E-SYN-00032 — Expected ']'

- 级别：错误
- 默认详情：Missing ']'
- 说明：当前方括号结构缺少右方括号。

触发形态（依赖上下文）：

```kinal
int[] values = { 1, 2;
```

正确示例：

```kinal
int[] values = { 1, 2 };
```

原因：解析器检测到一个未闭合的方括号结构。

修复方式：补上缺失的 `]` 或者修正整段结构。

---

## E-SYN-00033 — Expected ']'

- 级别：错误
- 默认详情：Missing ']' after attribute
- 说明：属性缺少右方括号。

触发形态（依赖上下文）：

```kinal
[Route("/ping")
```

正确示例：

```kinal
Meta Route(string path)
{
    On @function;
    Keep @runtime;
}

[Route("/ping")]
Function void Ping()
{
}

Static Function int Main()
{
    Ping();
    Return 0;
}
```

原因：属性声明必须被 `[` 和 `]` 包裹。

修复方式：在属性末尾补上 `]`。

---

## E-SYN-00034 — Expected ']'

- 级别：错误
- 默认详情：Missing ']' after index
- 说明：索引表达式缺少右方括号。

错误示例：

```kinal
int first = values[0;
```

正确示例：

```kinal
int[] values = {1, 2};
int first = values[0];
```

原因：索引访问必须形成完整的 `expr[index]`。

修复方式：在索引末尾补上 `]`。

---

## E-SYN-00035 — Expected ']'

- 级别：错误
- 默认详情：Missing ']' in cast expression
- 说明：显式转换缺少右方括号。

触发形态（依赖上下文）：

```kinal
int value = [int(1);
```

正确示例：

```kinal
int value = [int](1);
```

原因：cast 的类型部分没有正确闭合。

修复方式：在类型后补上 `]`。

---

## E-SYN-00036 — Expected '{'

- 默认详情：Missing '{'
- 通用解析模板：需要花括号的上下文缺少开始括号。普通 If 可以使用单条无花括号语句，这不触发该错误。Switch、类声明等具体结构可能报告各自的花括号错误码。

检查当前语法位置与首条诊断，见[控制流](../../language/control-flow.md)。

---

## E-SYN-00037 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in Else expression
- 说明：If 表达式的 Else 分支缺少左花括号。

错误示例：

```kinal
int value = If (ok) { 1 } Else 0 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：If 表达式的每个分支都必须是块。

修复方式：为 Else 分支补上 `{`。

---

## E-SYN-00038 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in If expression
- 说明：If 表达式的真分支缺少左花括号。

错误示例：

```kinal
int value = If (ok) 1 } Else { 0 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：If 表达式要求真分支和假分支都使用块语法。

修复方式：为真分支补上 `{`。

---

## E-SYN-00039 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in class
- 说明：类声明缺少左花括号。

错误示例：

```kinal
Class User
    Public int Age;
}
```

正确示例：

```kinal
Class User
{
    Public int Age;
}
```

原因：类体必须被花括号包住。

修复方式：在类名后补上 `{`。

---

## E-SYN-00040 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in enum
- 说明：枚举声明缺少左花括号。

触发形态（依赖上下文）：

```kinal
Enum State
    Ready
}
```

正确示例：

```kinal
Enum State
{
    Ready
}
```

原因：枚举成员列表必须写在花括号中。

修复方式：在枚举名后补上 `{`。

---

## E-SYN-00041 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in interface
- 说明：接口声明缺少左花括号。

错误示例：

```kinal
Interface IValue
    Function int Value();
}
```

正确示例：

```kinal
Interface IValue
{
    Function int Value();
}
```

原因：接口成员列表必须放在花括号中。

修复方式：在接口名后补上 `{`。

---

## E-SYN-00042 — Expected '{'

- 级别：错误
- 默认详情：Missing '{' in struct
- 说明：结构体声明缺少左花括号。

错误示例：

```kinal
Struct Pair
    int Left;
}
```

正确示例：

```kinal
Struct Pair
{
    int Left;
}
```

原因：结构体字段必须写在花括号内。

修复方式：在结构体名后补上 `{`。

---

## E-SYN-00043 — Expected '}'

- 级别：错误
- 默认详情：Missing '}'
- 说明：当前位置缺少右花括号。

触发形态（依赖上下文）：

```kinal
If (true)
{
    Return 1;
```

正确示例：

```kinal
If (true)
{
    Return 1;
}
```

原因：块体没有正确闭合。

修复方式：在块末尾补上 `}`。

---

## E-SYN-00044 — Expected '}'

- 级别：错误
- 默认详情：Missing '}' in Else expression
- 说明：If 表达式中的某个分支缺少右花括号。

触发形态（依赖上下文）：

```kinal
int value = If (ok) { 1 Else { 0 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：分支块没有闭合。

修复方式：为该分支补上 `}`。

---

## E-SYN-00045 — Expected '}'

- 级别：错误
- 默认详情：Missing '}' in If expression
- 说明：If 表达式中的某个分支缺少右花括号。

错误示例：

```kinal
int value = If (ok) { 1 Else { 0 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：分支块没有闭合。

修复方式：为该分支补上 `}`。

---

## E-SYN-00046 — Expected '}'

- 级别：错误
- 默认详情：Missing '}' in array literal
- 说明：数组字面量缺少右花括号。

错误示例：

```kinal
int[] values = { 1, 2;
```

正确示例：

```kinal
int[] values = { 1, 2 };
```

原因：数组字面量必须用成对花括号包裹。

修复方式：在数组字面量末尾补上 `}`。

---

## E-SYN-00047 — Expected '}'

- 级别：错误
- 默认详情：Missing '}' in enum
- 说明：枚举体缺少右花括号。

错误示例：

```kinal
Enum State
{
    Ready,
    Done
```

正确示例：

```kinal
Enum State
{
    Ready,
    Done
}
```

原因：枚举体没有闭合。

修复方式：在枚举末尾补上 `}`。

---

## E-SYN-00048 — Unexpected End Of File

- 级别：错误
- 默认详情：Unexpected end of file while parsing expression
- 说明：表达式尚未结束时文件就提前结束了。

触发形态（依赖上下文）：

```kinal
int value = (1 +
```

正确示例：

```kinal
int value = (1 + 2);
```

原因：解析器还在等待表达式的剩余部分。

修复方式：补齐缺失的操作数、分隔符或闭合符号。

---

## E-SYN-00049 — Unexpected End Of File

- 级别：错误
- 默认详情：Unexpected end of file while parsing variable declaration
- 说明：变量声明尚未写完整时文件结束。

触发形态（依赖上下文）：

```kinal
int value =
```

正确示例：

```kinal
int value = 1;
```

原因：声明缺少初始化器、分号或后续结构。

修复方式：把变量声明补写完整。

---

## E-SYN-00050 — Unterminated String Literal

- 级别：错误
- 默认详情：String literal is missing a closing quote
- 说明：字符串字面量缺少结束引号。

错误示例：

```kinal
string text = "hello;
```

正确示例：

```kinal
string text = "hello";
```

原因：词法分析阶段没有找到字符串的闭合引号。

修复方式：补上结束引号，必要时检查转义。

---

## E-SYN-00051 — Expected Block

- 级别：错误
- 默认详情：Expected 'Block' keyword
- 说明：这里应该写 `Block` 关键字。

触发形态（依赖上下文）：

```kinal
Demo</
    Record A;
/>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：当前语法位置要求显式开始一个 Block 声明。

修复方式：补上 `Block`。

---

## E-SYN-00052 — Expected Catch

- 级别：错误
- 默认详情：Missing 'Catch' after Try block
- 说明：`Try` 后必须跟至少一个 `Catch`。

错误示例：

```kinal
Try
{
    Throw "boom";
}
```

正确示例：

```kinal
Try
{
    Throw "boom";
}
Catch (string msg)
{
}
```

原因：异常处理结构必须给出捕获路径。

修复方式：在 `Try` 后补上合法的 `Catch`。

---

## E-SYN-00053 — Expected Class

- 级别：错误
- 默认详情：Expected 'Class' keyword
- 说明：这里应该是类声明。

触发形态（依赖上下文）：

```kinal
Public User
{
}
```

正确示例：

```kinal
Public Class User
{
}
```

原因：解析器正在等待一个类声明起始关键字。

修复方式：补上 `Class`。

---

## E-SYN-00054 — Expected Constructor

- 级别：错误
- 默认详情：Expected 'Constructor' keyword
- 说明：这里应该写 `Constructor`。

触发形态（依赖上下文）：

```kinal
Public Build(int value)
{
}
```

正确示例：

```kinal
Class User
{
    Public Constructor(int value) {}
}
```

原因：解析器此时期待的是构造函数关键字形式。

修复方式：改成 `Constructor(...)`。

---

## E-SYN-00055 — Expected Else

- 级别：错误
- 默认详情：If expression requires Else branch
- 说明：If 表达式必须提供 Else 分支。

错误示例：

```kinal
int value = If (ok) { 1 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：表达式形式的 If 必须在所有路径上产出值。

修复方式：补上 `Else` 分支。

---

## E-SYN-00056 — Expected Enum

- 级别：错误
- 默认详情：Expected 'Enum' keyword
- 说明：这里应该写 `Enum`。

触发形态（依赖上下文）：

```kinal
State
{
    Ready
}
```

正确示例：

```kinal
Enum State
{
    Ready
}
```

原因：解析器正在等待枚举声明。

修复方式：补上 `Enum`。

---

## E-SYN-00057 — Expected For

- 级别：错误
- 默认详情：Expected 'For' keyword
- 说明：这里应该写 `For`。

触发形态（依赖上下文）：

```kinal
(int i = 0; i < 10; i = i + 1)
{
}
```

正确示例：

```kinal
For (int i = 0; i < 10; i = i + 1)
{
}
```

原因：当前位置要求开始一个 `For` 语句。

修复方式：补上 `For`。

---

## E-SYN-00058 — Expected Function

- 级别：错误
- 默认详情：Expected 'Function' keyword
- 说明：这里应该写 `Function`。

触发形态（依赖上下文）：

```kinal
int Add(int a, int b)
{
    Return a + b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}
```

原因：函数声明必须显式以 `Function` 开始。

修复方式：在声明前补上 `Function`。

---

## E-SYN-00059 — Expected Get

- 级别：错误
- 默认详情：Expected 'Get' keyword
- 说明：这里应该写 `Get` 导入。

触发形态（依赖上下文）：

```kinal
IO.Console;
```

正确示例：

```kinal
Get IO.Console;
```

原因：导入语句必须以 `Get` 开头。

修复方式：改成完整的 `Get ...;` 语句。

---

## E-SYN-00060 — Expected Identifier

- 级别：错误
- 默认详情：Expected block name
- 说明：Block 声明缺少名字。

触发形态（依赖上下文）：

```kinal
Block </
    Record A;
/>
```

正确示例：

```kinal
Block Demo</
    Record A;
/>
```

原因：命名 Block 需要显式标识符。

修复方式：在 `Block` 后补上名字。

---

## E-SYN-00061 — Expected Identifier

- 级别：错误
- 默认详情：Expected block variable name
- 说明：Block 变量声明缺少变量名。

触发形态（依赖上下文）：

```kinal
IO.Type.Object.Block = Block</
    Record A;
/>;
```

正确示例：

```kinal
IO.Type.Object.Block flow = Block</
    Record A;
/>;
```

原因：变量声明必须有目标标识符。

修复方式：在类型后补上变量名。

---

## E-SYN-00062 — Expected Identifier

- 级别：错误
- 默认详情：Expected catch variable name
- 说明：Catch 参数缺少变量名。

触发形态（依赖上下文）：

```kinal
Catch (IO.Error)
{
}
```

正确示例：

```kinal
Get IO.Error;

Try
{
    Throw New IO.Error("Example", "message");
}
Catch (IO.Error err)
{
}
```

原因：异常参数需要一个局部名供捕获块引用。

修复方式：在 catch 类型后补上变量名。

---

## E-SYN-00063 — Expected Identifier

- 级别：错误
- 默认详情：Expected class name
- 说明：类声明缺少类名。

错误示例：

```kinal
Class
{
}
```

正确示例：

```kinal
Class User
{
}
```

原因：类型声明必须先给出标识符。

修复方式：在 `Class` 后补上类名。

---

## E-SYN-00064 — Expected Identifier

- 级别：错误
- 默认详情：Expected enum member
- 说明：枚举体中缺少成员名。

错误示例：

```kinal
Enum State
{
    ,
    Done
}
```

正确示例：

```kinal
Enum State
{
    Ready,
    Done
}
```

原因：逗号之间必须是真实成员标识符。

修复方式：补上合法枚举成员名。

---

## E-SYN-00065 — Expected Identifier

- 级别：错误
- 默认详情：Expected enum name
- 说明：枚举声明缺少名称。

错误示例：

```kinal
Enum
{
    Ready
}
```

正确示例：

```kinal
Enum State
{
    Ready
}
```

原因：枚举是具名类型，必须先给名字。

修复方式：在 `Enum` 后补上名字。

---

## E-SYN-00066 — Expected Identifier

- 级别：错误
- 默认详情：Expected field name
- 说明：字段声明缺少字段名。

错误示例：

```kinal
Class Pair
{
    int;
}
```

正确示例：

```kinal
Class Pair
{
    int Left;
}
```

原因：字段声明至少需要类型和字段名。

修复方式：在字段类型后补上名称。

---

## E-SYN-00067 — Expected Identifier

- 级别：错误
- 默认详情：Expected function name
- 说明：函数声明缺少函数名。

错误示例：

```kinal
Function int (int a, int b)
{
    Return a + b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}
```

原因：函数签名里必须有可引用的函数标识符。

修复方式：在返回类型后补上函数名。

---

## E-SYN-00068 — Expected Identifier

- 级别：错误
- 默认详情：Expected generic type parameter name
- 说明：泛型类型参数缺少名字。

错误示例：

```kinal
Function T Identity<>(T value)
{
    Return value;
}
```

正确示例：

```kinal
Function T Identity<T>(T value)
{
    Return value;
}
```

原因：尖括号里的每一项都必须是类型参数名。

修复方式：在尖括号中补上类型参数标识符。

---

## E-SYN-00069 — Expected Identifier

- 级别：错误
- 默认详情：Expected interface name
- 说明：接口声明缺少接口名。

错误示例：

```kinal
Interface
{
    Function int Value();
}
```

正确示例：

```kinal
Interface IValue
{
    Function int Value();
}
```

原因：接口是具名类型。

修复方式：在 `Interface` 后补上接口名。

---

## E-SYN-00070 — Expected Identifier

- 级别：错误
- 默认详情：Expected method name
- 说明：方法声明缺少方法名。

错误示例：

```kinal
Class User
{
    Public Function int (int value)
    {
        Return value;
    }
}
```

正确示例：

```kinal
Class User
{
    Public Function int Value(int value)
    {
        Return value;
    }
}
```

原因：方法签名需要可供调用点引用的名字。

修复方式：在返回类型后补上方法名。

---

## E-SYN-00071 — Expected Identifier

- 级别：错误
- 默认详情：Expected name
- 说明：当前位置缺少标识符。

触发形态（依赖上下文）：

```kinal
int = 1;
```

正确示例：

```kinal
int value = 1;
```

原因：解析器在这里需要一个合法名字来继续构造语法节点。

修复方式：补上变量、类型或成员名。

---

## E-SYN-00072 — Expected Identifier

- 级别：错误
- 默认详情：Expected parameter name
- 说明：形参缺少参数名。

错误示例：

```kinal
Function int Add(int, int b)
{
    Return b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}
```

原因：形参声明需要同时给出类型和名称。

修复方式：在形参类型后补上参数名。

---

## E-SYN-00073 — Expected Identifier

- 级别：错误
- 默认详情：Expected record name
- 说明：`Record` 缺少标签名。

触发形态（依赖上下文）：

```kinal
Record;
```

正确示例：

```kinal
Block Flow
</
    Record Exit;
/>
```

原因：Block 标签必须具名。

修复方式：在 `Record` 后补上标签名。

---

## E-SYN-00074 — Expected Identifier

- 级别：错误
- 默认详情：Expected remote name
- 说明：远程名或重绑定名缺少标识符。

触发形态（依赖上下文）：

```kinal
Get Console By IO.Console.;
```

正确示例：

```kinal
Get Console By IO.Console.PrintLine;
```

原因：限定导入的最后一段必须是有效名称。

修复方式：把缺失的目标名补完整。

---

## E-SYN-00075 — Expected Identifier

- 级别：错误
- 默认详情：Expected specifier
- 说明：结构体属性 `By` 后缺少 specifier 名。

错误示例：

```kinal
Struct Pair By (8)
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair By Align(8)
{
    int Left;
}
```

原因：`By` 后必须跟具体 specifier。

修复方式：补上如 `Align` 这样的合法 specifier 名。

---

## E-SYN-00076 — Expected Identifier

- 级别：错误
- 默认详情：Expected struct name
- 说明：结构体声明缺少名称。

错误示例：

```kinal
Struct
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair
{
    int Left;
}
```

原因：结构体是具名类型。

修复方式：在 `Struct` 后补上类型名。

---

## E-SYN-00077 — Expected Identifier

- 级别：错误
- 默认详情：Expected variable name
- 说明：变量声明缺少变量名。

错误示例：

```kinal
int = 1;
```

正确示例：

```kinal
int value = 1;
```

原因：变量声明里类型后面必须跟标识符。

修复方式：在类型后补上变量名。

---

## E-SYN-00078 — Expected Identifier

- 级别：错误
- 默认详情：Extern binding requires an identifier (C/System)
- 说明：`Extern ... By` 后缺少绑定标识符。

错误示例：

```kinal
Extern Function int puts(string text) By ;
```

正确示例：

```kinal
Extern Function int puts(string text) By C;
```

原因：外部绑定后端必须显式指定。

修复方式：在 `By` 后补上 `C` 或 `System`。

---

## E-SYN-00079 — Expected If

- 级别：错误
- 默认详情：Expected 'If' keyword
- 说明：这里应该写 `If`。

触发形态（依赖上下文）：

```kinal
(ok)
{
    Return 1;
}
```

正确示例：

```kinal
bool ok = true;
If (ok)
{
    Return 1;
}
```

原因：解析器此时期待条件语句关键字。

修复方式：补上 `If`。

---

## E-SYN-00080 — Expected If

- 级别：错误
- 默认详情：Expected 'If' keyword in expression
- 说明：这里期待的是 If 表达式。

触发形态（依赖上下文）：

```kinal
int value = (ok) { 1 } Else { 0 };
```

正确示例：

```kinal
bool ok = true;
int value = If (ok) { 1 } Else { 0 };
```

原因：表达式上下文中，条件表达式必须以 `If` 开始。

修复方式：在表达式起始处补上 `If`。

---

## E-SYN-00081 — Expected Interface

- 级别：错误
- 默认详情：Expected 'Interface' keyword
- 说明：这里应该写 `Interface`。

触发形态（依赖上下文）：

```kinal
IValue
{
    Function int Value();
}
```

正确示例：

```kinal
Interface IValue
{
    Function int Value();
}
```

原因：当前位置正在解析接口声明。

修复方式：补上 `Interface`。

---

## E-SYN-00082 — Expected Jump

- 级别：错误
- 默认详情：Expected 'Jump' keyword
- 说明：这里应该写 `Jump`。

触发形态（依赖上下文）：

```kinal
Record Exit;
Go Exit;
```

正确示例：

```kinal
Block Flow
</
    Record Exit;
    Jump Exit;
/>
```

原因：Block 跳转语义只认识 `Jump`。

修复方式：补上正确关键字。

---

## E-SYN-00083 — Expected Number

- 级别：错误
- 默认详情：Align requires a number
- 说明：`Align(...)` 里必须写数字。

错误示例：

```kinal
Struct Pair By Align(big)
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair By Align(8)
{
    int Left;
}
```

原因：对齐值在语法层面必须是数值字面量。

修复方式：把 `Align(...)` 改成数字。

---

## E-SYN-00084 — Expected Number

- 级别：错误
- 默认详情：Enum value requires a number
- 说明：显式枚举值必须写数字。

错误示例：

```kinal
Enum State
{
    Ready = low
}
```

正确示例：

```kinal
Enum State
{
    Ready = 0
}
```

原因：当前枚举值语法只接受数值字面量。

修复方式：把枚举成员值改成数字。

---

## E-SYN-00085 — Expected Record

- 级别：错误
- 默认详情：Expected 'Record' keyword
- 说明：这里应该写 `Record`。

触发形态（依赖上下文）：

```kinal
Mark A;
```

正确示例：

```kinal
Block Flow
</
    Record A;
/>
```

原因：Block 内的标签声明必须用 `Record`。

修复方式：补上 `Record`。

---

## E-SYN-00086 — Expected Semicolon

- 级别：错误
- 默认详情：Abstract method requires ';'
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Class ParentClass
{
    Public Abstract Function int Value()
}
```

正确示例：

```kinal
Abstract Class ParentClass
{
    Public Abstract Function int Value();
}
```

原因：抽象方法只有签名，没有方法体，因此必须以分号结束。

修复方式：在抽象方法声明末尾补上 `;`。

---

## E-SYN-00087 — Expected Semicolon

- 级别：错误
- 默认详情：Extern function requires ';'
- 说明：当前语句缺少结尾分号。

触发形态（依赖上下文）：

```kinal
Extern Function int puts(string text) By C
```

正确示例：

```kinal
Extern Function int puts(string text) By C;
```

原因：外部函数声明没有方法体，因此需要用分号收尾。

修复方式：在 extern 声明末尾补上 `;`。

---

## E-SYN-00088 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after Get
- 说明：当前语句缺少结尾分号。

触发形态（依赖上下文）：

```kinal
Get IO.Console
```

正确示例：

```kinal
Get IO.Console;
```

原因：导入语句在语法上是完整声明，必须以分号终止。

修复方式：在 `Get` 语句末尾补上 `;`。

---

## E-SYN-00089 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after Jump
- 说明：当前语句缺少结尾分号。

触发形态（依赖上下文）：

```kinal
Jump Exit
```

正确示例：

```kinal
Block Flow
</
    Jump Exit;
    Record Exit;
/>
```

原因：Jump 语句和普通语句一样需要显式结束符。

修复方式：在 `Jump` 语句后补上 `;`。

---

## E-SYN-00090 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after Throw
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Throw "boom"
```

正确示例：

```kinal
Throw "boom";
```

原因：Throw 语句必须显式结束。

修复方式：在 `Throw` 语句后补上 `;`。

---

## E-SYN-00091 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after Unit
- 说明：当前语句缺少结尾分号。

触发形态（依赖上下文）：

```kinal
Unit App.Main
```

正确示例：

```kinal
Unit App.Main;
```

原因：编译单元声明必须以分号收尾。

修复方式：在 `Unit` 声明后补上 `;`。

---

## E-SYN-00092 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after break
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Break
```

正确示例：

```kinal
While (true)
{
    Break;
}
```

原因：`Break` 是完整语句，需要结束符。

修复方式：在 `Break` 后补上 `;`。

---

## E-SYN-00093 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after continue
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Continue
```

正确示例：

```kinal
For (int i = 0; i < 1; i++)
{
    Continue;
}
```

原因：`Continue` 是完整语句，需要结束符。

修复方式：在 `Continue` 后补上 `;`。

---

## E-SYN-00094 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after declaration
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
int value = 1
```

正确示例：

```kinal
int value = 1;
```

原因：声明语句缺少终止分号。

修复方式：在声明末尾补上 `;`。

---

## E-SYN-00095 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after expression
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
PrintLine("hello")
```

正确示例：

```kinal
Get PrintLine By IO.Console.PrintLine;

PrintLine("hello");
```

原因：表达式语句必须用分号结束。

修复方式：在表达式语句后补上 `;`。

---

## E-SYN-00096 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after field
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Class User
{
    int Age
}
```

正确示例：

```kinal
Class User
{
    int Age;
}
```

原因：字段声明缺少分号。

修复方式：在字段末尾补上 `;`。

---

## E-SYN-00097 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after for condition
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
For (i = 0; i < 10 i = i + 1)
{
}
```

正确示例：

```kinal
int i = 0;
For (i = 0; i < 10; i = i + 1)
{
}
```

原因：for 三段之间必须用分号分隔。

修复方式：在条件段后补上 `;`。

---

## E-SYN-00098 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after return
- 说明：当前语句缺少结尾分号。

错误示例：

```kinal
Return 0
```

正确示例：

```kinal
Return 0;
```

原因：Return 语句缺少终止分号。

修复方式：在 `Return` 后补上 `;`。

---

## E-SYN-00099 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' after variable declaration
- 说明：当前语句缺少结尾分号。

触发形态（依赖上下文）：

```kinal
Var value = 1
```

正确示例：

```kinal
Var value = 1;
```

原因：变量声明语句缺少分号。

修复方式：在变量声明末尾补上 `;`。

---

## E-SYN-00100 — Expected Semicolon

- 级别：错误
- 默认详情：Missing ';' in for initializer
- 说明：当前位置的 token 序列不符合当前语法规则。

触发形态（依赖上下文）：

```kinal
// 当前写法无法组成合法语法
???
```

正确示例：

```kinal
// 改成语言文档中已定义的对应语法形式
Function int Main()
{
    Return 0;
}
```

原因：解析器在当前上下文中没有找到能够继续归约的合法语法。

修复方式：优先检查最近的关键字、括号、花括号、尖括号和分号。

---

## E-SYN-00101 — Expected Struct

- 级别：错误
- 默认详情：Expected 'Struct' keyword
- 说明：这里应该写 `Struct`。

触发形态（依赖上下文）：

```kinal
Pair
{
    int Left;
}
```

正确示例：

```kinal
Struct Pair
{
    int Left;
}
```

原因：当前位置正在解析结构体声明。

修复方式：补上 `Struct`。

---

## E-SYN-00102 — Expected Throw

- 级别：错误
- 默认详情：Expected 'Throw' keyword
- 说明：这里应该写 `Throw`。

触发形态（依赖上下文）：

```kinal
Raise "boom";
```

正确示例：

```kinal
Throw "boom";
```

原因：异常抛出语句的关键字是 `Throw`。

修复方式：把关键字改成 `Throw`。

---

## E-SYN-00103 — Expected Try

- 级别：错误
- 默认详情：Expected 'Try' keyword
- 说明：这里应该写 `Try`。

触发形态（依赖上下文）：

```kinal
Test
{
    Throw "boom";
}
Catch (string msg)
{
}
```

正确示例：

```kinal
Try
{
    Throw "boom";
}
Catch (string msg)
{
}
```

原因：异常处理块必须以 `Try` 开始。

修复方式：补上 `Try`。

---

## E-SYN-00104 — Expected While

- 级别：错误
- 默认详情：Expected 'While' keyword
- 说明：这里应该写 `While`。

触发形态（依赖上下文）：

```kinal
(true)
{
    Break;
}
```

正确示例：

```kinal
While (true)
{
    Break;
}
```

原因：当前位置正在解析循环语句。

修复方式：补上 `While`。

---

## E-SYN-00105 — Expected '}'

- 级别：错误
- 默认详情：Unexpected end of file while parsing block
- 说明：文件在块体尚未闭合时就结束了。

错误示例：

```kinal
Static Function int Main()
{
    Return 0;
```

正确示例：

```kinal
Static Function int Main()
{
    Return 0;
}
```

原因：解析器扫描到文件末尾时，仍有未闭合块。

修复方式：检查最近的 `{` / `}`、`</` / `/>` 是否成对。

---

## E-SYN-00106 — Unexpected Top-Level Token

- 级别：错误
- 默认详情：Expected a top-level declaration (Function/Class/Struct/Enum/Interface/variable declaration)
- 说明：文件顶层出现了不属于声明区的 token。

错误示例：

```kinal
42;
```

正确示例：

```kinal
Function int Main()
{
    Return 0;
}
```

原因：顶层只能放声明，不能直接放裸表达式或无关 token。

修复方式：把代码改成合法顶层声明，或移入函数体。

---

## E-SYN-00107 — Invalid Global Modifier

- 级别：错误
- 默认详情：Top-level global variables cannot use function modifiers like Static/Extern/Delegate/Safe/Trusted/Unsafe/Async
- 说明：顶层全局变量不能带函数修饰符。

触发形态（依赖上下文）：

```kinal
Static int counter = 0;
```

正确示例：

```kinal
int counter = 0;
```

原因：`Static`、`Extern`、`Safe` 等修饰符属于函数语义，不适用于顶层变量。

修复方式：移除这些修饰符。

## E-SYN-00108 — Statement Too Deep

- 级别：错误
- 默认详情：Statement nesting exceeds parser recursion limit
- 触发：语句递归嵌套超过解析器保护上限，例如生成器不断生成嵌套 If／Block。
- 修复：将深层逻辑拆成函数或顺序语句，检查代码生成器是否意外重复嵌套；增加缩进不会改变限制。

下面展示应采用的分解方式，而不是故意生成上千行递归输入：

```kinal
Function bool Ready(bool enabled)
{
    Return enabled;
}

Static Function int Main()
{
    If (Ready(true))
    {
        Return 0;
    }
    Return 1;
}
```
