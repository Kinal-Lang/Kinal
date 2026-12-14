# String Features

Kinal strings support multiple literal prefixes, format strings, and char array conversion.

## Basic Strings

Double-quoted literals end on the same source line. To include a line break in the value, write `\n`. A trailing backslash before a physical line break leaves the next line available to the parser. The compiler reports the unfinished literal at its opening quote.

```kinal
string s = "Hello, World!";
string path = "C:\\Users\\test";  // using escape sequences
```

Standard escape sequences:

| Escape | Meaning |
|--------|---------|
| `\n` | Newline |
| `\r` | Carriage return |
| `\t` | Tab |
| `\b` | Backspace |
| `\\` | Backslash |
| `\"` | Double quote |
| `\'` | Single quote |
| `\0` | Character literals only. Use `byte[]` for binary data. |

## String Prefixes

### `[r]` — Raw String

In a raw string, backslashes are not treated as escape characters:

```kinal
string raw = [r]"C:\Users\test\n";
// raw has the literal value "C:\Users\test\n" (no newline)
Console.PrintLine(raw.Length());  // 15 bytes
```

Equivalent alias: `[raw]`

### `[f]`/`[format]` — Format String (String Interpolation)

Insert expressions inside single braces; doubled braces escape a literal brace:

```kinal
int value = 42;
string name = "Kinal";
string msg = [f]"value={value}, name={name}";
Console.PrintLine(msg);  // value=42, name=Kinal
```

Expression interpolation:

```kinal
int x = 5;
Console.PrintLine([f]"x squared = {x * x}");  // x squared = 25
Console.PrintLine([format]"sum={1 + 2 + 3}");  // sum=6
```

Brace escaping (double braces output a single brace):

```kinal
Console.PrintLine([f]"{{{value}}}");  // {42}
```

Equivalent alias: `[format]`

### `[c]`/`[chars]` — Char Array

A literal with known contents produces a writable `char[N]`. The bound is the UTF-8 byte count after escape decoding and interpolation. It excludes the terminating NUL. An empty literal has type `char[0]`. A declaration with a larger bound fills the remaining slots with zero. A smaller bound is an error.

```kinal
Var bytes = [c]"abc";                // char[3]
char[3] snow = [chars]"雪";          // E9 9B AA
char[5] padded = [c]"abc";           // a b c 0 0
char[] view = bytes;                 // shares storage with bytes
view[0] = 'X';
Var fresh = [c]"abc";                // fresh[0] is still 'a'
```

Strings are immutable. To edit a byte, use a character array. `text.ToChars()` and `IO.Type.string.ToChars(text)` always have type `char[]`, even for a literal. A `Const` array binding still allows element writes.

### Combining Prefixes

Prefix order is interchangeable. Raw mode controls backslash handling, formatted mode evaluates placeholders, and the character prefix uses the resulting bytes.

```kinal
Var raw = [chars][raw]"\n";          // char[2], backslash and n
Var line = [c]"\n";                  // char[1], newline
Const int n = 7;
Var known = [f][c]"z={n}";           // char[3]
Function char[] Label(int value)
{
    Return [chars][format]"z={value}";  // runtime text, char[]
}
```

### Compile-time evaluation

The compiler folds constant string concatenation, known lengths, in-range constant byte reads and conversions to character arrays before Native or VM code generation. No optimization flag is required. For example, `[c]"a雪".Length()` becomes `4` and `[c]"abc".Index(1)` becomes `'b'`. Out-of-range array reads still raise a catchable error when executed.

Interpolation can use strings, characters, booleans, integer literals, simple integer arithmetic and known `Const` values. A `Const` initialized by a runtime call still requires evaluation. Dynamic expressions run once in source order. Floating-point formatting stays on the runtime path.

Native code can read a private, read-only array directly from constant storage. Writes, aliases, address taking and escaping values retain independent writable storage for each evaluation. KinalVM gives each evaluation its own array handle and copies the bytes on the first write. See [bytecode compatibility](../cli/vm.md#bytecode-compatibility) when distributing KNC files.

## String Concatenation

Use `+` to concatenate strings:

```kinal
string greeting = "Hello" + ", " + "World" + "!";
```

Convert numeric to string, then concatenate:

```kinal
int n = 42;
string msg = "The number is: " + [string](n);
```

Or use a format string:

```kinal
string msg = [f]"The number is: {n}";
```

The self-hosted compiler evaluates operands once, from left to right. For string variables, `[f]"{a}{b}"` and `a + b` each perform one concatenation. A single `[f]"{a}"` yields an empty string when `a` is null.

For longer expressions such as `[f]"{name}.{index}"` or `name + "." + [string](index)`, Native and the standard VM can write strings, `int`, `i64` and `char` into one result buffer. Other conversions can still allocate temporary strings. The VM splits very long expressions to fit the available registers. These optimizations work without an optimization flag. For repeated appends across loop iterations, see [IO.Text.Builder](../stdlib/text.md).

## String Methods

String methods are provided through the `IO.Text` module (see [IO.Text](../stdlib/text.md)):

```kinal
Get IO.Text;

string s = "Hello, World!";

IO.Text.Length(s);              // 13
IO.Text.Contains(s, "World");   // true
IO.Text.StartsWith(s, "Hello"); // true
IO.Text.ToUpper(s);             // "HELLO, WORLD!"
IO.Text.Slice(s, 7, 5);         // "World"
IO.Text.Replace(s, "World", "Kinal"); // "Hello, Kinal!"
IO.Text.Split(s, ", ");         // list: ["Hello", "World!"]
```

Built-in string methods (call directly, no `IO.Text` needed):

```kinal
s.Length();    // byte length, not Unicode character count
s.Equals(t);  // content comparison
s.ToString(); // returns self (any interface compatibility)
```

## String Comparison

```kinal
string a = "hello";
string b = "hello";
bool same = a == b;   // true (content comparison)
bool diff = a != b;   // false
```

## Char and String Conversion

```kinal
// char to string
char c = 'A';
string s = [string](c);    // "A" (single-character string)

// int → char → string
int code = 65;
char ch = [char](code);    // 'A'

// string to char array
char[] arr = IO.Type.string.ToChars("abc");  // ['a', 'b', 'c']
// or
char[] arr2 = [c]"abc";
```

## char* and string Interoperability

In Unsafe contexts, `string` can be converted to `char*` or `byte*` (C string):

```kinal
Unsafe Function void Demo(string s)
{
    byte* ptr = [byte*](s);   // get the underlying C string pointer
}
```

There are restrictions on concatenating `char*` with `string`: you cannot directly concatenate a `char*` with a `string` (the compiler will report an error); you must first convert back to `string`.

## String to Numeric

```kinal
int n = [int]("42");       // 42
float f = [float]("3.14"); // 3.14
bool b = [bool]("1");      // true
bool b2 = [bool]("true");  // true
```

## Next Steps

- [IO.Text Standard Library](../stdlib/text.md)
- [Type System](types.md)

Strings are null-terminated byte sequences in the current Native/runtime interfaces. Length, slicing and indexing operate on bytes, not Unicode scalar values or grapheme clusters; the compiler rejects `\0` in ordinary string literals. Both `"\\0"` and `[r]"\0"` preserve the backslash and digit zero. ASCII case conversion does not imply Unicode case folding. Raw literals suppress escape decoding, not platform encoding constraints. Borrowed C string pointers and allocation lifetimes are covered by [FFI](ffi.md) and [Memory and Lifetimes](../advanced/memory-management.md).
