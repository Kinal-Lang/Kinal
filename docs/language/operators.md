# Operators

Kinal provides a complete set of arithmetic, logical, comparison, bitwise, and type-conversion operators.

## Arithmetic Operators

```kinal
int a = 10;
int b = 3;

int sum  = a + b;    // 13
int diff = a - b;    // 7
int prod = a * b;    // 30
int quot = a / b;    // 3 (integer division)
int rem  = a % b;    // 1 (remainder)
```

Floating-point division:

```kinal
float x = 10.0;
float y = 3.0;
float result = x / y;  // 3.333...
```

When the resolved integer type is unsigned, `/` and `%` use unsigned division
and remainder semantics in both Native and VM builds.
Signed integer division rounds toward zero. For example, `-7 / 3` is `-2`
and `-7 % 3` is `-1`.

In a Native loop such as `hash = (hash * 31 + [int](bytes[i])) % 1000000007`,
the compiler can group consecutive updates when the accumulator is already in
the range from zero through the modulus minus one. It checks that the combined
arithmetic fits the integer type. Negative seeds, larger initial values, and
the trailing elements of a partial group use the original operations.

### String Concatenation

The `+` operator can be used for string concatenation:

```kinal
string s = "Hello" + ", " + "World!";  // "Hello, World!"
```

### Increment/Decrement

```kinal
int i = 0;
i++;   // i = 1 (post-increment)
i--;   // i = 0 (post-decrement)
```

### Compound Assignment Operators

```kinal
int n = 10;
n += 5;   // 15
n -= 3;   // 12
n *= 2;   // 24
n /= 4;   // 6
n %= 4;   // 2
```

## Comparison Operators

All comparison operators return `bool`:

```kinal
int a = 5;
int b = 3;
bool eq = a == b;   // false
bool ne = a != b;   // true
bool lt = a < b;    // false
bool le = a <= b;   // false
bool gt = a > b;    // true
bool ge = a >= b;   // true
```

String comparison uses `==` and `!=` for content comparison:

```kinal
string s1 = "hello";
string s2 = "hello";
bool same = s1 == s2;  // true
```

Direct `==` and `!=` are not defined for aggregate values (including arrays,
structs, and packages) or for `any`. Compare the
relevant fields/elements explicitly, or cast/unbox an `any` value to a concrete
comparable type first. Unsupported equality is a compile-time error for both
Native and VM builds.

When numeric coercion resolves an integer comparison to an unsigned type,
`<`, `<=`, `>`, and `>=` use unsigned ordering in both backends.

## Logical Operators

| Operator | Meaning | Notes |
|----------|---------|-------|
| `&&` | Logical AND | Short-circuit evaluation |
| `\|\|` | Logical OR | Short-circuit evaluation |
| `!` | Logical NOT | Inverts a boolean value |

```kinal
bool a = true;
bool b = false;

bool and_result = a && b;   // false
bool or_result  = a || b;   // true
bool not_result = !a;       // false
```

**Short-circuit evaluation**: `&&` does not evaluate the right side if the left is `false`; `||` does not evaluate the right side if the left is `true`.

```kinal
Function bool SafeCheck(string s)
{
    Return s != null && s.Length() > 0;  // Length() is not called if s is null
}
```

## Bitwise Operators

Applicable to integer types (`int`, `i8`~`i64`, `u8`~`u64`, `byte`):

```kinal
int a = 5;   // 0101
int b = 3;   // 0011

int and = a & b;    // 0001 = 1  (bitwise AND)
int or  = a | b;    // 0111 = 7  (bitwise OR)
int xor = a ^ b;    // 0110 = 6  (bitwise XOR)
int shl = a << 1;   // 1010 = 10 (left shift)
int shr = a >> 1;   // 0010 = 2  (right shift)
int inv = ~a;       // bitwise NOT: -6 for this signed int
```

For an unsigned resolved integer type, `>>` is a logical right shift and fills
the high bits with zero. Signed integer right shift preserves the sign bit.

Compound bitwise assignment is not currently supported (must be expanded: `n = n & mask`).

## Type Conversion Operator

Kinal uses the `[TargetType](expression)` syntax for explicit type conversion:

```kinal
// Numeric conversions
int i = 65;
char c = [char](i);       // 'A'
float f = [float](i);     // 65.0
u8 u = [u8](i);            // 65

// string and numeric conversions
string s = [string](42);  // "42"
int n = [int]("100");     // 100
bool b = [bool]("1");     // true

// any unboxing
any a = 3.14;
float pi = [float](a);

// string to char array
Var chars = [c]"abc";      // char[3] = ['a', 'b', 'c']
```

