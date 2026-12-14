# 命名与重复定义诊断

重复声明、作用域冲突、类型名称冲突等问题。

本页记录预注册模板。正确示例展示支持的写法；触发形态用于说明规则或解析状态，可能依赖外围声明，或在当前 C 编译器中先报告其他诊断。

---

## 错误码目录

| 错误码 | 标题 | 默认详情 |
|------|------|----------|
| `E-NAM-00001` | Duplicate Class | Class already defined |
| `E-NAM-00002` | Duplicate Constructor | Constructor already defined |
| `E-NAM-00003` | Duplicate Enum | Enum already defined |
| `E-NAM-00004` | Duplicate Enum | Enum member already defined |
| `E-NAM-00005` | Duplicate Field | Field already defined |
| `E-NAM-00006` | Duplicate Function | Function already defined |
| `E-NAM-00007` | Duplicate Interface | Interface already defined |
| `E-NAM-00008` | Duplicate Interface | Interface already listed |
| `E-NAM-00009` | Duplicate Method | Interface method already defined |
| `E-NAM-00010` | Duplicate Method | Method already defined |
| `E-NAM-00011` | Duplicate Struct | Struct already defined |
| `E-NAM-00012` | Duplicate Symbol | Variable already defined in this scope |
| `E-NAM-00013` | Name Conflict | Class conflicts with enum name |
| `E-NAM-00014` | Name Conflict | Class conflicts with interface name |
| `E-NAM-00015` | Name Conflict | Class conflicts with struct name |
| `E-NAM-00016` | Name Conflict | Interface conflicts with enum name |
| `E-NAM-00017` | Name Conflict | Interface conflicts with struct name |
| `E-NAM-00018` | Name Conflict | Struct conflicts with enum name |
| `E-NAM-00019` | Ambiguous Name | Qualify the member or the Unit variable explicitly |

---

## E-NAM-00001 — Duplicate Class

- 级别：错误
- 默认详情：Class already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Class Demo
{
}

Class Demo
{
}
```

正确示例：

```kinal
Class Demo
{
}

