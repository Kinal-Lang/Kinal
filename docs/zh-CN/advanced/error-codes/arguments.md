# 参数相关诊断

参数绑定规则见[函数](../../language/functions.md)。下列示例使用 `int[] ids = {1, 2};` 和以下声明。

```kinal
Function int Add(int left, int right = 0) { Return left + right; }

[Variadic]
Function int Count(int start = 0, int[] values) { Return start + values.Length(); }
```

## 错误码目录

| 错误码 | 标题 | 默认详情 |
|------|------|----------|
| `E-ARG-00001` | Argument Count | Wrong number of arguments |
| `E-ARG-00002` | Invalid Named Argument | Positional argument cannot follow named argument |
| `E-ARG-00003` | Invalid Named Argument | Named arguments are not supported for this callable |
| `E-ARG-00004` | Invalid Named Argument | Named arguments are not supported for constructors |
| `E-ARG-00005` | Duplicate Named Argument | Duplicate named argument |
| `E-ARG-00006` | Invalid Expand | Expand is only valid in the variadic tail of a call |
| `E-ARG-00007` | Invalid Expand | Expected an array after Expand |
| `E-ARG-00008` | Invalid Expand | Array element type does not match the variadic parameter |
| `E-ARG-00009` | Invalid Variadic | Use an unsized array for the final variadic parameter |
| `E-ARG-00010` | Invalid Variadic | The variadic parameter cannot have a default value |
| `E-ARG-00011` | Invalid Named Argument | Only fixed parameters can be named in a variadic call |
| `E-ARG-00012` | Invalid Expand | Expand needs hosted array storage |
| `E-ARG-00013` | Invalid Named Argument | Place named parameters before Expand |

## E-ARG-00001 — Argument Count

`Add()` 缺少必填的 `left`，可改为 `Add(1)`。同时检查实参是否过多。可变部分可以为空，必填的固定参数仍需传值。

## E-ARG-00002 — Invalid Named Argument

将 `Add(left = 1, 2)` 改为 `Add(left = 1, right = 2)` 或 `Add(1, 2)`。命名实参之后不能传普通位置实参，可变参数调用仍能使用 `Expand`。

## E-ARG-00003 — Invalid Named Argument

通过函数值调用时按位置传参。若 `fn` 保存 `Add`，应写 `fn(1, 2)`。需要按名称传参时可直接调用 `Add(left = 1, right = 2)`。

## E-ARG-00004 — Invalid Named Argument

此模板保留用于旧版编译器。当前构造函数支持按声明中的形参名调用。若声明为 `Public Constructor(int left, int right)`，可以写 `New Pair(right = 2, left = 1)`。旧工具链可改用 `New Pair(1, 2)`。

## E-ARG-00005 — Duplicate Named Argument

`Add(left = 1, left = 2)` 重复绑定了 `left`。改为 `Add(left = 1, right = 2)`，同时检查之前的位置实参是否已占用同一形参。

## E-ARG-00006 — Invalid Expand

`Add(Expand ids)` 不能展开填充固定形参。改用 `Add(ids[0], ids[1])`，或选择支持可变参数的目标，如 `Count(Expand ids)`。

## E-ARG-00007 — Invalid Expand

`Expand` 后需要数组表达式。若 `n` 是 `int`，将 `Count(0, Expand n)` 改为 `Count(0, n)`。

## E-ARG-00008 — Invalid Expand

`Count` 的末尾形参收集整数。可以展开 `int[]` 或 `int[2]`。其他类型的元素需要先显式转换。

## E-ARG-00009 — Invalid Variadic

末尾形参应写成 `int[] values`。`int[2]` 这样的固定长度无法表示任意数量的实参。调用处仍可以展开定长数组。

## E-ARG-00010 — Invalid Variadic

去掉可变形参的默认值。调用 `Count()` 时，`values` 已经是空数组。固定形参 `start` 可以保留默认值。

## E-ARG-00011 — Invalid Named Argument

可以写 `Count(start = 1, Expand ids)`。可变形参不能写成 `values = ids`。若要按名称传入整个数组，使用普通数组形参。

## E-ARG-00012 — Invalid Expand

`Expand` 依赖 Hosted 环境为合并的数组提供存储。[裸机代码](../freestanding.md)可以用普通数组形参直接接收 `ids`。

## E-ARG-00013 — Invalid Named Argument

`Count(Expand ids, start = 1)` 在可变部分使用了命名实参。将它移到第一次展开之前，写成 `Count(start = 1, Expand ids)`。
