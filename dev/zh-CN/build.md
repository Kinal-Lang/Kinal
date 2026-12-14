# 构建指南

开发分支以固定的 1.1.0 SDK 为自举起点，使用 `python x.py selfhost-bootstrap --stage0-bundle <sdk>` 构建 stage3 编译器。收敛检查和打包步骤见[发行流程](releasing.md)。下文中的 CMake 和 `x.py dist` 命令也用于维护 C 工具链。

## 前置依赖

- Python 3.10+
- CMake 3.20+
- Ninja
- LLVM/Clang 工具链（通过 `python x.py fetch llvm-prebuilt` 获取）
- Zig（用于构建目标平台运行时，通过 `python x.py fetch zig-prebuilt` 获取）
- `PATH` 中的 OpenSSL 命令行工具，用于 HTTPS 测试夹具（兼容 OpenSSL 1.1.1/3.x 命令语法）

HTTPS 测试在运行时生成新的 localhost 证书和私钥，证书有效期为一天。
生成的文件仅保存在私有临时目录中，并在夹具开始提供请求前删除。
OpenSSL 缺失或执行失败会导致测试失败，不会跳过测试；不会修改系统信任库。
运行 `python -m unittest discover -s tests -p test_request_https_fixture.py`
可执行不依赖编译器的夹具检查。Python TLS 客户端验证证书信任以及
localhost/127.0.0.1 身份；这不会改变
[IO.Request](../../docs/zh-CN/stdlib/request.md) 已说明的对端证书验证限制。

Linux 上，LLVM 引导脚本会在需要时，用官方归档中的静态组件生成
`libLLVM.so`。这需要主机的 C++ 开发工具链及 LLVM 的系统依赖（例如 zlib、
zstd、libxml2）。共享库构建采用原子替换；链接失败会直接报错，不会将不完整
的工具链标记为可用。也可以通过 `LLVM_DIR` 选择完整的系统 LLVM 安装。

在 Intel Mac 上，安装 Homebrew 后运行 `python3 infra/scripts/install_macos_llvm.py`。脚本会校验 LLVM 和 lld 21.1.8 的 Intel 预编译包，再交给 Homebrew 安装。Apple Silicon 使用 `brew install llvm@21 lld@21`。

## 构建 SDK 编译器

在 Kinal 仓库旁检出 [Kinal-ThirdParty](https://github.com/Kinal-Lang/Kinal-ThirdParty)，提交号与 `.github/workflows/ci.yml` 的检出步骤保持一致。自举过程用到其中的 LLVM 清单、cJSON、CivetWeb，并通过 Zig 构建各目标平台的运行时对象。

从[指定版本](https://github.com/Kinal-Lang/Kinal/releases/tag/v1.1.0)下载对应平台的 ZIP 和 `SHA256SUMS-<host>.txt`，放入 `seed-download` 目录。以下示例适用于 Windows x64。请按主机替换平台名，解压目标目录应尚未创建。

```sh
python -m infra.scripts.selfhost_release extract-seed seed-download v1.1.0 win-x64 out/selfhost/stage0-host
python x.py selfhost-bootstrap --stage0-bundle out/selfhost/stage0-host --max-stage 3
```

第一条命令验证归档校验和与主机架构。第二条命令依次构建三代编译器并生成 `out/selfhost/bootstrap-report.json`。接下来可以用 [stage1 和 stage3 运行回归测试](testing.md)。

编译器工程的三代构建都使用 `Optimization = O2`，Windows x64 的 stage2 和 stage3 还启用完整 LTO。以上设置只影响编译器自身，用户工程的优化级别仍由各自的配置和命令行决定。

自举收敛后，运行 `python -m infra.scripts.selfhost_release build-lsp` 将 Kinal 语言服务器与诊断语言包放入 stage3 目录。配置和测试见[语言服务器指南](language-server.md)。

## C 维护工具链命令

```bash
# 检查环境
python x.py doctor

# 开发构建（Debug）
python x.py dev

# 发布构建
python x.py dev --release

# 运行测试
python x.py test

# 构建 C 维护版本的发布包
python x.py dist
```

## 构建产物

| 路径 | 说明 |
|------|------|
| `out/selfhost/stage3/` | 自举收敛后的 SDK 编译器与 KinalVM |
| `out/build/host-debug/` | CMake 构建目录 |
| `out/stage/host-debug/` | 分阶段产物（编译器 + VM + 运行时） |
| `artifacts/release/` | 发布包 |

## 版本号

根目录 `VERSION` 分别记录编译器与 VM 的版本。使用 `python -m infra.scripts.x.compiler_metadata` 重新生成 `apps/kinal-selfhost/src/IO/Kinal/Compiler/Core/BuildInfo.kn`，用 `--check` 验证版本是否一致。CMake 在配置阶段读取它，并在构建目录中生成 `generated/kn/version.h`。

KinalVM 通过生成的 `apps/kinalvm/src/IO/Kinal/VM/BuildInfo.kn` Unit 嵌入
`kinalvm` 组件版本。该文件纳入版本控制，保证全新检出可直接使用引导编译器
构建源码或项目。修改 `VERSION` 后，运行
`python -m infra.scripts.x.vm_metadata` 重新生成；使用
`python -m infra.scripts.x.vm_metadata --check` 检查同步状态。C 和自举 VM
构建流程也会自动刷新此文件。发行包包含对应的根目录 `VERSION` 文件。

`apps/kinalvm/kinal.knproj` 和 `apps/kinalvm/windows.knproj` 中的 Native 配置使用
`Optimization = O2` 优化解释器本身。`vm` 配置生成可移植的 KNC，不带 Native 优化选项。

详见 [releasing.md](releasing.md)。

## 选择与核对 C 工具链

C 维护命令构建参考编译器、配套语言服务器和 KinalVM。当前 hosted workflow 使用 LLVM 21。选择系统 LLVM 时，将 LLVM_DIR 指向对应 CMake 包目录，并确保 clang、库与目标依赖匹配；不要静默混用另一主版本的 llvm-config／clang。

```bash
python x.py status
python x.py status --json
python -m infra.scripts.x.vm_metadata --check
```

out/stage/host-release 是 Debug 对应的 Release 暂存目录。PATH 还有其他安装时，应显式使用该目录工具验证。`python x.py test --release --build` 会先构建；独立 Python VM fixture 仍需设置匹配的 KINAL_VM_PATH，见[测试指南](testing.md)。

原生跨编译仅有 target triple 不等于完整 SDK，仍需要目标 CRT／系统库、兼容包资产、启动文件和链接器。保留暂存目录结构，以便发现 LLVM、链接器、运行时与 stdpkg。python x.py dist 打包主机 Release，不存在 x.py release 命令。
