# ✨ Intro

<div align="center">

**Student Computer Lab Toolkit**\
**轻松破解电子教室软件，基于 Modern C++**

**已加入 [“机房抗联”](https://clra.woen.pics)**

</div>

> [!IMPORTANT]
> 本分支为 SCLTK 下一个主要更新的实验性分支。

> [!IMPORTANT]
> SCLTK 仅适用于 Microsoft Windows。

# 📦 获取

可从下列页面中获取 SCLTK：

- [本仓库发行版页面](https://github.com/MaxLHy0424/SCLTK/releases)；
- [SCLTK 下载站](https://scltk.maxlhy0424.is-a.dev)。

# 📖 使用指南

## 0 开始之前

**使用 SCLTK 时建议关闭防病毒软件。若 SCLTK 被报为恶意软件，请在防病毒软件中添加排除项。**

**请勿使用 SCLTK 扰乱课堂纪律，造成的后果与开发者无关。**

## 1 启动

SCLTK 的发行版文件名为 `SCLTK.exe`，支持的 Windows 如下：

| 项目  | Windows 版本                                       | Windows 架构 |
| ----- | -------------------------------------------------- | ------------ |
| SCLTK | Windows 7/8/8.1（需安装 KB2999226），Windows 10/11 | 64 位        |

## 2 常规操作

SCLTK 启动后进入文本命令终端，显示主页并等待输入命令。输入 `help`（或 `?`）可随时重新查看主页与可用命令。

- **退出 SCLTK**\
  `exit`（或 `quit`）
- **查看 SCLTK 信息**\
  `about`
- **查看工具箱命令**\
  `toolkit`

## 3 工具箱

输入 `toolkit` 可查看工具箱命令，也可以直接输入下列命令（或使用 `toolkit <命令>`）：

- **启动命令提示符（可通过输入 `exit` 退出）**\
  `cmd`
- **重启资源管理器**\
  `restart-explorer`
- **注销当前用户账户**\
  `logoff`
- **恢复被恶意篡改的部分操作系统设置**\
  `restore-os`
- **重置网络代理，重置防火墙规则，重置 Hosts，刷新 DNS，重启网络适配器**\
  `fix-network`
- **删除 “学生机房管理助手” 的密码、配置、自启动项**\
  `reset-jfglzs`
- **重置 Google Chrome、Microsoft Edge、Mozilla Firefox 的管理策略**\
  `reset-browser-policy`

## 4 破解/恢复

- **破解电子教室软件**\
  `crack [规则]`
- **恢复电子教室软件**\
  `restore [规则]`

不指定规则时（例如直接输入 `crack` 或 `restore`）会一次性执行所有内建规则；指定规则时仅执行对应规则。可用规则标识如下：

| 规则标识    | 电子教室软件           |
| ----------- | ---------------------- |
| `cbms`      | 海米计算机批量维护系统 |
| `jfglzs`    | 学生机房管理助手       |
| `myclass`   | 极域电子教室           |
| `lenovo`    | 联想智能云教室         |
| `redspider` | 红蜘蛛多媒体网络教室   |
| `gakataka`  | 伽卡他卡电子教室       |
| `ruijie`    | 锐捷云教室             |
| `lingbo`    | 凌波网络教室           |
| `chuanqi`   | 传奇电子教室           |
| `guanbao`   | 管鲍电子教室 & GZYZ    |
| `weeback`   | WeeBack                |
| `veyon`     | Veyon                  |
| `workwin`   | WorkWin                |

例如，`crack veyon` 仅破解 Veyon，`restore cbms` 仅恢复海米计算机批量维护系统。

# ❓ 常见问题

## SCLTK 使用内建规则破解不起作用

请尝试使用最新版本的 SCLTK 进行破解，如果仍不起作用，可能是因为内建规则已失效。如果条件允许，请尽快上报。

## SCLTK 无法终止某些进程

由于成本及安全原因，SCLTK 只使用了用户态 Windows API，对于受驱动程序保护的进程可能无法终止。可以通过 ARK（Anti-Rootkit）工具来终止这些进程。

# 🛠️ 二次开发

## 一键构建（推荐）

使用 git 克隆本仓库后，请先按 [msys2 官方文档](https://www.msys2.org) 安装 msys2（默认目录 `C:\msys64`），然后在仓库根目录打开终端（PowerShell 7 或 Windows PowerShell 5.1 均可），执行：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\build.ps1
```

脚本会自动完成：

1. 探测本机已安装的 [msys2](https://www.msys2.org)（需预先安装，见下方说明）；
2. 将 msys2 的 `ucrt64\bin`、`usr\bin` 加入当前会话与用户 `PATH`；
3. 使用 CMake 预设配置构建目录；
4. 编译并输出产物。

构建不会安装或更新工具链；首次构建前请先安装构建依赖：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain
```

该命令通过 `pacman` 安装 / 更新全部构建依赖（清单维护于 `cmake\toolchain-packages.txt`），可以反复运行。如需最新的工具链，定期执行此命令即可。

编辑器使用的 `compile_commands.json` 由单独的 `compile-db` 命令生成：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\build.ps1 compile-db
```

该命令按 Release 参数配置 `build\compdb`，并把其中的 `compile_commands.json` 同步到仓库根目录。

脚本可以反复运行，常用参数如下：

| 参数                       | 说明                                             |
| -------------------------- | ------------------------------------------------ |
| `toolchain`                | 作为首个参数时安装 / 更新工具链，不执行构建      |
| `compile-db`               | 作为首个参数时生成并同步 `compile_commands.json` |
| `-Preset <debug\|release>` | 选择构建预设，默认 `debug`（仅对构建生效）       |
| `-NoBuild`                 | 仅配置构建目录，不编译                           |
| `-Msys2Root <目录>`        | 指定 msys2 的安装位置（非默认目录时必须提供）    |
| `-NoPersistPath`           | 不写入用户 `PATH`，仅影响当前会话                |

> [!NOTE]
> 即便您已经安装了 SCLTK 所需的工具链和依赖库，也建议定期运行 `build.ps1 toolchain`，因为 SCLTK 的开发总是使用最新的工具链和依赖库。

## 手动构建

只需安装 / 更新工具链时：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain
# 或直接使用 CMake：
cmake -P .\cmake\InstallToolchain.cmake
```

构建可使用：

```pwsh
cmake --preset debug
cmake --build --preset debug
```

```pwsh
cmake --preset release
cmake --build --preset release
```

也可以一步完成配置与构建：

```pwsh
cmake --workflow --preset debug
```

构建产物位于 `build\debug\__debug__.exe` 与 `build\release\SCLTK.exe`。

生成根目录的编译数据库：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\build.ps1 compile-db
```

> [!TIP]
> Debug / Release 预设始终使用 `ccache` 编译缓存，Debug 与 Release 会各自复用对应的目标文件。
> 若环境中已安装 `gdb`，也可在 VS Code 中直接使用 “Debug SCLTK” 调试配置。

> [!NOTE]
> 构建时会自动导出 `compile_commands.json`（位于 `build\<preset>\` 下，仅供该构建目录使用）。仓库根目录的副本（供 clangd / clice 使用）只由 `build.ps1 compile-db` 生成：它固定采用 Release 参数并关闭 UPX，因此宏定义与编译选项始终与发布构建一致，clangd / clice 解析出的条件编译分支不会退回 Debug。

> [!WARNING]
> 本仓库下所有源代码文件均以 UTF-8 编码保存，如果使用其他文本编码保存源代码文件，可能导致非 ASCII 字符变成乱码。

## ❤️ 致谢

- [lzh173](https://github.com/lzh173)；
- [CLRA-org](https://github.com/CLRA-org)。