Using `IO.Type.*` prefix is also available for conversions (equivalent to `[type](...)`):

```kinal
string s = IO.Type.string(42);   // "42"
int n = IO.Type.int("100");      // 100
```

Reference casts inside a class/interface hierarchy use the same syntax:

```kinal
Animal a = New Dog();
Dog d = [Dog](a);            // checked downcast
IRunner r = [IRunner](a);    // checked interface cast
Animal b = [Animal](r);      // checked cast back to a base class
Dog none = [Dog](null);      // null stays null
```

Rules:

- Upcasts still work through normal assignment, so an explicit cast is usually only needed for downcasts or interface cross-casts.
- Checked object casts succeed only when the runtime object actually matches the target type.
- A failed checked object cast throws `IO.Error`.
- Hosted native and bootstrap VM/KNC backends use the same checked-cast behavior.
- If you want branch-based control flow instead of an exception, prefer `Is`.

Classes can also define custom cast entry points with `[Cast]`:

```kinal
Class User
{
    Public string Name;

    [Cast]
    Public Static Function User From(dict value)
    {
        User user = New User();
        user.Name = [string](value.TryFetch("name", ""));
        Return user;
    }
}

dict data = IO.Json.Parse("{\"name\":\"kinal\"}");
User user = [User](data);
```

Custom cast rules:

- `[Cast]` is declared on a class method, not on the class itself.
- A class may declare multiple `[Cast]` methods.
- The method must be `Public Static`.
- The method must return its owning class type.
- The method must take exactly one parameter.
- `[Target](value)` selects the single `[Cast]` method whose parameter can accept the source value.
- If multiple `[Cast]` methods match the same source value, the compiler reports `Ambiguous Cast`.
- Normal checked hierarchy casts still take priority for class/interface reference casts.

## The `Is` Type Check Operator

```kinal
Animal a = New Dog();
bool isDog = a Is Dog;      // true
bool isCat = a Is Cat;      // false
bool hasValue = a Is any;   // true
```

Combined with `If` for pattern matching:

```kinal
If (a Is Dog d)
{
    d.Bark();   // d has type Dog within this block
}
```

## Conditional Expressions

Both ternary and If expressions are supported. Only the selected result expression is evaluated:

```kinal
int left = 3;
int right = 7;
int maximum = left > right ? left : right;
int same = If (left > right) { left } Else { right };
```

The condition is boolean and the two branches need compatible types.

## Null-safe access and fallback

```kinal
string name = user?.Name ?? "guest";
int age = user?.Age ?? 0;
user?.Rename(NextName());
```

`?.` evaluates its receiver once. If it is null, the access is skipped, including argument evaluation. A reference result can be chained. A scalar result needs an immediate `??` fallback. A void call can stand alone.

`a ?? b` evaluates `b` only when `a` is null. An empty string is a value. The expression `a ?? b ?? c` groups as `a ?? (b ?? c)`. Use parentheses when mixing `??` with `?:`.

## Collection indexing

For a class instance, `items[key]` calls `Fetch(key)` and `items[key] = value` calls `Store(key, value)`. Normal argument, overload and visibility checks apply. The receiver, key and value each run once. The [typed list and dictionary](../stdlib/collections.md) return `void` from `Store`. Collection subscripts do not support `++`, `--` or compound assignment. Save the receiver and key before a separate read and write.

## Operator Precedence

From highest to lowest. Coalescing, conditionals and assignments associate to the right.

| Precedence | Operators |
|------------|-----------|
| 1 (highest) | `!`, `~`, `-` (unary minus) |
| 2 | `*`, `/`, `%` |
| 3 | `+`, `-` |
| 4 | `<<`, `>>` |
| 5 | `<`, `<=`, `>`, `>=` |
| 6 | `==`, `!=` |
| 7 | `&` |
| 8 | `^` |
| 9 | `\|` |
| 10 | `&&` |
| 11 | `\|\|` |
| 12 | `??`, `? :` |
| 13 (lowest) | `=`, `+=`, `-=`, `*=`, `/=`, `%=` |

Using parentheses to clarify precedence is recommended:

```kinal
int result = (a + b) * (c - d);
bool check = (x > 0) && (y < 100);
```

## Next Steps

- [Control Flow](control-flow.md)
- [Type System](types.md)

