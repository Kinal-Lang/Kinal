# Functions

Functions declare a result type, name, parameters and body. Examples below are independent unless identified as fragments; a file has one program entry point.

## Declarations and Entry Points

```kinal
Function int Add(int left, int right)
{
    Return left + right;
}
```

Use `void` for no result and `Return;` for an early void return. A non-void function needs a return value on every required path; returning a value from void is invalid. Ordinary top-level functions and `Static Function` utilities are supported. Within a class, Static distinguishes class methods from instance methods.

Choose one hosted entry signature, not both in the same file:

```kinal
Static Function int Main()
{
    Return 0;
}
```

Alternatively use `Static Function int Main(string[] args)`. `kinal run file.kn -- first second` forwards program arguments. Freestanding normally uses `KMain` or an explicit entry symbol. See [Compiler CLI](../cli/compiler.md).

## Defaults and Named Arguments

```kinal
Unit Docs.Arguments;
Get IO.Console;

Function int Add(int left = 1, int right = 2)
{
    Return left + right;
}

Static Function int Main()
{
    IO.Console.PrintLine(Add());                       // 3
    IO.Console.PrintLine(Add(10));                       // 12
    IO.Console.PrintLine(Add(right = 5, left = 10));    // 15
    IO.Console.PrintLine(Add(right = 5));               // 6
    IO.Console.PrintLine(Add(default(int), 5));         // 5
    Return 0;
}
```

Among fixed parameters, required parameters precede optional ones. Omitting a parameter uses its declared initializer. `default(int)` explicitly passes zero. The legacy spelling `Add(10, default)` still selects the initializer and produces warning `W-SYN-00003`. Use `Add(10)` instead.

Functions, instance and static methods, generic calls and constructors accept declared parameter names. For example, `This.Scale(factor = 3)` and `New Window(height = 480, width = 640)` work when those names occur in the declaration. Unknown names, duplicate bindings and missing required arguments are errors. Calls through function values use positions.

The receiver runs first. Each explicit argument runs once, from left to right as written. Omitted defaults then run in declaration order. If `Next()` returns 1 and then 2, `Pair(b = Next(), a = Next())` binds `b` to 1 and `a` to 2 regardless of parameter order. When migrating code that relied on the old evaluation order, put side effects in separate statements.

Function arguments have ordinary value/reference semantics. Passing two scalar parameters to a `Swap<T>(T a, T b)` function only swaps its local copies. To change caller state, use an intentional mutable reference, return updated values (for example a Package), or use a supported low-level pointer API. See [Memory and Lifetimes](../advanced/memory-management.md).

## Variadic arguments and Expand

Mark a function, instance method, static method or constructor with `[Variadic]`. Its final parameter must be an unsized array such as `int[]`, `T[]` or `any[]`, with no default. The compiler collects zero or more arguments in this array. Write `Expand pair` to pass the elements of `pair` individually.

```kinal
Unit Docs.Expansion;
Get IO.Console;

[Variadic]
Function int Count<T>(T[] items) { Return items.Length(); }

[Variadic]
Function void Log(string level = "info", any[] values)
{
    IO.Console.PrintLine(level, Expand values);
}

Static Function int Main()
{
    int[] pair = {2, 3};
    IO.Console.PrintLine(Count(pair), Count(Expand pair), Count<int>());
    Log(Expand pair);
    Log(level = "debug", Expand pair);
    Log("trace", 1, Expand pair, 4, Expand pair);
    Return 0;
}
```

```text
1 2 0
info 2 3
debug 2 3
trace 1 2 3 4 2 3
```

`Count(pair)` passes one array and infers `T` as `int[]`. `Count(Expand pair)` passes two integers and infers `int`. Without any arguments, supply `T` explicitly. `Log` uses `Expand` again to forward its values to [PrintLine](../stdlib/console.md).

- **Binding.** Supply required fixed parameters first. Optional fixed parameters may be omitted or passed by name. `Expand` starts the variadic part even if optional slots remain. Only fixed parameters can be named, and all names must precede the first `Expand`. An ordinary positional argument cannot follow a named one.
- **Elements.** Mix individual values and multiple expansions in the variadic part. Each expansion reads one level of a fixed-length or unsized array. An empty array contributes no elements. The literal `Expand {}` takes its type from the destination. Element types must match the destination. An `any[]` tail boxes typed elements as needed. Expanding `any[]` into `int[]` requires explicit conversion of the elements first.
- **Evaluation.** The receiver runs first. Explicit arguments, including expressions such as `Expand Make()`, run once each from left to right. The compiler then copies the elements into a fresh outer array in argument order, before running omitted defaults in declaration order. Assigning to `items[0]` leaves the source slot unchanged. Referenced objects remain shared.
- **Syntax and limits.** `Expand` is contextual at the start of an argument. `Expand(pair)` calls a function named `Expand`. Kinal has no `...` spelling. Use expansion with directly resolved hosted Kinal calls. It cannot supply fixed parameters, call through a function value, or implement [C varargs](ffi.md).

See [argument diagnostics](../advanced/error-codes/arguments.md) for common mistakes.

## Generics and Recursion

```kinal
Function T Identity<T>(T value)
{
    Return value;
}

Function int Fibonacci(int n)
{
    If (n <= 1) { Return n; }
    Return Fibonacci(n - 1) + Fibonacci(n - 2);
}
```

