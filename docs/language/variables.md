# Variables and Constants

## Variable Declaration

Kinal variable declarations come in two forms: **explicit type** and **type inference**.

### Explicit Type Declaration

```kinal
int count = 0;
string name = "Kinal";
bool flag = true;
float pi = 3.14159;
```

Format: `type variableName = initialValue;`

### Type Inference (Var)

Use the `Var` keyword to let the compiler infer the type from the initial value:

```kinal
Var count = 0;       // inferred as int
Var name = "Kinal";  // inferred as string
Var flag = true;     // inferred as bool
Var obj = New MyClass();  // inferred as MyClass
```

`Var` is only usable when the initial value's type is unambiguous; you cannot declare an uninitialized `Var` variable.

### Declaration Without Initialization

Explicit type declarations can omit the initial value:

```kinal
int x;          // numeric storage starts at zero; explicit initialization is clearer
string text;
```

Numeric storage starts at zero. In compatibility mode an uninitialized string starts at `null` on Native and KNC. Use `string text = "";` for an empty string. Strict mode checks that non-null references have a value before you read them.

### Array-Style Declaration

```kinal
int[3] nums;             // fixed array with zeroed elements
int[] vals = { 1, 2, 3 }; // dynamic array
```

In hosted programs, `int[2][4] grid;` creates four independent rows of two integers. The rightmost bound is the outer length. With `int[2][4] grid = {{7}};`, the first row is `{7, 0}` and each remaining row is `{0, 0}`. With `int[][4] grid;`, each row starts empty. Placing an existing array variable in the initializer shares its backing with that row. A fixed target pads each level of a short literal in a declaration, assignment, argument or return expression. Unassigned string elements default to `null`, distinct from `""`.

In hosted programs, a default struct gets storage for each of its fixed-array fields. Given `Struct Row { int[3] Cells; }`, declaring `Row[2] rows;` creates two independent three-element arrays. Writing to `rows[0].Cells[1]` leaves `rows[1].Cells[1]` untouched. Copying an existing row copies its array descriptor, so the copy shares that row's cells.

The same rule applies to local variables, globals, static fields and fields of a new object. Constructors can use these arrays immediately. A global initializer can write to a later declaration's default array. If that later declaration has an explicit initializer, it still runs in declaration order.

In a hosted program, a typed Package initializes each element according to its declared type. For example, after `<int[2], int> pair;`, `pair[0].Length()` is 2 and `pair[1]` is 0. Assigning `default` to a fixed array, struct or typed Package creates fresh storage for its fixed-array members. Existing aliases still refer to the previous arrays.

A recursive structure can use a dynamic array such as `Struct Node { Node[] Children; }`. A positive fixed bound on that field would require infinitely many default elements and is rejected when the compiler constructs the default value.

## Constants

Use `Const` to declare a binding that cannot be reassigned:

```kinal
Const int MaxSize = 100;
Const string Version = "1.0.0";
Const bool Debug = true;
```

A `Const` declaration requires an initializer and rejects reassignment. Its initializer can be a runtime expression, including a function call; `Const` alone does not force compile-time evaluation. Contexts that require an integer constant expression, such as an array bound, still require an evaluable expression.

## Variable Assignment

```kinal
count = 10;
name = "World";
```

Compound assignment operators:

```kinal
count += 5;    // count = count + 5
count -= 2;    // count = count - 2
count *= 3;    // count = count * 3
count /= 2;    // count = count / 2
count %= 7;    // count = count % 7
```

Increment/decrement:

```kinal
count++;   // post-increment
count--;   // post-decrement
```

Both prefix (`++i`, `--i`) and postfix (`i++`, `i--`) forms are supported. Prefix returns the updated value; postfix returns the old value.

## Scope

Variables follow block scoping rules:

```kinal
Get IO.Console;

Static Function int Main()
{
    int x = 1;          // function scope

    If (x > 0)
    {
        int y = 2;      // If block scope
        x = y;          // valid: x is visible in the outer scope
    }
    // y is not accessible here

    For (int i = 0; i < 3; i++)
    {
        IO.Console.PrintLine(i);  // i is only visible inside the for loop
    }

    Return x;
}
```

## Zero values and omitted arguments

```kinal
Function int Read(int count = 12) { Return count; }

int a = Read();              // 12
int b = Read(default(int));  // 0
int c = default;             // 0
```

`default(T)` supplies the zero value of `T`, including in calls. A bare `default` in a call still selects the declared parameter default and emits `W-SYN-00003`. Replace `Read(default)` with `Read()`. Use [named arguments](functions.md) to skip an earlier parameter.

## Nullable references

Add `--strict-null` to a build or set `StrictNull = true;` in the selected profile’s `Build` block. In strict mode `User` and `string` require values. `User?` and `string?` also accept `null`. A nullable reference uses the same representation as the original reference.

```kinal
Function string Display(User? user)
{
    If (user == null) Return "guest";
    Return user.Name;
}
```

The check refines local variables and parameters on the continuing path. Reassignment or a call that can modify a captured variable can invalidate a previous check. Save a property read in a local before testing and using it.

- Initialize every non-null field on all normal constructor exits, including early returns. An implicit constructor relies on field initializers.
- Supply every element of `User[2]`. For slots that can start empty, declare `User?[10] users;`.
- `Optional<User>.Some(null)` is invalid. `Optional<User?>.Some(null)` represents a present value containing `null`.
- `any` remains dynamic. Primitive values such as `int` and `bool` cannot hold `null`.

When migrating, check nullable results at their source. For example, `string text = IO.File.ReadIfExists(path) ?? "";` handles a missing file. See [null-safe operators](operators.md).

## Global Variables

Variables declared outside of functions are global variables:

```kinal
Unit App;

int GlobalCounter = 0;   // global variable

Static Function void Increment()
{
    GlobalCounter++;
}
```

Global reference types can default to `null` and be initialized before use:

```kinal
list GlobalList = null;

Static Function void Init()
{
    GlobalList = list.Create();
}
```

## Variable Shadowing

A variable can be declared in an inner scope with the same name as one in an outer scope (shadowing), though this is generally discouraged:

```kinal
int x = 1;
If (true)
{
    int x = 2;  // shadows outer x; x = 2 within this block
    IO.Console.PrintLine(x);  // 2
}
IO.Console.PrintLine(x);  // 1 (outer x was not modified)
```

## Next Steps

- [Operators](operators.md)
- [Control Flow](control-flow.md)
- [Functions](functions.md)

