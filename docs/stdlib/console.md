# IO.Console — Console I/O

`IO.Console` provides standard console input/output capabilities.

## Import

```kinal
Get IO.Console;
// or use a module alias
Get Console By IO.Console;
```

## Function Reference

`Print` and `PrintLine` accept zero or more values and insert one space between values. An array passed on its own counts as one value. Use [Expand](../language/functions.md) to print each element or forward a list of arguments.

```kinal
int[] values = {2, 3};
IO.Console.PrintLine("items", 1, Expand values, 4);  // items 1 2 3 4
```

### PrintLine

Prints a line of content followed by a newline (`\n`).

```kinal
[Variadic]
Safe Function void PrintLine(any[] values)
```

```kinal
IO.Console.PrintLine("Hello, World!");
IO.Console.PrintLine(42);
IO.Console.PrintLine(true);
IO.Console.PrintLine();                         // Print empty line

// Multiple arguments: print each in sequence, separated by spaces
IO.Console.PrintLine("a=", 1, ", b=", true);
```

Output:
```
Hello, World!
42
true

a= 1 , b= true
```

### Print

Prints content **without a newline**.

```kinal
[Variadic]
Safe Function void Print(any[] values)
```

```kinal
IO.Console.Print("Hello");
IO.Console.Print(", ");
IO.Console.Print("World");
IO.Console.PrintLine();  // Manual newline
```

### ReadLine

Reads a line of user input from the console (blocking, waits for Enter).

**Signature:** `ReadLine() → string` (Safety: Safe)

```kinal
IO.Console.Print("Enter your name: ");
string name = IO.Console.ReadLine();
IO.Console.PrintLine("Hello, " + name);
```

## Complete Example

```kinal
Unit App;

Get IO.Console;

Static Function int Main()
{
    // Basic output
    IO.Console.PrintLine("Welcome to Kinal!");
    IO.Console.PrintLine();

    // Numeric output
    int n = 42;
    float pi = 3.14159;
    IO.Console.PrintLine("Integer: ", n);
    IO.Console.PrintLine("Float: ", pi);

    // Formatted string
    string msg = [f]"n={n}, pi={pi}";
    IO.Console.PrintLine(msg);

    // Read input
    IO.Console.Print("Enter a number: ");
    string input = IO.Console.ReadLine();
    int value = [int](input);
    IO.Console.PrintLine("You entered: ", value);
    IO.Console.PrintLine("Its square is: ", value * value);

    Return 0;
}
```

## Notes

- `PrintLine` and `Print` automatically convert arguments to strings (via `any.ToString()`)
- Printing `null` outputs `"null"`
- Multiple arguments are separated by one space; include deliberate formatting inside a single interpolated string when exact spacing matters

## See Also

- [IO.Text](text.md) — String processing
- [IO.Core](core.md) — `IO.Char` and `IO.Math`
- [String Features](../language/strings.md)

ReadLine is blocking. Float output uses the runtime formatter and can expose binary64 round-trip digits, such as 2.7000000000000002; the output is not a fixed-decimal formatting API. Console text is byte-oriented, and host encoding boundaries still apply.
