# Kinal 语言服务器

1.2 开发分支从 [apps/kinal-lsp](../../apps/kinal-lsp/kinal.knproj) 构建 `kinal-lsp-server`。编辑器仍通过标准输入输出与同名程序通信。Kinal 1.1.0 发行包提供的是上一版 C++ 语言服务器。

## 构建与验证

先按[构建指南](build.md)完成三阶段自举，再在仓库根目录执行以下命令。

```sh
python -m infra.scripts.selfhost_release build-lsp
python tests/lsp/run_lsp_tests.py --profile bounded --out-dir out/lsp-tests
python tests/lsp/check_editor.py --server out/selfhost/stage3/kinal-lsp-server --expected-version 1.2.0
```

Windows 上给可执行文件加上 `.exe` 后缀。把编辑器的服务器路径指向该文件，或使用完整 SDK。请保留配套的标准包和 `locales` 目录。语言服务器工程排除了编译驱动入口和代码生成模块，运行时不需要加载 LLVM。`apps/kinal-lsp/server` 下独立的 CMake 目标仍为旧工具构建 C++ 参考实现。

`bounded` 覆盖 650 个生成单元和 360 次编辑。`--profile soak` 把规模扩大到 1,200 个单元和 1,600 次编辑。[编辑基准](../../benchmarks/README.md#editor-diagnostics-and-completion)分别测量前一次诊断排队时的补全、空闲补全和诊断耗时。SDK 打包流程会解压归档，使用小型示例、编译器和语言服务器自身的工程，检查补全、定义跳转和未保存编辑后的诊断恢复。

## 工程与未保存文档

服务器读取最近的 `kinal.knproj`，依次尝试 `Lsp.Profile`、`DefaultProfile` 和首个声明的配置。所选配置决定目标平台与后端。显式指定 `Source.Sets` 时，`Lsp.ExtraSets` 会额外加入源码集。省略 `Sets` 或写成 `Sets = [];` 时已选中全部已声明的源码集。包解析使用所选配置固定的版本。详细规则见[项目文件](../../docs/zh-CN/cli/project-files.md)。

已打开的源码和项目文件以编辑器中的内容为准。启用 `StrictProjectScope` 后，选定范围之外的文件单独检查。项目扫描检查整个工程，交互诊断则根据工程内的声明检查当前文档。补全、悬停与跳转保留泛型实例化前的声明位置，可以从调用处回到源码。

依赖包中的错误可能导致编译器无法检查用户代码。服务器会在当前文档上显示首个依赖错误，扫描整个工程时则标在项目文件上。诊断附带包源码中的原始位置。

同一单元、同一所属类型下的同名重载作为一组查找引用和重命名。重命名导入别名只修改当前文件中的别名和引用。如果重命名会让未限定的引用指向局部变量或参数，服务器会拒绝修改。显式指定了接收者的 `row.Count` 与局部变量 `Count` 可以同名。库源码只读。跨文件修改可先在客户端中预览。

## 协议与缓存

- 行列从零开始，列按 UTF-16 代码单元计数。服务器将其换算为编译器使用的 UTF-8 字节位置。一批修改按顺序应用。范围无效、切开代理对或版本过期时，整批修改都不会写入缓冲区。
- 客户端协商 `experimental.kinalDeferredDiagnostics` 后，可在 `textDocument/didChange` 中传入 `kinalDeferDiagnostics: true`，再发送带 `uri` 和 `version` 的 `kinal/validateDocument` 通知，验证最新版内容。省略标记时立即诊断。
- 客户端协商 `experimental.kinalProjectDiagnostics` 后，可向 `kinal/projectDiagnostics` 请求传入项目文件的 `uri`，获取项目文件及受检源码的诊断结果。
- 语义标记增量基于同一文档上次返回的结果。结果 ID 不匹配时返回全量数据。`kinal/stdlibText` 根据服务器提供的虚拟模块标识返回库源码。
- 导入关系未变时可以复用其他单元的只读词法结果。代码变化会重新绑定。仅注释或空白变化且原先没有诊断时，可以复用空的诊断结果。对行敏感的 `Unsafe Alias` 需要重新分析。