Class DemoExtra
{
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00002 — Duplicate Constructor

- 级别：错误
- 默认详情：Constructor already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Class Demo
{
    Public Constructor(int value)
    {
    }

    Public Constructor(int value)
    {
    }
}
```

正确示例：

```kinal
Class Demo
{
    Public Constructor(int value)
    {
    }

    Public Constructor(string text)
    {
    }
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00003 — Duplicate Enum

- 级别：错误
- 默认详情：Enum already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Enum State
{
    Ready
}

Enum State
{
    Done
}
```

正确示例：

```kinal
Enum State
{
    Ready
}

Enum Phase
{
    Done
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00004 — Duplicate Enum

- 级别：错误
- 默认详情：Enum member already defined
- 说明：枚举成员名重复。

错误示例：

```kinal
Enum State
{
    Ready,
    Ready
}
```

正确示例：

```kinal
Enum State
{
    Ready,
    Done
}
```

原因：同一个枚举内的成员名必须唯一，否则点号访问无法区分。

修复方式：给重复成员改名。

---

## E-NAM-00005 — Duplicate Field

- 级别：错误
- 默认详情：Field already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Class Counter
{
    Public int Count;
    Public int Count;
}
```

正确示例：

```kinal
Class Counter
{
    Public int Count;
    Public int Total;
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00006 — Duplicate Function

- 级别：错误
- 默认详情：Function already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}

Function int Add(int a, int b)
{
    Return a - b;
}
```

正确示例：

```kinal
Function int Add(int a, int b)
{
    Return a + b;
}

Function int Sub(int a, int b)
{
    Return a - b;
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00007 — Duplicate Interface

- 级别：错误
- 默认详情：Interface already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Interface IDemo
{
    Function void Run();
}

Interface IDemo
{
    Function void Stop();
}
```

正确示例：

```kinal
Interface IRunner
{
    Function void Run();
}

Interface IStopper
{
    Function void Stop();
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00008 — Duplicate Interface

- 级别：错误
- 默认详情：Interface already listed
- 说明：同一个接口在继承列表中被重复写入。

错误示例：

```kinal
Interface IValue
{
    Function int Value();
}

Class Counter By IValue, IValue
{
}
```

正确示例：

```kinal
Interface IValue
{
    Function int Value();
}

Class Counter By IValue
{
    Public Function int Value() { Return 0; }
}
```

原因：重复列出同一接口不会增加能力，只会让继承关系变得冗余。

修复方式：在列表里每个接口只写一次。

---

## E-NAM-00009 — Duplicate Method

- 级别：错误
- 默认详情：Interface method already defined
- 说明：同一命名空间内出现了重复定义。

触发形态（依赖上下文）：

```kinal
Class Counter
{
    Public Function int Value()
    {
        Return 1;
    }

    Public Function int Value()
    {
        Return 2;
    }
}
```

正确示例：

```kinal
Class Counter
{
    Public Function int Value()
    {
        Return 1;
    }

    Public Function int ValuePlusOne()
    {
        Return 2;
    }
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00010 — Duplicate Method

- 级别：错误
- 默认详情：Method already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Class Counter
{
    Public Function int Value()
    {
        Return 1;
    }

    Public Function int Value()
    {
        Return 2;
    }
}
```

正确示例：

```kinal
Class Counter
{
    Public Function int Value()
    {
        Return 1;
    }

    Public Function int ValuePlusOne()
    {
        Return 2;
    }
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00011 — Duplicate Struct

- 级别：错误
- 默认详情：Struct already defined
- 说明：同一命名空间内出现了重复定义。

错误示例：

```kinal
Struct Pair
{
    int Left;
}

Struct Pair
{
    int Right;
}
```

正确示例：

```kinal
Struct Pair
{
    int Left;
}

Struct Size
{
    int Right;
}
```

原因：同名实体会让后续引用解析到多个候选目标，编译器无法再保证绑定稳定。

修复方式：重命名重复实体，或者真正需要重载时改成参数列表不同的合法重载。

---

## E-NAM-00012 — Duplicate Symbol

- 级别：错误
- 默认详情：Variable already defined in this scope
- 说明：同一作用域内重复声明了同名变量。

错误示例：

```kinal
Static Function int Main()
{
    int value = 1;
    int value = 2;
    Return value;
}
```

正确示例：

```kinal
Static Function int Main()
{
    int left = 1;
    int right = 2;
    Return left + right;
}
```

原因：同名局部变量会遮蔽或冲突，让后续引用无法唯一绑定。

修复方式：重命名变量，或合并成一次声明。

---

## E-NAM-00013 — Name Conflict

- 级别：错误
- 默认详情：Class conflicts with enum name
- 说明：不同类型实体使用了同一个名字。

错误示例：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00014 — Name Conflict

- 级别：错误
- 默认详情：Class conflicts with interface name
- 说明：不同类型实体使用了同一个名字。

触发形态（依赖上下文）：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00015 — Name Conflict

- 级别：错误
- 默认详情：Class conflicts with struct name
- 说明：不同类型实体使用了同一个名字。

触发形态（依赖上下文）：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00016 — Name Conflict

- 级别：错误
- 默认详情：Interface conflicts with enum name
- 说明：不同类型实体使用了同一个名字。

触发形态（依赖上下文）：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00017 — Name Conflict

- 级别：错误
- 默认详情：Interface conflicts with struct name
- 说明：不同类型实体使用了同一个名字。

触发形态（依赖上下文）：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00018 — Name Conflict

- 级别：错误
- 默认详情：Struct conflicts with enum name
- 说明：不同类型实体使用了同一个名字。

触发形态（依赖上下文）：

```kinal
Class Value
{
}

Enum Value
{
    A, B
}
```

正确示例：

```kinal
Class ValueBox
{
}

Enum ValueKind
{
    A, B
}
```

原因：类型名共享同一个命名空间；类、接口、结构体和枚举之间不能同名共存。

修复方式：为冲突实体改名，保持每个公开类型名全局唯一。

---

## E-NAM-00019 — Ambiguous Name

成员和 Unit 变量都叫 `Count` 时，用 `This.Count` 指定成员，或用 `Models.Count` 这样的限定名指定 Unit 变量。继承的成员也参与检查。
