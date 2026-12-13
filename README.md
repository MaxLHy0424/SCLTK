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

- **退出 SCLTK**\
  `< 退出`
- **查看 SCLTK 信息**\
  `> 关于`

## 3 工具箱

- **返回上一级页面**\
`< 返回`

**快捷工具：**

- **在 SCLTK 窗口内启动命令提示符（可通过输入 `exit` 退出）**\
`> 启动命令提示符`
- **重启资源管理器**\
`> 重启资源管理器`
- **注销当前用户账户**\
`> 注销当前用户账户`
- **恢复被恶意篡改的部分操作系统设置**\
`> 恢复操作系统设置`
- **重置网络代理，重置防火墙规则，重置 Hosts，刷新 DNS，重启网络适配器**\
`> 修复网络访问`
- **删除 “学生机房管理助手” 的密码、配置、自启动项**\
`> 重置 学生机房管理助手 配置`
- **重置 Google Chrome、Microsoft Edge、Mozilla Firefox 的管理策略**\
`> 重置 Chrome & Edge & Firefox 管理策略`

## 4 破解/恢复

- **破解电子教室软件**\
  `[ 破解 (点击切换) ]`
- **恢复电子教室软件**\
  `[ 恢复 (点击切换) ]`

根据提示点击对应控件即可切换破解/恢复。

每个电子教室软件有独立的破解/恢复选项，可根据需求执行。可以通过点击 `> * 全部执行 *` 一次性执行所有内建规则。

# ❓ 常见问题

## 有时 SCLTK 窗口内的项目无法点击

通常，这是由于电子教室软件置顶窗口和 SCLTK 发生冲突导致的。这时，可以尝试按下 Win + D 返回桌面，再次尝试点击。

## SCLTK 使用内建规则破解不起作用

请尝试使用最新版本的 SCLTK 进行破解，如果仍不起作用，可能是因为内建规则已失效。如果条件允许，请尽快上报。

## SCLTK 无法终止某些进程

由于成本及安全原因，SCLTK 只使用了用户态 Windows API，对于受驱动程序保护的进程可能无法终止。可以通过 ARK（Anti-Rootkit）工具来终止这些进程。

# 🛠️ 二次开发

## 一键初始化（推荐）

使用 git 克隆本仓库后，请先按 [msys2 官方文档](https://www.msys2.org) 安装 msys2（默认目录 `C:\msys64`），然后在仓库根目录打开终端（PowerShell 7 或 Windows PowerShell 5.1 均可），执行：

```pwsh
pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1
```

脚本会自动完成：

1. 探测本机已安装的 [msys2](https://www.msys2.org)（需预先安装，见下方说明）；
2. 将 msys2 的 `ucrt64\bin`、`usr\bin` 加入当前会话与用户 `PATH`；
3. 通过 `pacman` 安装 / 更新全部构建依赖（清单维护于 `cmake\toolchain-packages.txt`）；
4. 使用 CMake 预设配置构建目录；
5. 生成并同步 `compile_commands.json` 到仓库根目录；
6. 询问是否立即编译（可用参数跳过）。

脚本可以反复运行，用于修复环境或更新工具链，常用参数如下：

| 参数                                                     | 说明                                             |
| -------------------------------------------------------- | ------------------------------------------------ |
| `-Preset <debug\|release\|debug-ccache\|release-ccache>` | 选择构建预设，默认 `debug`                       |
| `-Build` / `-NoBuild`                                    | 强制编译 / 跳过编译，不再询问                    |
| `-SkipToolchain`                                         | 跳过 `pacman` 安装步骤（仅配置与生成编译数据库） |
| `-Msys2Root <目录>`                                      | 指定 msys2 的安装位置（非默认目录时必须提供）    |
| `-NoPersistPath`                                         | 不写入用户 `PATH`，仅影响当前会话                |
| `-NonInteractive`                                        | 全程不询问（未指定 `-Build` 时不编译）           |

> [!NOTE]
> 即便您已经安装了 SCLTK 所需的工具链和依赖库，也建议定期运行本脚本，因为 SCLTK 的开发总是使用最新的工具链和依赖库。

## 手动构建

只需安装 / 更新工具链时：

```pwsh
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

> [!TIP]
> 频繁增量编译时，可改用 `debug-ccache` / `release-ccache` 预设启用 `ccache` 编译缓存。
> 编译缓存默认关闭，以保证 `compile_commands.json` 中的命令与真实编译器一致。
> 若环境中已安装 `gdb`，也可在 VS Code 中直接使用 “Debug SCLTK” 调试配置。

> [!NOTE]
> 构建时会自动导出 `compile_commands.json`（位于 `build\<preset>\` 下），并同步一份到仓库根目录，可供 clangd / clice 及其他语言工具链使用。

> [!WARNING]
> 本仓库下所有源代码文件均以 UTF-8 编码保存，如果使用其他文本编码保存源代码文件，可能导致非 ASCII 字符变成乱码。

## ❤️ 致谢

- [lzh173](https://github.com/lzh173)；
- [CLRA-org](https://github.com/CLRA-org)。
