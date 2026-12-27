# TDDriverController

使用 C++17 与原生 Win32 GUI 编写的极域 / 南京通用网络（`Nanjing Universal Networks Co.,Ltd` / TopDomain / Mythware）Windows x64 内核驱动（`TDKeybd.sys`、`TDNetFilter.sys`、`TDFileFilter.sys`）控制器。

> **声明**：本仓库**不包含**任何第三方闭源 `.sys` / `.dll` / `.exe` 二进制文件，仅包含开源控制端源代码，仅供合法的安全研究、互操作性分析与学习交流使用。

## 功能特性

- **驱动服务管理**：自动定位 `.sys`，支持 SCM 安装/更新、启动、停止、卸载（自动为 `TDFileFilter.sys` 写入 Minifilter `Instances` / `Altitude` 注册表项），内置「以管理员重启」入口。
- **键盘过滤 (`TDKeybd.sys`)**：连接 `\\.\TDKeybd`，开关 `Ctrl+Alt+Del` 拦截（IOCTL `0x220000`，始终发送 1 字节非空缓冲避免 BSOD）。
- **网络过滤 (`TDNetFilter.sys`)**：支持配置 `RedirectPort`（默认 `53176`）、`ProxyPid` 与本机 IPv4 `BypassIps`（IOCTL `0x120004`），内置本地拦截服务（HTTP 403 拦截页 + 命中计数）、域名→IPv4 解析、黑白名单/一键全禁上网（`0x120008`~`0x120018`）、IPv4 TCP:80 拦截自检按钮，以及可选的 `MasterHelper.exe` 共享内存/事件 IPC 通道。
- **文件过滤 (`TDFileFilter.sys`)**：连接 `\TDFileFilterPort`，支持盘符组 2/3 管控（关闭/全禁/只读/禁执行 `.exe`）、NT 重定向路径转换（`QueryDosDeviceW`）、`.exe` 校验和计算与应用规则表下发/清空（`VirtualLock` 锁页防护驱动 `DISPATCH_LEVEL` 解引用风险）。

## 本地构建

### MinGW-w64

```powershell
cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_CXX_COMPILER=D:/mingw/bin/g++.exe `
  -DCMAKE_RC_COMPILER=D:/mingw/bin/windres.exe `
  -S . -B build
cmake --build build
```

### MSVC (Visual Studio 2019/2022)

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

## CI/CD

工作流定义位于 [`.github/workflows/ci.yml`](.github/workflows/ci.yml)：

- 推送到 `main`、发起 Pull Request 或手动触发时，自动在 `windows-latest` 上执行 **MSVC (x64)** 与 **MinGW-w64 (x64)** 双构建，生成 SHA-256 校验文件并上传 Artifacts。
- 推送 `v*` 标签（例如 `git tag v1.0.0 && git push origin v1.0.0`）时，自动创建 GitHub Release 并附带两个平台构建的可执行文件及 SHA-256 校验和。

## 许可证

本项目基于 **[GNU General Public License v3.0 (GPL-3.0)](LICENSE)** 开源发布。
