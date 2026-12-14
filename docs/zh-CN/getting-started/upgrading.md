# 从 Kinal 1.0 升级到 1.1

安装适合当前主机的完整 SDK。以下命令应分别显示编译器 1.1.0 和 KinalVM 0.10.0。保留同一发行包中的 `stdpkg`、`llvm`、`bridge`、`runtime` 和 `linker` 目录。

```sh
kinal --version
kinalvm --version
kinal build --project kinal.knproj --emit check
```

在项目根目录执行最后一条命令，逐个检查要发布的配置。如果项目自带标准库或 VM，也要更新对应副本。项目中的包目录可能会优先于 SDK 的新版本。

## 检查源码

| 遇到的情况 | 迁移方法 |
| --- | --- |
| 成员与可见全局变量重名 | 成员写成 `This.Count`，全局变量用所属 Unit 名限定。局部变量和形参仍然优先。 |
| 整数转换可能丢失数值 | 缩小位宽前先检查范围。确实需要截断时显式转换。条件表达式的两个分支应使用一致的类型，例如 `u32 flag = enabled ? [u32](1) : [u32](0);`。 |
| 数组长度不匹配 | 检查两侧的长度声明。需要接收不同长度的参数或字段可用 `int[]`。运行时长度用 `New int[count]` 分配。 |
| 字符串字面量含 NUL 转义 | 二进制数据用字节数组。单个空字符用 `'\0'`。若要保留反斜杠和数字 0，使用 `[r]"\0"`。 |
| 调用时单独传入 `default` | 省略该参数，必要时使用命名实参。`default(int)` 显式传入零，即使声明的默认值不是零。 |
| 参数求值产生副作用 | 先求值接收者，再按书写顺序求值显式实参，最后按声明顺序求省略参数的默认值。依赖执行顺序时，可将操作拆成单独的语句。 |
| 读取未初始化的字符串 | 需要空串时显式初始化为 `""`。兼容模式下初值为 `null`。可单独试用 `--strict-null`，用 `?` 标记允许为空的引用。 |

从 `any` 取值时，类型不匹配或字典缺少键都可能抛出异常。可先用 `Is` 检查类型。原有的 `list`、`dict` 和 `set` 仍可使用，项目可以逐个接口迁移到[类型化集合](../stdlib/collections.md)。

## 数组与可变参数

```kinal
Unit Upgrade;
Get IO.Console;

[Variadic]
Function int Count<T>(T[] items) { Return items.Length(); }

Static Function int Main()
{
    int[] pair = {2, 3};
    IO.Console.PrintLine(Count(pair), Count(Expand pair));
    Return 0;
}
```

第一次调用传入一个数组，第二次调用展开成两个整数。详细规则见[函数与参数绑定](../language/functions.md)。

## 重新构建与验证

1. 先用原有构建选项运行测试，再逐项开启[原生优化](../cli/compiler.md)。使用 PGO 前重新采集性能数据。
2. 用配套 SDK 重新构建字节码和独立应用。KNC2 仍为第 4 版，新程序可以用 `LoadChars`（141）和 `ConcatRange`（142），旧解释器可能无法识别。
3. 内嵌 VM 的程序应同时更新 `IO.Kinal.VM` 和 `IO.Kinal.VM.Executor`。在 Native 与 KNC 间迁移代码前，请核对[后端支持表](../advanced/backend-support.md)。
