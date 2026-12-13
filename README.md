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

首先，请确保您已经安装了 [msys2](https://www.msys2.org)，并在 [msys2](https://www.msys2.org) 已安装软件包 `cmake`、`ninja` 和 `git`，[msys2](https://www.msys2.org) 的 `ucrt64`、`msys` 环境应当添加到环境变量中。

然后，使用 git 克隆本仓库到本地。

接下来，在仓库本地目录下打开终端（不是 [msys2](https://www.msys2.org) 的），执行：

```pwsh
cmake -P .\cmake\InstallToolchain.cmake
```

脚本将会自动安装工具链和依赖库。

> [!NOTE]
> 即便您已经安装了 SCLTK 所需的工具链和依赖库，也务必使用上面的命令，因为 SCLTK 的开发总是使用最新的工具链和依赖库。

构建可使用：

```pwsh
cmake --preset debug
cmake --build --preset debug
```

```pwsh
cmake --preset release
cmake --build --preset release
```

构建产物位于 `build\debug\__debug__.exe` 与 `build\release\SCLTK.exe`。

> [!NOTE]
> 构建默认导出 `compile_commands.json`（位于 `build\<preset>\` 下），可供 clangd 及其他语言工具链使用。

> [!WARNING]
> 本仓库下所有源代码文件均以 UTF-8 编码保存，如果使用其他文本编码保存源代码文件，可能导致非 ASCII 字符变成乱码。

## ❤️ 致谢

- [lzh173](https://github.com/lzh173)；
- [CLRA-org](https://github.com/CLRA-org)。
