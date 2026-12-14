# 可空性诊断

严格检查选项 `--strict-null` 见[可空引用](../../language/variables.md)。`?.` 和 `??` 的用法见[运算符](../../language/operators.md)。

## 错误码目录

| 错误码 | 标题 | 默认详情 |
|------|------|----------|
| `E-NUL-00001` | Invalid Nullable Type | Only references can be nullable |
| `E-NUL-00002` | Possible Null | A non-null reference is required |
| `E-NUL-00003` | Uninitialized Reference | A reference must be initialized before use |
| `E-NUL-00004` | Invalid Null Access | Null-safe access requires a reference |

## E-NUL-00001 — Invalid Nullable Type

`int?` 无效。必填整数使用 `int`。`?` 用于 `string?`、`User?` 等引用类型。

## E-NUL-00002 — Possible Null

可能为空的引用被用在需要非空值的位置。先判空或给出备用值。例如，若 `input` 为 `string?`，可写 `string name = input ?? "guest";`。

## E-NUL-00003 — Uninitialized Reference

`User user;` 后直接读取 `user.Id` 时引用尚未初始化。确保每条能到达读取点的路径都已赋值。

## E-NUL-00004 — Invalid Null Access

`?.` 和 `??` 作用于引用。若 `user` 是 `User?` 且 `Age` 是 `int`，可以写 `user?.Age ?? 0` 为标量结果提供备用值。
