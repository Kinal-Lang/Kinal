# Generics

Kinal specializes functions, classes, structs, interfaces, methods and Kinal delegates for concrete type arguments at compile time.

## Generic Functions

Use `<T>` to declare type parameters:

```kinal
Function T Identity<T>(T value)
{
    Return value;
}
```

Supply type arguments explicitly or let the compiler infer them from ordinary function arguments.

```kinal
int i = Identity<int>(42);
string s = Identity("hello");
int nested = Identity<int>(Identity(42));
```

The caller resolves explicit type arguments using its own imports. The
function's declared parameter and return types use the imports where the
function is defined. For example, a library can declare
`Function Model.Box Select<T>(T[] tags, Model.Box[] boxes)` with its own
`Model` alias. A caller that imports the same module as `Data` can pass a
`Data.Box[]` and receive a `Data.Box`. This also works when the library's
functions are split across several files in one unit.

A class method or property accessor can call a generic function directly.
For example, this getter specializes `ReadCount` for `Counter`. The compiler
checks that `Counter.Count` exists and that its type matches the return type.

```kinal
Function int ReadCount<T>(T item) { Return item.Count; }

Class Counter
{
    Public int Count;
    Public Property int Total { Get { Return ReadCount<Counter>(This); } }
}
```

## Multiple Type Parameters

```kinal
Function T First<T>(T a, T b)
{
    Return a;
}

Function void Swap<T>(T a, T b)
{
    T tmp = a;
    a = b;
    b = tmp;
}
```

Multiple type parameters are separated by commas:

```kinal
Function void Pair<A, B>(A first, B second)
{
    IO.Console.PrintLine([string](first));
    IO.Console.PrintLine([string](second));
}

Pair<int, string>(42, "hello");
```

## Generics and Type Safety

Type parameters are concretized at compile time; a separate implementation is generated for each type combination, maintaining type safety:

```kinal
Function bool AreEqual<T>(T a, T b)
{
    Return a == b;
}

AreEqual<int>(1, 1);          // true
AreEqual<string>("a", "b");   // false
AreEqual<bool>(true, false);  // false
```

## Value Semantics and Composition

`Swap<T>(T a, T b)` only swaps its parameter copies; it does not update caller scalar variables. Use a returned Package or an intentional mutable reference when caller state must change. Each instantiated body is checked normally: `AreEqual<int[]>(...)`, for example, is invalid because arrays do not support direct aggregate equality.


## Inference and overloads

For a [variadic function](functions.md) declared as `[Variadic] Function int Count<T>(T[] items)`, each ordinary tail argument contributes its own type to inference. `Expand` contributes the array's element type. Given `int[] xs`, `Count(xs)` infers `T = int[]`, `Count(Expand xs)` and `Count(1, Expand xs)` infer `T = int`, and `Count<int>()` explicitly supplies the missing type.

A typed empty array still supplies its element type. An empty literal supplies no type information. `Count(1, Expand {})` infers `int` from `1`, while `Count<int>(Expand {})` makes the choice explicit.

Functions and methods infer types from the declared signature and supplied arguments. This includes nested `List<T>` and `Dict<K,V>` types, arrays, Packages, `IO.Async.Task<T>` and `Function<U(T)>` callbacks. Names bind arguments before inference. Repeated uses of a type variable must agree. A variable appearing only in the result needs an explicit type argument. Supply the entire list when writing type arguments.

```kinal
Function T First<T>(List<T> items) { Return items[0]; }
Function V Lookup<K,V>(Dict<K,V> table, K key) { Return table[key]; }
```

With `Get IO.Collections;`, `First(numbers)` infers `int` from `List<int>`. Adding `List<T>` to the body of `Keep<T>(T value)` preserves `Keep(42)`. After checking constraints, the compiler specializes the declaration using the defining unit, owner and concrete types. Inferred and explicit calls can share the same instance. See [overload selection](functions.md#explicit-overloads).

## Types, methods and constraints

Generic type names use explicit arguments such as `Box<int>` and `Box<Box<int>>`. A method `Pick<U>(U value)` accepts both `box.Pick("ok")` and `box.Pick<string>("ok")`.

```kinal
Interface IValue { Function int Read(); }
Class Number By IValue { Public Function int Read() { Return 42; } }
Class Holder<T> Where T : IValue { Public T Item; }
Function int Read<T>(T item) Where T : IValue { Return item.Read(); }
Function Holder<T> Wrap<T>(T item) Where T : IValue
{
    Holder<T> box = New Holder<T>();
    box.Item = item;
    Return box;
}
```

`Read(New Number())` returns 42. Both `Read<int>(1)` and `Holder<int>` fail at compile time. Write multiple bounds as `Where T : ILeft, U : IRight`. Each parameter supports one bound. The compiler checks operations such as member access on unconstrained values when specializing the body.

## Function values and delegates

`Identity<int>` denotes a concrete function that can be assigned to `Object.Function`. After declaring `Delegate Function T Forward<T>(T value) By Kinal;` at top level, `Forward<int> = Identity<int>;` binds the integer instance. String instances have independent bindings. C ABI delegates require concrete signatures.

## Complete example

```kinal
Unit App.Generics;
Get IO.Console;

Interface Reader<T> { Function T Read(); }
Struct Pair<A,B> { A Left; B Right; }
Class Box<T> By Reader<T>
{
    Public T Value;
    Public Constructor(T value) { This.Value = value; }
    Public Function T Read() { Return This.Value; }
    Public Function U Pick<U>(U item) { Return item; }
}
Class Converter
{
    Public Function T Keep<T>(T value) { Return value; }
}
Function T Identity<T>(T value) { Return value; }

Static Function int Main()
{
    Box<int> number = New Box<int>(42);
    Box<string> name = New Box<string>("ok");
    Reader<int> reader = number;
    If (reader.Read() != 42 || name.Read() != "ok") Return 1;
    Pair<int,string> pair;
    pair.Left = number.Value;
    pair.Right = name.Value;
    Box<Box<int>> nested = New Box<Box<int>>(number);
    If (pair.Left != nested.Value.Read() || pair.Right != "ok") Return 2;
    If (number.TypeOf() != "App.Generics.Box<int>") Return 4;
    If (nested.TypeOf() != "App.Generics.Box<Box<int>>") Return 5;
    Converter converter = New Converter();
    If (converter.Keep<int>(3) != 3 || number.Pick<string>("yes") != "yes") Return 3;
    IO.Console.PrintLine(Identity(Identity<int>(reader.Read())));
    Return 0;
}
```

This prints `42`. Repeated uses of the same template with the same type arguments reuse a specialization. Different types can increase binary size. Specialization requires no implicit conversion to `any`. Generated bodies must respect the [backend support matrix](../advanced/backend-support.md). See [typed collections](../stdlib/collections.md) and [functions](functions.md).
