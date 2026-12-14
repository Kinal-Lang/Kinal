# Argument Diagnostics

See [Functions](../../language/functions.md) for binding rules. The examples below assume `int[] ids = {1, 2};` and these declarations.

```kinal
Function int Add(int left, int right = 0) { Return left + right; }

[Variadic]
Function int Count(int start = 0, int[] values) { Return start + values.Length(); }
```

## Diagnostic Code Index

| Code | Title | Default Detail |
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

`Add()` omits the required `left` argument. Use `Add(1)`. Check for extra arguments as well. A variadic tail may be empty, but all required fixed parameters must have values.

## E-ARG-00002 — Invalid Named Argument

Change `Add(left = 1, 2)` to `Add(left = 1, right = 2)` or `Add(1, 2)`. After a named argument, an ordinary positional argument is invalid. A variadic call may still use `Expand`.

## E-ARG-00003 — Invalid Named Argument

Calls through a function value use positions. For a value `fn` holding `Add`, write `fn(1, 2)`. To use names, call `Add(left = 1, right = 2)` directly.

## E-ARG-00004 — Invalid Named Argument

This template is retained for older compilers. Current constructors accept names declared in their signature. Given `Public Constructor(int left, int right)`, `New Pair(right = 2, left = 1)` is valid. On older toolchains use `New Pair(1, 2)`.

## E-ARG-00005 — Duplicate Named Argument

`Add(left = 1, left = 2)` binds `left` twice. Use `Add(left = 1, right = 2)`. Check for an earlier positional binding too.

## E-ARG-00006 — Invalid Expand

`Add(Expand ids)` cannot fill fixed slots. Pass `Add(ids[0], ids[1])` or use a variadic target such as `Count(Expand ids)`.

## E-ARG-00007 — Invalid Expand

`Expand` needs an array expression. For `int n`, replace `Count(0, Expand n)` with `Count(0, n)`.

## E-ARG-00008 — Invalid Expand

The final parameter of `Count` collects integers. Expand `int[]` or `int[2]` here. Convert elements of a different type explicitly before the call.

## E-ARG-00009 — Invalid Variadic

Declare the final parameter as `int[] values`. A bound such as `int[2]` cannot represent all argument counts. A fixed-length source may still be expanded.

## E-ARG-00010 — Invalid Variadic

Remove the initializer from the variadic parameter. `Count()` already receives an empty `values` array. The fixed parameter `start` can keep its default.

## E-ARG-00011 — Invalid Named Argument

Use `Count(start = 1, Expand ids)`. Binding `values = ids` by name is invalid. To pass the array itself by name, use an ordinary array parameter.

## E-ARG-00012 — Invalid Expand

`Expand` needs storage for a combined array in a hosted environment. In [freestanding code](../freestanding.md), accept a regular array and pass `ids` directly.

## E-ARG-00013 — Invalid Named Argument

`Count(Expand ids, start = 1)` places a name in the variadic part. Move it before the first expansion, as in `Count(start = 1, Expand ids)`.
