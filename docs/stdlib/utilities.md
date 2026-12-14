# IO.Core utilities

Use a matching compiler, standard library, runtime and KinalVM. Import each unit you need, for example `Get IO.Utf8;`.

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

| Function | Behavior |
|---|---|
| `IsValid(text)`, `Count(text)` | Validate UTF-8 and count Unicode scalar values. Null or malformed text yields false and -1 respectively. A grapheme can contain multiple scalars. |
| `Encode(codePoint)`, `Decode(text, offset = 0)` | Encode one scalar or decode at a byte offset. Decode returns -1 on failure. |
| `IsBoundary(text, offset)` | Check a byte position in valid text, including the end. |
| `Next(text, offset)`, `Previous(text, offset)` | Move one scalar from a boundary, stopping at the end or start. An invalid step yields -1. |
| `Utf16Column(text, bytes)`, `Utf8Column(text, units)` | Convert between byte and UTF-16 code unit positions. Clamp to the extent and round down inside a scalar. |
| `ToUtf16(text)`, `FromUtf16(u16[] data)` | Convert between strings and UTF-16 code units. |
| `ToBytes(text)`, `FromBytes(byte[] data)` | Convert between strings and UTF-8 byte arrays without a terminator. |

Strings end at NUL. Invalid scalars, unpaired surrogates, malformed encodings and attempts to encode U+0000 in a string raise `IO.Error`. Keep binary payloads in byte arrays. For repeated byte slices see [IO.Text.View](text.md).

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

- `TryParseInt(text, radix = 10)` returns `<bool,int>`. It accepts an optional sign and ASCII digits for bases 2 through 36, ignoring letter case. Signed 64-bit overflow fails.
- `FormatInt(value, radix = 10)` uses lowercase digits and throws `IO.Error` on invalid bases.
- `TryParseFloat(text)` returns `<bool,float>`. It accepts signed decimal and exponent syntax and rejects nonfinite values. Both parsers consume the whole input without trimming. Failure returns false and zero.

## IO.Random

Use `New IO.Random.Generator(42)` for a reproducible sequence or `IO.Random.Create()` for a system seed. Each generator has independent SplitMix64 state.

- `NextUInt64()` returns a 64-bit pseudo-random value. `NextInt(minimum, maximum)` includes the lower endpoint and excludes the upper endpoint. Empty intervals raise `IO.Error`. `NextFloat()` returns a value in [0, 1).
- `Shuffle(list values)` shuffles in place. For a copy see [IO.Collections](collections.md).
- `IO.Random.SecureBytes(count)` requests random bytes directly from the OS and raises `IO.Error` on failure. `SecureSeed()` reads eight such bytes into an integer. Use `SecureBytes` directly for cryptographic randomness.

## IO.Environment

`Read(name, fallback = null)` preserves empty strings. `Write(name, value)` and `Remove(name)` return bool. Writing null removes a variable. Changes affect the entire process, including the host of an embedded VM.

`TempDirectory()`, `UserDirectory()` and `ExecutablePath()` query the runtime host. The user directory comes from USERPROFILE or HOME and defaults to empty. The standalone VM reports the runner as the executable.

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

- `Run(executable, arguments = {}, timeoutMs = -1, directory = "")` takes an argument array and returns `Stdout`, `Stderr`, `ExitCode` and `TimedOut`. Launch failure raises `IO.Error`. A nonzero exit still returns a result. An empty directory inherits the current one.
- `Start(executable, arguments = {}, directory = "")` returns a `Child`. Read output and exit code after a successful `Wait(timeoutMs = -1)`. Zero polls and -1 waits indefinitely. A timed-out Wait returns false and leaves the process running. Run terminates and waits on timeout.
- `Terminate()` stops and waits for the direct child. Always call `Close()` after use. It also terminates a running child. Descendants are outside this lifetime.
- Standard input is empty. Captures use temporary files and are read as NUL-terminated text on completion. Allow for disk and memory usage. See [IO.File](filesystem.md) for streams and atomic writes.
