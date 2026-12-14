# Upgrading from Kinal 1.0 to 1.1

Install the entire SDK for your host and check the two commands below. The compiler should report 1.1.0 and KinalVM should report 0.10.0. Keep the matching `stdpkg`, `llvm`, `bridge`, `runtime` and `linker` directories beside the tools.

```sh
kinal --version
kinalvm --version
kinal build --project kinal.knproj --emit check
```

Run the last command from your project directory. Check each profile you distribute. If you vendor standard packages or the VM, refresh those copies too. A private package root can hide a newer SDK package.

## Source changes to review

| When the compiler reports or encounters | What to do |
| --- | --- |
| A member and a visible global share a name | Choose `This.Count` for the member or qualify the global with its Unit name. Locals and parameters take precedence. |
| A conversion could lose an integer value | Check the range before narrowing. Convert explicitly when truncation is intentional. For a conditional expression, type the branches consistently, as in `u32 flag = enabled ? [u32](1) : [u32](0);`. |
| Arrays have incompatible lengths | Match the declared bounds. Use `int[]` for a parameter or field that should accept different lengths. `New int[count]` allocates a runtime-sized array. |
| A text literal contains a NUL escape | Use a byte array for binary data, `'\0'` for a single character, or `[r]"\0"` for the two literal characters. |
| A call supplies a bare `default` | Omit that argument or name the arguments you supply. `default(int)` passes zero, even when the declared initializer is different. |
| A call has side effects in arguments | The receiver runs first, then explicit arguments in source order, then omitted defaults in declaration order. Move order-sensitive work into separate statements. |
| An uninitialized string is read | Initialize it to `""` when an empty value is required. Compatibility mode uses `null`. Try `--strict-null` separately and mark optional references with `?`. |

When unboxing `any`, a type mismatch or missing dictionary key can throw. Use `Is` to check a value before extracting it. The existing `list`, `dict` and `set` remain available. You can migrate one API at a time to [typed collections](../stdlib/collections.md).

## Arrays and variadic parameters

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

The first call passes one array. The second passes two integers. See [functions and argument binding](../language/functions.md) for the rules.

## Rebuild and verify

1. Run your existing tests with the default build settings. Enable [Native optimizations](../cli/compiler.md) one at a time and collect new profiles before using PGO.
2. Rebuild bytecode and standalone applications with the matching SDK. KNC2 stays at revision 4, but new images can use `LoadChars` (141) and `ConcatRange` (142). Older interpreters can reject these instructions.
3. If your application embeds the VM, update `IO.Kinal.VM` and `IO.Kinal.VM.Executor` together. Check the [backend support table](../advanced/backend-support.md) before moving code between Native and KNC.
