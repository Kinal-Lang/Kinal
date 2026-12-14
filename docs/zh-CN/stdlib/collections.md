# IO.Collection：list、dict 与 set

Native 和 KinalVM 均支持下列全部 `list`、`dict` 和 `set` 操作，包括字典字面量和键值快照。参见[后端支持](../advanced/backend-support.md)。

这些内建引用类型可直接写作 list、dict、set。赋值共享集合，不克隆内容；使用前应创建集合。可以显式 `Get IO.Collection;`，内建别名无需另行导入包。

## 类型化集合和返回值

用 `Get IO.Collections;` 导入 IO.Core 提供的泛型类型。元素、键和值在编译时检查。原有的动态 `list`、`dict`、`set` 继续可用。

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

| 类型 | 用法 |
| --- | --- |
| `List<T>` | `Add` 追加。索引从 0 开始。`Fetch` 读取，`Store` 覆盖，`RemoveAt` 和 `Pop` 返回移除的元素。 |
| `Dict<K,V>` | `Store` 新增或覆盖，`Fetch` 读取，`Contains` 检查键，`Remove` 返回是否删除。 |
| `Set<T>` | `Add` 返回是否新增，`Contains` 和 `Remove` 返回布尔值。 |
| `Optional<T>` | `Some(value)` 或 `None()` 创建。用 `HasValue()`、`OrElse(fallback)` 或 `Unwrap()` 读取。 |
| `Result<T,E>` | `Ok(value)` 或 `Err(error)` 创建。用 `IsOk()`、`IsErr()` 判断分支，`Unwrap()`、`UnwrapErr()` 或 `OrElse(fallback)` 读取。 |

三个容器都有 `Count()` 和 `Clear()`。列表越界、字典缺键或取错返回值分支会抛出 `IO.Error`。列表和字典的 `TryFetch(indexOrKey, fallback)` 在找不到元素时返回指定的默认值。

### 容量与遍历

三种集合均可传入非负初始容量。`Capacity()` 返回当前容量，`EnsureCapacity(n)` 至少预留 n 个位置，`Length()` 等于 `Count()`。预留不会增加元素个数。`Clear()` 清除元素引用并保留容量。

- `List<T>` 用一个 `T[]` 存储元素，按倍数扩容。读写已有位置为 O(1)，追加为摊销 O(1)，删除中间元素要移动后续项。`ToArray()` 返回只含有效元素的浅拷贝，可用于 `Expand`。
- `Dict<K,V>` 和 `Set<T>` 扩容时根据缓存的哈希重建桶。整数和字符串直接计算哈希。其他可比较键使用相等比较回退到同一个桶，查找可能为 O(n)。`TryAdd(key, value)` 仅在键不存在时插入并返回 `true`。
- [Foreach](../language/control-flow.md) 按下标顺序遍历列表。遍历字典得到键，遍历集合得到元素。字典和集合删除时可能移动末项，不保证顺序。遍历期间避免增删。

### 转换列表

每次调用都按顺序遍历一次列表。`Map<U>` 从回调的返回类型推断 `U`。`Filter` 和 `Map` 创建新列表。`Reduce(seed, combine)` 对空列表返回初始值。`Reduce(combine)` 以首元素为初始值，遇到空列表抛出 `IO.Error`。

```kinal
List<int> values = New List<int>();
values.Add(1);
values.Add(2);
List<int> even = values.Filter(Function bool(int n) { Return n % 2 == 0; });
List<string> labels = even.Map(Function string(int n) { Return "n" + [string](n); });
int sum = values.Reduce(0, Function int(int a, int b) { Return a + b; });
```

## IO.Collections

用 Get IO.Collections 导入 IO.Core 中的列表算法。Clone(items) 浅复制列表。AddRange(target, source) 追加全部元素，自追加只复制原有内容一次。Reverse(items) 原地反转。Sort(items, descending = false) 稳定排序，时间 O(n log n)，额外空间 O(n)。元素需同为 int、float 或 string，字符串按 UTF-8 字节排序。混合类型会抛出 IO.Error，原列表保持不变。

## 调用形式与创建

```kinal
list names = list.Create();
dict settings = dict.Create();
set tags = set.Create();
```

接收者和命名空间形式等价：`names.Add("Kinal")` 对应 `IO.Collection.list.Add(names, "Kinal")`。命名空间形式的首参数是接收者。以下表格列出接收者形式参数。

数组使用 `{ ... }` 字面量，与 list 不同；`list numbers = [1, 2, 3];` 不是支持的 list 字面量。使用 Create／Add。Dict 字面量采用字符串键和值：

```kinal
dict options = { "name": "Kinal", "enabled": true };
```

