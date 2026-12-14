# IO.Collection: list, dict and set

Native and KinalVM support all the operations below for `list`, `dict` and `set`, including dictionary literals and key/value snapshots. See [Backend Support](../advanced/backend-support.md).

These built-in reference types are available as `list`, `dict` and `set`. Assigning a collection shares it; it does not clone its contents. Create a collection before using it. `Get IO.Collection;` may be written explicitly, but the builtin aliases do not need a separate package import.

## Typed collections and return values

Import the IO.Core generic types with `Get IO.Collections;`. The compiler checks element, key and value types. The dynamic `list`, `dict` and `set` remain available.

```kinal
Get IO.Collections;

Static Function int Main()
{
    List<int> scores = New List<int>(16);
    scores.Add(42);
    Dict<string,int> byName = New Dict<string,int>();
    byName["Ada"] = scores[0];
    Set<string> names = New Set<string>();
    Foreach (Var name In byName) names.Add(name);
    Optional<int> best = Optional<int>.Some(byName["Ada"]);
    Result<int,string> answer = Result<int,string>.Ok(best.Unwrap());
    Return answer.Unwrap() == 42 ? 0 : 1;
}
```

| Type | Operations |
| --- | --- |
| `List<T>` | Append with `Add`. Read and update zero-based positions with `Fetch` and `Store`. Both `RemoveAt` and `Pop` return the removed element. |
| `Dict<K,V>` | Insert or update with `Store`, read with `Fetch`, and test keys with `Contains`. `Remove` reports whether it removed an entry. |
| `Set<T>` | `Add` reports whether the item was new. `Contains` and `Remove` return booleans. |
| `Optional<T>` | Construct with `Some(value)` or `None()`. Use `HasValue()`, `OrElse(fallback)` or `Unwrap()`. |
| `Result<T,E>` | Construct with `Ok(value)` or `Err(error)`. Test with `IsOk()` or `IsErr()`. Read with `Unwrap()`, `UnwrapErr()` or `OrElse(fallback)`. |

All three containers have `Count()` and `Clear()`. Invalid list indices, missing dictionary keys and unwrapping the wrong branch throw `IO.Error`. Lists and dictionaries also provide `TryFetch(indexOrKey, fallback)` for missing entries.

### Capacity and traversal

All three constructors accept a nonnegative initial capacity. `Capacity()` returns the reserved size. `EnsureCapacity(n)` reserves room for at least n entries without changing the count. `Length()` equals `Count()`. `Clear()` releases element references and keeps the capacity.

- `List<T>` stores elements in one geometrically growing `T[]`. Reading or replacing an existing position takes O(1), appending takes amortized O(1), and removing an interior item shifts the tail. `ToArray()` shallow-copies the live elements into a fresh array suitable for `Expand`.
- `Dict<K,V>` and `Set<T>` rebuild buckets from cached hashes on growth. Integers and strings hash directly. Other comparable keys share a fallback bucket and can require O(n) comparisons. A dictionary's `TryAdd(key, value)` returns true only when it inserts a new key.
- [Foreach](../language/control-flow.md) visits a list in index order, a dictionary by key and a set by element. Dictionary and set removals can move the last entry, so order is unspecified. Avoid structural changes during traversal.

### Transforming a list

Each call visits the elements in order in a single pass. `Map<U>` infers `U` from the callback’s return type. `Filter` and `Map` create new lists. `Reduce(seed, combine)` returns the seed on an empty list. `Reduce(combine)` starts with the first element and throws `IO.Error` on an empty list.

```kinal
List<int> values = New List<int>();
values.Add(1);
values.Add(2);
List<int> even = values.Filter(Function bool(int n) { Return n % 2 == 0; });
List<string> labels = even.Map(Function string(int n) { Return "n" + [string](n); });
int sum = values.Reduce(0, Function int(int a, int b) { Return a + b; });
```

## IO.Collections

Import the IO.Core algorithms with Get IO.Collections. Clone(items) makes a shallow copy. AddRange(target, source) appends all original items once, including on self-append. Reverse(items) reverses in place. Sort(items, descending = false) is a stable O(n log n) merge sort with O(n) auxiliary space. Use homogeneous int, float or string values. Strings follow UTF-8 byte order. A mixed-type comparison raises IO.Error and leaves the original list unchanged.

## Call Forms and Creation

```kinal
list names = list.Create();
dict settings = dict.Create();
set tags = set.Create();
```

Receiver and namespace forms are equivalent: `names.Add("Kinal")` and `IO.Collection.list.Add(names, "Kinal")`. The namespace form has the receiver as its first argument. The tables below show receiver-form parameters.

Arrays use `{ ... }` literals and are distinct from list. `list numbers = [1, 2, 3];` is not supported list-literal syntax. Use Create/Add. Dict literals use string-key/value pairs:

```kinal
dict options = { "name": "Kinal", "enabled": true };
```

## list: Ordered any Values

