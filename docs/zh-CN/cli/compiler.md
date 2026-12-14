# kinal CLI 总览

`kinal` 是 Kinal 语言的统一命令行工具。所有操作通过**子命令**区分；每个子命令拥有独立的选项集。

本文介绍 SDK 的自举编译器。`metrics` 只在自举版提供。下文会单独标明旧 C 编译器的输出格式。构建配置参见[项目文件](project-files.md)，执行限制参见[后端支持](../advanced/backend-support.md)。

## 子命令一览

| 子命令 | 用途 |
|--------|------|
| [`build`](#kinal-build) | 编译源码为原生可执行文件、目标文件、汇编或 IR |
| [`run`](#kinal-run) | 编译源文件为临时原生可执行文件并立即运行 |
| [`fmt`](fmt.md) | 格式化 `.kn` 源文件 |
| [`vm`](vm.md) | 字节码相关操作（构建 `.knc`、执行、打包 vm-exe） |
| [`pkg`](packages.md) | 包管理（构建 `.klib`、查看信息、解包） |
| [`metrics`](metrics.md) | 项目复杂度计算，终端/JSON/HTML 报告（仅自举版） |

```
kinal [options] <subcommand> [options] [args...]
kinal build [options] <input file> [file2 ...]
kinal run [options] <file.kn> [-- program-args...]
```

---

## 全局选项

### 查看版本

```bash
kinal --version            # 显示编译器版本
kinal -V                   # 同上（简写）
kinal --version --verbose  # 同时显示 KinalVM 版本
```

如果要在源码中读取同一组版本信息，请使用 `IO.Version` 与 `IO.Version.VM`。参见 [IO.Version 版本常量](../advanced/version-constants.md)。

### 诊断语言与本地化

`--lang` 和 `--locale-file` 可放在子命令**之前**（全局）或**之后**（局部），效果相同：

```bash
kinal --lang zh build main.kn    # 全局指定
kinal build --lang zh main.kn    # 等效：局部指定
```

| 选项 | 默认 | 说明 |
|------|------|------|
| `--lang <en\|zh>` | `en` | 诊断输出语言 |
| `--locale-file <文件>` | — | 自定义本地化 JSON（覆盖内置语言包） |

> **提示：** 指定 `--lang zh` 时，工具会自动查找编译器同目录下的 `locales/zh-CN.json`，通常无需手动传 `--locale-file`。

---

## 快速参考

```bash
# 编译为可执行文件
kinal build main.kn -o main

# 编译为目标文件
kinal build main.kn --emit obj -o main.o

# 输出 LLVM IR
kinal build main.kn --emit ir

# 快速运行（原生编译，执行后自动清理）
kinal run main.kn

# 构建字节码
kinal vm build main.kn -o main.knc

# 从项目文件构建
kinal build --project .

# 通过 VM 执行
kinal vm run main.kn

# 格式化代码
kinal fmt main.kn

# 查看 .klib 信息
kinal pkg info mylib.klib
```

---

## kinal build

编译 `.kn` 源文件为原生产物。

```
kinal build [选项] <文件.kn> [文件2.kn ...]
```

### 输出控制

| 选项 | 说明 |
|------|------|
| `-o, --output <文件>` | 指定输出文件路径 |
| `--emit <模式>` | 输出格式（见下表），默认 `bin` |
| `--kind <类型>` | 产物类型：`exe`（默认）、`static`、`shared` |

#### `--emit` 模式

| 模式 | 说明 |
|------|------|
| `bin` | 链接成可执行文件（默认） |
| `obj` | 生成目标文件（`.o` / `.obj`） |
| `asm` | 生成汇编代码 |
| `ir` | 生成 LLVM IR（`.ll`） |
| `check` | 在语义分析后停止并写出确定性的 `.kcheck` 摘要；不运行后端或链接器 |
| `tokens` | 词法分析后停止，写出确定性 token 摘要 |
| `ast` | 语法分析后停止，写出确定性 AST 摘要 |

编辑器和 CI 可以使用 `--emit check` 做语义检查。两种编译器都会报告目标平台、指针位宽和构建环境。读取其他统计项时，先看 `format` 字段。

| 编译器 | 摘要格式 | 部分字段 |
| --- | --- | --- |
| C stage0 | `kinal-sema-v1` | 声明数量、`hir_unresolved_calls`、二元表达式 HIR 统计 |
| 自举版 | `kinal-selfhost-sema-v1` | 单元数、声明数量、泛型实例数、`bound_expressions`、`unresolved_expressions` |

使用 `build --emit ast` 可以在不加载依赖的情况下检查语法。即使没有读入导入类型的定义，编译器也能识别 `List<List<int>>` 这样的泛型类型。需要解析导入并检查类型实参时，使用 `--emit check`。

需要检查词元原文时，使用 `--emit tokens`。每条记录包含词元类别、从 1 开始的行号和字节列号，以及用大写十六进制表示的原始字节。文件头的 UTF-8 BOM 不计入列号。自举编译器在统计词法指标时保留词元列表，常规语义检查和后端构建会在解析完依赖后释放对列表的引用。[编译耗时与内存实测](../../../benchmarks/README.md#source-token-storage)

### 目标平台

| 选项 | 说明 |
|------|------|
| `--target <三元组>` | 目标平台三元组（如 `x86_64-pc-linux-gnu`） |
| `--freestanding` | 裸机/嵌入式模式 |
| `--env <环境>` | 运行环境：`hosted`（默认）或 `freestanding` |
| `--runtime <类型>` | 运行时：`none`、`alloc`、`gc` |
| `--panic <策略>` | panic 处理：`trap`、`loop` |
| `--entry <符号>` | 覆盖入口符号（默认 `Main`/`KMain`） |

#### 内置平台别名

| 别名 | 等效三元组 |
|------|-----------|
| `win86` | `i686-pc-windows-msvc` |
| `win64` | `x86_64-pc-windows-msvc` |
| `win-arm64` | `aarch64-pc-windows-msvc` |
| `linux64` | `x86_64-pc-linux-gnu` |
| `linux-arm64` | `aarch64-unknown-linux-gnu` |
| `macos-x64` | `x86_64-apple-darwin` |
| `macos-arm64` | `aarch64-apple-darwin` |
| `bare64` | `x86_64-unknown-none-elf` |
| `bare-arm64` | `aarch64-unknown-none-elf` |

### 原生编译优化

`build` 和 `run` 都支持下列选项。请把它们放在程序参数分隔符 `--` 之前。它们只影响 Native 构建，VM 字节码编译器会拒绝这些命令行选项。

| 选项 | 用途 |
|---|---|
| `-O0` | 尽量减少优化，便于排查问题。不会自动生成调试符号。 |
| `-O1` | 使用较轻量的优化流程。 |
| `-O2` | 优化常规应用的运行性能。发布构建可以从这一档开始测。 |
| `-O3` | 尝试更积极的优化，需实测速度和体积。 |
| `-Os`、`-Oz` | 优先缩小代码体积，`-Oz` 对体积的权重更高。 |
| `--cpu=generic` | 使用适合目标平台分发的通用指令集。 |
| `--cpu=native` | 使用本机 CPU 及指令集特性，要求目标平台与宿主一致。 |
| `--cpu=<name>` | 指定目标架构的 LLVM CPU 名称，例如 x86-64 上的 `znver4`。 |
| `--lto=off`、`--lto=thin`、`--lto=full` | 选择[链接时优化](../advanced/linking.md)，单独写 `--lto` 等价于 full。 |
| `--pgo-generate`、`--pgo-use=<file>` | 插入性能采集代码或使用合并后的 LLVM 性能数据。 |
| `--fast-math` | 允许重排、融合浮点运算，放宽对有符号零、NaN、无穷大的要求。 |
| `--strip` | 用 `llvm-strip` 移除可执行文件或动态库中的符号。调试时建议另存未裁剪的副本。 |
| `--opt-report` | 在 `<输出文件>.opt.yaml` 中记录 LLVM 对内联、向量化和循环展开的决策。 |

```sh
kinal run main.kn -O1 -- input.txt
kinal build main.kn -O2 --lto=thin -o app
kinal build main.kn -O3 --cpu=native --lto=full --opt-report -o app-local
kinal build main.kn -Oz --strip -o app-small
kinal build main.kn -O2 --emit ir -o main.ll
```

不指定选项时沿用原生代码生成流程，默认关闭 LTO。单独设置 CPU、快速浮点、PGO 或优化报告时，未指定等级则使用 O2。单独裁剪符号不会改变优化等级。显式等级也适用于 IR、汇编和目标文件输出。启用 LTO 时，等级控制链接前的优化。链接器还可能采用自己的优化策略，体积模式在链接时可映射到等级 2。O0 配合 LTO 时仍可清理不可达的平台分支。

从 Kinal 源码生成优化后的 LLVM IR 时，自举编译器会去掉 Clang 写在文件首行的临时路径注释。在同一工具链和相同选项下，仅改变输出目录或文件名不会引入这项差异。LLVM 源文件名和指令保持原样。

面向特定 CPU 生成的程序可能在其他机器上遇到不支持的指令。分发时请选用兼容的指令集。即使在 O3 下也需要显式开启快速浮点。代码依赖严格的 IEEE 浮点行为时请保持关闭。优化等级不会放宽 Kinal 的类型和边界检查。

报告记录单个模块的编译优化，不包括链接器的最终优化。没有匹配的决策时，文件可能为空。自举版 `kinal run` 会在当前目录写入 `kinal-run.opt.yaml`。需要稳定的报告文件名时，建议用单一源码入口并指定输出。可用 `--show-link` 检查工具参数，用 `--time` 测量构建各阶段的耗时。

在 macOS 上，SDK 从 LLVM 的安装目录调用工具，以便加载配套动态库。使用自定义的 LLVM 21 安装时，将 `KINAL_CLANG` 设为 Clang 的可执行路径，`KINAL_LLVM_BIN` 设为包含 `llvm-ar`、`llvm-strip` 和 `llvm-profdata` 的目录。

### 性能引导优化

PGO 适用于当前宿主上的 Native Hosted 可执行程序，需要配套的 LLVM 工具链、compiler-rt 性能采集库和 `llvm-profdata`。选择能代表实际使用情况的负载。在 Windows PowerShell 中，可将 SDK 及其 `linker/` 目录加入 PATH 后执行以下命令。

```powershell
kinal build main.kn -O2 --pgo-generate -o train.exe
$env:LLVM_PROFILE_FILE = "$PWD/workload.profraw"
.\train.exe
Remove-Item Env:LLVM_PROFILE_FILE
llvm-profdata merge workload.profraw -o workload.profdata
kinal build main.kn -O2 --pgo-use=workload.profdata -o app.exe
```

在 POSIX 上可用 `LLVM_PROFILE_FILE=workload.profraw ./train` 运行采集程序。测试多组负载时，分别保存原始数据，一并传给 `llvm-profdata merge`。采集和使用阶段建议保持源码、CPU、优化等级和 LTO 设置一致。代码变化后应重新采集。采集与使用互斥，均要求高于 O0 的优化等级。原始数据需合并后才能使用。

[项目配置](project-files.md) 可以保存这些设置。命令行参数优先，可用 `--no-fast-math`、`--no-strip`、`--no-opt-report`、`--no-pgo` 和 `--lto=off` 关闭项目中启用的选项。

### 链接选项

| 选项 | 说明 |
|------|------|
| `-L, --lib-dir <目录>` | 添加库搜索目录 |
| `-l, --lib <库名>` | 链接指定库 |
| `--link-file <文件>` | 链接指定目标文件 |
| `--link-root <目录>` | 添加链接根目录 |
| `--link-arg <参数>` | 传递额外参数给链接器 |
| `--link-script <脚本>` | 指定链接脚本（`.ld`） |
| `--linker <后端>` | 链接器后端：`lld`、`zig`、`msvc`；Windows／freestanding 默认 LLD，hosted Linux/macOS 优先 Zig |
| `--linker-path <路径>` | 指定链接器可执行文件路径 |
| `--lto[=off\|full\|thin]` | 链接时优化（默认 `off`） |
| `--crt <auto\|dynamic\|static>` | CRT 选择（默认 `auto`） |
| `--no-crt` | 不链接 C 运行时 |
| `--no-default-libs` | 不链接默认库 |
| `--show-link` | 显示链接命令 |
| `--show-link-search` | 显示库搜索路径 |

### 项目与包

| 选项 | 说明 |
|------|------|
| `--project <文件\|目录>` | 从 `kinal.knproj` 或旧项目清单构建 |
| `--profile <名称>` | 选择 `kinal.knproj` 中的 Profile |
| `--pkg-root <目录>` | 添加包搜索根目录 |
| `--stdpkg-root <目录>` | 覆盖标准包根目录 |

当 `--project` 传入目录时，`kinal` 会优先查找 `kinal.knproj`。如果没有显式传 `--profile`，则使用项目文件中的 `DefaultProfile`。

项目配置字段、路径规则、命令行覆盖与源码参与模式见[项目文件参考](project-files.md)。

### 前端选项

| 选项 | 说明 |
|------|------|
| `--strict-null` | 检查可空引用和确定赋值，默认关闭。详见[可空引用](../language/variables.md)。 |
| `--no-module-discovery` | 禁用自动模块发现 |
| `--keep-temps` | 保留中间文件 |

### 诊断

| 选项 | 说明 |
|------|------|
| `-h, --help` | 显示帮助信息 |
| `--color <auto\|always\|never>` | 颜色输出 |
| `--lang <en\|zh>` | 诊断语言 |
| `--locale-file <文件>` | 自定义本地化文件 |
| `--Werror` | 将警告视为错误 |
| `--warn-level <级别>` | 警告级别（`0` 禁用警告） |

### 开发者选项

| 选项 | 说明 |
|------|------|
| `--trace` | 打印编译阶段追踪 |
| `--time` | 打印编译阶段耗时 |
| `--dump-locale-en <文件>` | 导出英文本地化模板 JSON（供翻译使用） |

---

## 输入文件类型

`kinal build` 支持多种输入格式，可从不同阶段接入编译管线：

| 扩展名 | 说明 |
|--------|------|
| `.kn` / `.kinal` / `.fx` | 完整的前端编译 |
| `.ll` / `.s` / `.asm` | 从中间表示继续编译 |
| `.o` / `.obj` | 从目标文件继续链接 |
| `.knc` | 字节码，使用 `kinal vm run` 或 `kinal vm pack` |

---

## kinal run

支持与 `build` 相同的[原生编译优化](#原生编译优化)选项。

编译源文件为原生可执行文件并立即执行，执行完成后自动删除临时文件，适合快速迭代，体验类似 `go run`。

```
kinal run [选项] <文件.kn> [-- 程序参数...]
```

| 选项 | 说明 |
|------|------|
| `--strict-null` | 检查可空引用和确定赋值，默认关闭。详见[可空引用](../language/variables.md)。 |
| `--no-module-discovery` | 禁用源文件/模块自动发现 |
| `--project <文件\|目录>` | 从 `kinal.knproj` 或旧项目清单运行 |
| `--profile <名称>` | 选择 `kinal.knproj` 中的 Profile |
| `--pkg-root <目录>` | 添加本地包根目录 |
| `--stdpkg-root <目录>` | 覆盖官方 stdpkg 根目录 |
| `--keep-temps` | 执行完成后保留临时可执行文件 |
| `-L, --lib-dir <目录>` | 添加库搜索目录 |
| `-l, --lib <库名>` | 链接指定库 |
| `--link-file <文件>` | 链接指定目标文件或归档文件 |
| `--link-root <目录>` | 添加链接根目录 |
| `--link-arg <参数>` | 传递额外参数给链接器 |
| `--lang <en\|zh>` | 诊断语言 |
| `--locale-file <文件>` | 自定义本地化文件 |
| `--color <auto\|always\|never>` | 诊断颜色模式 |
| `--Werror` | 将警告视为错误 |
| `--warn-level <n>` | 警告级别（0 禁用警告） |

`kinal run` 在后台将源文件通过 LLVM 后端编译为临时原生可执行文件，执行后自动清理。`--` 之后的所有参数原样传递给被执行的程序。

> 如需执行 `.knc` 字节码，请改用 `kinal vm run`。

```bash
# 快速运行
kinal run main.kn

# 使用项目的默认 Profile 运行
kinal run --project .

# 传递程序参数
kinal run main.kn -- arg1 arg2

# 保留临时可执行文件以便调试
kinal run --keep-temps main.kn
```

---

## 常用工作流

### 开发调试

```bash
# 快速编译并运行（原生，类 go run）
kinal run main.kn

# 查看 LLVM IR
kinal build main.kn --emit ir --keep-temps
```

### 生产构建

```bash
# 优化构建，启用 LTO
kinal build main.kn -o app -O2 --lto=thin

# 静态库
kinal build mylib.kn --kind static -o libmylib.a

# 动态库
kinal build mylib.kn --kind shared -o libmylib.so
```

### 交叉编译

```bash
# 从 Linux 编译 Windows 可执行文件
kinal build --target win64 main.kn -o main.exe --linker zig

# 嵌入式裸机目标
kinal build --target bare-arm64 \
      --freestanding \
      --runtime none \
      --panic trap \
      main.kn -o firmware.elf
```

### 中文诊断

```bash
kinal build --lang zh main.kn
```

---

## VM / 包管理快速参考

```bash
# 字节码操作
kinal vm build main.kn -o main.knc
kinal vm build --project . --profile vm
kinal vm run main.kn                       # 或 main.knc
kinal vm pack main.kn -o myapp             # 独立可执行文件

# 包管理
kinal pkg build --manifest mylib/ -o mylib.klib
kinal pkg info mylib.klib
kinal pkg unpack mylib.klib -o output_dir/
```

> 详细选项参见 [kinal vm](vm.md) 和 [kinal pkg](packages.md)。

---

## 相关

- [kinal fmt](fmt.md) — 代码格式化
- [kinal vm](vm.md) — 字节码虚拟机操作
- [kinal pkg](packages.md) — 包管理
- [交叉编译](../advanced/cross-compilation.md) — 跨平台构建详解
- [链接](../advanced/linking.md) — 链接器配置
- [裸机开发](../advanced/freestanding.md) — 嵌入式/无操作系统环境
- [CLI 规范](cli-spec.md) — CLI 设计规范（开发者参考）