## list：有序 any 值

| 方法 | 结果 | 行为 |
|------|------|------|
| `Add(any value)` | `void` | 追加 |
| `EnsureCapacity(int minimum)` | bool | 预留列表容量，保持元素和计数。负数、超过 134217728 或分配失败时返回 false。 |
| `Fetch(int index)` | `any` | 读取元素，越界时返回 null。 |
| `TryFetch(int index, any fallback)` | `any` | 读取或返回显式后备值 |
| `Set(int index, any value)` | `void` | 替换已有元素 |
| `Insert(int index, any value)` | `void` | 按索引插入 |
| `RemoveAt(int index)` | `any` | 移除并返回元素 |
| `Pop()` | `any` | 移除并返回末元素 |
| `Peek()` | `any` | 查看末元素，不移除 |
| `Contains(any value)` | `bool` | 使用集合值相等规则查询 |
| `IndexOf(any value)` | `int` | 首个匹配索引，缺失为 -1 |
| `Count()` | `int` | 元素数 |
| `IsEmpty()` | `bool` | 元素数是否为零 |
| `Clear()` | `void` | 清空元素 |

索引从零开始。`Fetch`、`RemoveAt` 越界时返回 null，空列表的 `Pop`、`Peek` 也返回 null。`TryFetch(index, fallback)` 只在索引不存在时返回后备值，已存入的 null 会原样返回。`Set` 更新已有元素，`Add` 和 `Insert` 可以增加元素。

`Clear`、`Pop` 和 `RemoveAt` 会释放列表对已删除元素的引用。当其他引用也消失后，GC 就可以回收该对象。调用方保留的返回值仍然有效。原生后端的列表在 `Clear` 后保留容量，后续添加元素时可以复用。

在 KinalVM 上，向列表末尾追加一个元素的均摊耗时为常数。在列表中间插入或删除时，后续元素仍需移动。字典扩容时也会为后续条目预留空间。已有的 `.knc` 换用新版 VM 即可受益，独立 VM 可执行文件需重新打包才能使用新版运行时。

## dict：字符串键、any 值

| 方法 | 结果 | 行为 |
|------|------|------|
| `Set(string key, any value)` | `void` | 插入或替换 |
| `Clear()` | void | 清空字典并释放对键和值的引用，别名同步可见。 |
| `Fetch(string key)` | `any` | 读取值，键不存在时返回 null。 |
| `TryFetch(string key, any fallback)` | `any` | 读取或返回显式后备值 |
| `Contains(string key)` | `bool` | 查询键是否存在 |
| `Remove(string key)` | `bool` | 是否移除了键 |
| `Count()` | `int` | 条目数 |
| `IsEmpty()` | `bool` | 条目数是否为零 |
| `Keys()` | `list` | 创建包含键的列表 |
| `Values()` | `list` | 创建包含值的列表 |

键是 string，不是任意 any。TryFetch 必须有后备实参，例如 `settings.TryFetch("missing", "default")`。存储 null 与缺失键不同，需要区分时使用 Contains。键／值枚举顺序不构成公开排序保证。

## set：唯一字符串

| 方法 | 结果 | 行为 |
|------|------|------|
| `Add(string value)` | `void` | 添加，重复字符串不增加数量 |
| `Contains(string value)` | `bool` | 查询成员 |
| `Remove(string value)` | `bool` | 是否移除了元素 |
| `Count()` | `int` | 元素数 |
| `IsEmpty()` | `bool` | 是否为空 |
| `Clear()` | `void` | 清空 |
| `Values()` | `list` | 创建包含字符串的列表 |

Set 元素限定为字符串，不是覆盖所有 Kinal 类型的泛型数学集合。不要依赖 Values 顺序；排序和深层语义比较由应用负责。

在 Native 和 KinalVM 上，删除字典键或集合成员会保留现有哈希表及其容量。删除时只需检查相邻的连续条目，移动查找路径经过空位的条目。对固定长度的键，散列均匀时预期耗时为常数，大量键碰撞时最坏可达线性。覆盖已有字典键、向集合重复添加成员也会复用当前表。

## 完整示例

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

此示例可以在 Native 和 KinalVM 上运行。`list.Fetch` 和 `dict.Fetch` 均返回 `any`。读取已存入的整数可以写作 `[int](items.Fetch(index))`。

动态 `list` 用 `Count()` 和 `Fetch(i)` 遍历。动态 `dict` 和 `set` 可先取键或值的快照。上面的 `Foreach` 示例使用泛型集合。

## 相关文档

- [类型系统](../language/types.md)
- [JSON](json.md)
- [内存与生命周期](../advanced/memory-management.md)
- [后端支持](../advanced/backend-support.md)
