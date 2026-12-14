# IO.Core 实用工具

这些单元由 IO.Core 提供。使用同一次构建的编译器、标准库、运行时和 KinalVM。导入实际使用的单元，例如 `Get IO.Utf8;`。

## IO.Utf8

```kinal
Get IO.Utf8;
Get IO.Console;

Static Function int Main()
{
    string text = "a雪😀z";
    IO.Console.PrintLine(IO.Utf8.Count(text));          // 4
    IO.Console.PrintLine(IO.Utf8.Utf16Column(text,8));  // 4
    IO.Console.PrintLine(IO.Utf8.Utf8Column(text,3));   // 4
    byte[] bytes = IO.Utf8.ToBytes(text);
    Return IO.Utf8.FromBytes(bytes) == text ? 0 : 1;
}
```

| 函数 | 行为 |
|---|---|
| `IsValid(text)`、`Count(text)` | 校验 UTF-8，统计 Unicode 标量。null 或非法编码返回 false 和 -1。组合字符可能占多个标量。 |
| `Encode(codePoint)`、`Decode(text, offset = 0)` | 编码单个标量，按字节偏移解码一个标量。解码失败返回 -1。 |
| `IsBoundary(text, offset)` | 在有效文本中判断字节位置是否位于字符边界，含末尾。 |
| `Next(text, offset)`、`Previous(text, offset)` | 从边界向前或向后走一个标量，停在末尾或开头。无效步进返回 -1。 |
| `Utf16Column(text, bytes)`、`Utf8Column(text, units)` | 在 UTF-8 字节和 UTF-16 码元之间换算列。落在字符内部时向下取整，越界时截到端点。 |
| `ToUtf16(text)`、`FromUtf16(u16[] data)` | 与 UTF-16 码元数组互转。 |
| `ToBytes(text)`、`FromBytes(byte[] data)` | 与 UTF-8 字节数组互转，数组不含终止符。 |

Kinal 字符串由 NUL 终止。编码非法标量、未配对代理项、非法 UTF-8 或向文本写入 U+0000 会抛出 `IO.Error`。二进制数据请始终保留在字节数组中。连续提取定长字段可用 [IO.Text.View](text.md)。

## IO.Convert

```kinal
Get IO.Convert;

Static Function int Main()
{
    <bool,int> port = IO.Convert.TryParseInt("1f90",16);
    If (!port[0]) Return 1;
    Return port[1] == 8080 ? 0 : 2;
}
```

- `TryParseInt(text, radix = 10)` 返回 `<bool,int>`。接受正负号和 2 到 36 进制的 ASCII 数字，字母大小写均可。超出有符号 64 位范围时失败。
- `FormatInt(value, radix = 10)` 返回小写数字文本，非法进制抛出 `IO.Error`。
- `TryParseFloat(text)` 返回 `<bool,float>`。接受十进制小数、可选符号和指数，拒绝非有限值。两种解析均要求完整输入，不自动去空白。失败时第一项为 false，第二项为零。

## IO.Random

用 `New IO.Random.Generator(42)` 固定种子，或用 `IO.Random.Create()` 从系统获取种子。每个实例维护独立的 SplitMix64 状态。

- `NextUInt64()` 生成 64 位伪随机数。`NextInt(minimum, maximum)` 左闭右开，空区间抛出 `IO.Error`。`NextFloat()` 在 [0, 1) 内取值。
- `Shuffle(list values)` 原地打乱列表。复制列表见 [IO.Collections](collections.md)。
- `IO.Random.SecureBytes(count)` 直接向系统请求随机字节，失败抛出 `IO.Error`。`SecureSeed()` 读取八个字节作为整数种子。需要密码学随机性时直接使用 `SecureBytes`。

## IO.Environment

`Read(name, fallback = null)` 读取当前进程环境，保留空字符串。`Write(name, value)` 和 `Remove(name)` 返回 bool。写入 null 等同于删除。环境属于整个进程，嵌入式 VM 会修改宿主环境。

`TempDirectory()`、`UserDirectory()`、`ExecutablePath()` 返回运行主机上的路径。用户目录取自 USERPROFILE 或 HOME，缺失时返回空串。用独立 VM 运行时，可执行文件是运行器。

## IO.Process

```kinal
Get IO.Process;
Get IO.Console;

Static Function int Main(string[] paths)
{
    If (paths.Length() != 1) Return 2;
    string[] args = {"--version"};
    IO.Process.Result result = IO.Process.Run(paths[0], args, 5000);
    IO.Console.Print(result.Stdout);
    Return result.TimedOut ? 1 : result.ExitCode;
}
```

- `Run(executable, arguments = {}, timeoutMs = -1, directory = "")` 按参数数组启动，分别捕获文本 `Stdout`、`Stderr`，并返回 `ExitCode` 和 `TimedOut`。启动失败抛出 `IO.Error`，子进程正常返回非零退出码时仍返回结果。空目录沿用当前目录。
- `Start(executable, arguments = {}, directory = "")` 返回 `Child`。先调用 `Wait(timeoutMs = -1)`，成功后读取输出和退出码。0 立即查询，-1 无限等待。单独的 Wait 超时返回 false 并保留进程。Run 超时会终止子进程并等待退出。
- `Terminate()` 终止并等待直接子进程。使用完毕调用 `Close()`，仍在运行的子进程会被终止。不会递归管理后代进程。
- 标准输入为空。输出暂存在临时文件，完成后按 NUL 终止文本读取，需预留磁盘及内存。文件流与原子写入见 [IO.File](filesystem.md)。
