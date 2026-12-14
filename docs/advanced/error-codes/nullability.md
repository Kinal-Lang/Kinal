# Nullability Diagnostics

See [nullable references](../../language/variables.md) for `--strict-null` and [operators](../../language/operators.md) for `?.` and `??`.

## Diagnostic Code Index

| Code | Title | Default Detail |
|------|------|----------|
| `E-NUL-00001` | Invalid Nullable Type | Only references can be nullable |
| `E-NUL-00002` | Possible Null | A non-null reference is required |
| `E-NUL-00003` | Uninitialized Reference | A reference must be initialized before use |
| `E-NUL-00004` | Invalid Null Access | Null-safe access requires a reference |

## E-NUL-00001 — Invalid Nullable Type

`int?` is invalid. Use `int` for a required integer. Reserve `?` for references such as `string?` or `User?`.

## E-NUL-00002 — Possible Null

A possibly null reference reaches a non-null use. Guard the value first or provide a fallback, for example `string name = input ?? "guest";` for `string? input`.

## E-NUL-00003 — Uninitialized Reference

`User user;` followed by `user.Id` reads an uninitialized reference. Assign a value on every path that reaches the read.

## E-NUL-00004 — Invalid Null Access

Apply `?.` and `??` to references. For a scalar member such as `int Age` on `User? user`, provide a fallback with `user?.Age ?? 0`.