| Method | Result | Behavior |
|--------|--------|----------|
| `Add(any value)` | `void` | Append |
| `EnsureCapacity(int minimum)` | bool | Reserve room without changing contents or count. Negative sizes, sizes above 134217728 and allocation failure return false. |
| `Fetch(int index)` | `any` | Read an element. An out-of-range index yields null. |
| `TryFetch(int index, any fallback)` | `any` | Read or return the explicit fallback |
| `Set(int index, any value)` | `void` | Replace an existing element |
| `Insert(int index, any value)` | `void` | Insert at an index |
| `RemoveAt(int index)` | `any` | Remove and return an element |
| `Pop()` | `any` | Remove and return the last element |
| `Peek()` | `any` | Read the last element without removal |
| `Contains(any value)` | `bool` | Membership using collection value equality |
| `IndexOf(any value)` | `int` | First matching index, or -1 |
| `Count()` | `int` | Element count |
| `IsEmpty()` | `bool` | Whether count is zero |
| `Clear()` | `void` | Remove all elements |

Indexes are zero-based. `Fetch` and `RemoveAt` return null for an absent index, as do `Pop` and `Peek` on an empty list. `TryFetch(index, fallback)` returns the fallback only for an absent index and preserves a stored null. `Set` updates an existing element. Use `Add` or `Insert` to grow the list.

`Clear`, `Pop` and `RemoveAt` release the list's references to discarded elements.
An object can then be collected once its other references, including any returned
value held by the caller, are gone. Native lists keep their capacity for reuse
after `Clear`.

On KinalVM, appending to a list takes amortized constant time. Inserting or removing
an element in the middle shifts subsequent elements. Growing a dictionary also
reserves space for later entries. These improvements apply to existing bytecode
when it runs on the updated VM. Repack standalone VM executables to include the new runner.

## dict: String Keys, any Values

| Method | Result | Behavior |
|--------|--------|----------|
| `Set(string key, any value)` | `void` | Insert or replace |
| `Clear()` | void | Clear all key and value references. Every alias sees the change. |
| `Fetch(string key)` | `any` | Read the value. A missing key yields null. |
| `TryFetch(string key, any fallback)` | `any` | Read or return the explicit fallback |
| `Contains(string key)` | `bool` | Test key presence |
| `Remove(string key)` | `bool` | Whether a key was removed |
| `Count()` | `int` | Entry count |
| `IsEmpty()` | `bool` | Whether count is zero |
| `Keys()` | `list` | Materialize key values |
| `Values()` | `list` | Materialize stored values |

Keys are strings, not arbitrary any values. `TryFetch` requires the fallback argument: `settings.TryFetch("missing", "default")`. A stored null is distinct from an absent key; use Contains when that distinction matters. Key/value enumeration order is not a public sorting guarantee.

## set: Unique Strings

| Method | Result | Behavior |
|--------|--------|----------|
| `Add(string value)` | `void` | Add; duplicate strings do not increase count |
| `Contains(string value)` | `bool` | Membership |
| `Remove(string value)` | `bool` | Whether an element was removed |
| `Count()` | `int` | Element count |
| `IsEmpty()` | `bool` | Whether count is zero |
| `Clear()` | `void` | Remove all elements |
| `Values()` | `list` | Materialize the strings |

Set elements are strings; this is not a generic mathematical set over every Kinal type. Do not depend on Values ordering. Sorting or deep semantic comparison is an application-level operation.

On Native and KinalVM, removing a dict key or set member keeps the existing table
and its capacity. Removal examines the neighboring entries that may share its
probe sequence. For fixed-length keys, the expected cost is constant with
well-distributed hashes and can reach linear time when many keys collide.
Updating an existing dict key or adding an existing set member also reuses the
current table.

## Complete Example

```kinal
Unit Docs.Collections;
Get IO.Console;

Static Function int Main()
{
    list names = list.Create();
    names.Add("Kinal");
    names.Insert(0, "Hello");
    IO.Console.PrintLine(names.Fetch(0));
    IO.Console.PrintLine(names.TryFetch(10, "fallback"));
    IO.Console.PrintLine(names.Pop());
    IO.Console.PrintLine(names.Count());

    dict settings = { "name": "Kinal" };
    settings.Set("mode", "native");
    IO.Console.PrintLine(settings.TryFetch("mode", "unknown"));
    IO.Console.PrintLine(settings.TryFetch("missing", "default"));
    IO.Console.PrintLine(settings.Remove("missing"));

    set tags = set.Create();
    tags.Add("language");
    tags.Add("language");
    IO.Console.PrintLine(tags.Count());
    IO.Console.PrintLine(tags.Contains("language"));
    Return 0;
}
```

```text
Hello
fallback
Kinal
1
native
default
false
1
true
```

This example runs on Native and KinalVM. Both `list.Fetch` and `dict.Fetch` return `any`. Read a stored integer with `[int](items.Fetch(index))`.

For a dynamic `list`, iterate with `Count()` and `Fetch(i)`. For a dynamic `dict` or `set`, take a key or value snapshot. The `Foreach` example above uses typed collections.

## See Also

- [Types](../language/types.md)
- [JSON](json.md)
- [Memory and Lifetimes](../advanced/memory-management.md)
- [Backend Support](../advanced/backend-support.md)