Use `Identity<int>(42)` or infer the type with `Identity(42)`. The instantiated body must be valid for those types and the output backend. Recursion uses runtime stack/storage; no unlimited recursion or tail-call guarantee is implied. See [Generics](generics.md).

## Typed function values

```kinal
Function int Apply(Function<int(int)> op, int value)
{
    Return op(value);
}

Function Function<int(int)> Offset(int n)
{
    Return Function int(int x) { Return x + n; };
}
```

`Apply(Offset(3), 4)` returns 7. The type `Function<R(P1,P2)>` specifies the result and parameter types. Use `Function<void()>` for an action with no parameters. A function reference or capturing lambda must match the full signature and be callable from safe code. Async functions, Unsafe functions and delegate slots cannot supply that contract.

Native calls pass the environment and declared arguments directly. KNC calls use VM registers. A typed value can be passed to `Object.Function` for dynamic use. A dynamic value carries no static signature guarantee, so the reverse conversion is rejected.

## Anonymous Functions and Closures

```kinal
Unit Docs.Callables;
Get IO.Console;

Function IO.Type.Object.Function MakeCounter(int start)
{
    int count = start;
    Return Function int()
    {
        count++;
        Return count;
    };
}

Static Function int Main()
{
    Var add = Function int(int left, int right)
    {
        Return left + right;
    };
    IO.Console.PrintLine(add(3, 4)); // 7

    IO.Type.Object.Function counter = MakeCounter(10);
    IO.Console.PrintLine(counter()); // 11
    IO.Console.PrintLine(counter()); // 12
    Return 0;
}
```

Function literals use `Function ResultType(parameters) { ... }`. Captured variables share their declaration's managed storage, so an escaping callable can retain and update its state after the creator returns. Copying a callable reference shares that state. Block objects have different control-flow operations; see [Blocks](blocks.md).

A function reference can also be stored in `IO.Type.Object.Function`, for example `IO.Console.PrintLine`, after importing `IO.Console`. A callable is a managed Kinal object, not automatically an arbitrary C function pointer. Unsafe representation casts do not replace the C delegate adapter ABI.

## Explicit Overloads

Every overload participant needs both attributes and a distinct parameter-type signature:

```kinal
[Overload]
[SymbolName("DescribeInt")]
Static Function string Describe(int value) { Return "int"; }

[Overload]
[SymbolName("DescribeText")]
Static Function string Describe(string value) { Return "string"; }
```

Calls use `Describe(...)`. `SymbolName` identifies the compiled symbol. Return type alone cannot distinguish overloads. Methods use the same attributes. Constructors use their parameter signatures directly.

Compare applicable candidates separately for each explicit argument, in order of preference.

1. Exact concrete match.
2. Exact match after generic inference.
3. Base class or interface conversion.
4. Lossless numeric conversion, including a fitting integer literal.
5. Boxing into `any`.
6. Checked implicit extraction from `any`.

A candidate wins if it is at least as good on every argument and better on one. When conversions tie, prefer a fixed signature over a variadic one, then a non-generic declaration over a generic one. A better conversion still wins, so a variadic `int[]` overload beats a fixed `any` overload for `1`. If different arguments favor different candidates, the call is ambiguous. Lossy implicit conversions cannot win. Explicit type arguments restrict selection to generic declarations of the requested arity.

Splitting a unit across files keeps its top-level functions in one namespace. An ordinary function can be defined once in that unit. Each overload needs a distinct parameter-type list and a compiled name that is free in the unit. For example, `Box` and `Models.Box` denote the same parameter type inside `Unit Models`. A separate unit can define its own function of the same name.

## Multiple Results

```kinal
Unit Docs.Results;
Get IO.Console;

Function <int, string> Status()
{
    Return <200, "OK">;
}

Static Function int Main()
{
    Object.Package status<code, message> = Status();
    IO.Console.PrintLine(status.code);
    IO.Console.PrintLine(status.message);
    Return 0;
}
```

Package aliases belong to the declaration, not the type. Use constant indexes or declared aliases; Package v1 has no destructuring. See [Types](types.md#packages).

## Safety, Async, Extern and Delegate

| Form | Purpose |
|------|---------|
| `Safe Function` | Safe implementation; can call Safe and Trusted functions |
| `Trusted Function` | Audited bridge allowed to call Unsafe operations |
| `Unsafe Function` | Explicitly unsafe implementation, including raw pointer operations |
| `Async Function` | Async task-producing function; declared result is the awaited value type |
| `Extern ... By C` | Foreign symbol bound by the native linker |
| `Delegate ... By C` | Runtime-bindable C ABI callable slot |
| `Delegate ... By Kinal` | Runtime-bindable Kinal callable slot |

Extern and C delegate signatures use explicit C ABI marshalling. Kinal delegates support generic signatures. C delegates require concrete signatures. Delegates cannot be async. `Async` return wrapping and invocation differ from ordinary functions; see [Async](async.md), [Safety](safety.md) and [FFI](ffi.md).

Local declarations inside Block literals are described in [Blocks](blocks.md). Cross-unit functions must be imported and called with a visible qualified name or explicit symbol alias; an ordinary `Get` does not inject every function into bare-name scope.
