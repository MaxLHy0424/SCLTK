<#
.SYNOPSIS
    SCLTK 构建脚本（可重复运行）。

.DESCRIPTION
    默认执行构建：定位 MSYS2 → 准备 PATH → 校验构建工具 → 配置 → 构建。
    构建不会安装 / 更新工具链，也不会改写仓库根目录的 compile_commands.json。

    其它命令：
        pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain
            安装 / 更新 MSYS2 工具链。
        pwsh -ExecutionPolicy Bypass -File .\build.ps1 compile-db
            按 Release 参数生成并同步 compile_commands.json 到仓库根目录。

    MSYS2 需预先安装。

.PARAMETER Command
    build（默认）配置并构建；toolchain 安装 / 更新 MSYS2 工具链；
    compile-db 生成仓库根目录的 compile_commands.json。

.PARAMETER Preset
    构建预设，默认 debug。可选 debug / release。仅对 build 命令生效，
    compile-db 固定使用 Release 参数。

.PARAMETER Msys2Root
    MSYS2 安装目录，省略时自动探测。

.PARAMETER NoPersistPath
    不把 MSYS2 目录写入用户 PATH，仅影响当前会话。

.PARAMETER NoBuild
    只配置构建目录，不编译。

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\build.ps1

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\build.ps1 compile-db

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain -NoPersistPath

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\build.ps1 -Preset release -NoBuild

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\build.ps1 -Msys2Root C:\msys64
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('build', 'toolchain', 'compile-db')]
    [string]$Command = 'build',
    [ValidateSet('debug', 'release')]
    [string]$Preset = 'debug',
    [string]$Msys2Root,
    [switch]$NoPersistPath,
    [switch]$NoBuild
)

$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding = [System.Text.Encoding]::UTF8

$script:RepoRoot = $PSScriptRoot
$script:Step = 0

function Write-Step {
    param([string]$Message)
    $script:Step++
    Write-Host ("`n[{0}] {1}" -f $script:Step, $Message) -ForegroundColor Cyan
}

function Write-Note {
    param([string]$Message, [string]$Color = 'Gray')
    Write-Host ("     " + $Message) -ForegroundColor $Color
}

function Test-Msys2Root {
    param([string]$Directory)
    return $Directory -and (Test-Path -LiteralPath (Join-Path $Directory 'usr\bin\pacman.exe'))
}

function Get-Msys2Root {
    $candidates = @($Msys2Root, $env:MSYS2_ROOT, $env:MSYS2_ROOT_DIR)

    $pacman = Get-Command pacman -ErrorAction SilentlyContinue
    if ($pacman) {
        # <root>\usr\bin\pacman.exe -> <root>
        $candidates += Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $pacman.Source))
    }

    foreach ($key in 'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall') {
        foreach ($entry in Get-ChildItem -LiteralPath $key -ErrorAction SilentlyContinue) {
            $install = Get-ItemProperty -LiteralPath $entry.PSPath -ErrorAction SilentlyContinue
            if ($install.DisplayName -notlike 'MSYS2*') { continue }
            $candidates += $install.InstallLocation
            if ($install.UninstallString -match '"?([A-Za-z]:\\[^"]+)\\uninstall\.exe') {
                $candidates += $Matches[1]
            }
        }
    }

    $candidates += 'C:\msys64', 'C:\msys2', 'C:\tools\msys64', (Join-Path $env:LOCALAPPDATA 'msys64')
    foreach ($candidate in $candidates) {
        if (Test-Msys2Root $candidate) { return (Resolve-Path -LiteralPath $candidate).Path }
    }
    return $null
}

function Add-ToPath {
    param([string]$Directory, [switch]$Persist)

    if (@($env:PATH -split ';') -notcontains $Directory) {
        $env:PATH = $Directory + ';' + $env:PATH
    }
    if (-not $Persist) { return }

    $userPath = @([Environment]::GetEnvironmentVariable('Path', 'User') -split ';' | Where-Object { $_ })
    if ($userPath -notcontains $Directory) {
        [Environment]::SetEnvironmentVariable('Path', (@($userPath) + $Directory) -join ';', 'User')
        Write-Note ("已写入用户 PATH：{0}" -f $Directory)
    }
}

function Invoke-CMake {
    param([string[]]$Arguments, [string]$Message)

    & cmake @Arguments | Out-Host
    if ($LASTEXITCODE -ne 0) {
        throw ("{0}（退出码 {1}）。" -f $Message, $LASTEXITCODE)
    }
}

function Invoke-ToolchainInstall {
    Write-Step '安装 / 更新 MSYS2 工具链'
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
        throw @"
未找到 cmake，无法执行工具链安装。请先在 MSYS2 中安装 cmake：

  pacman -S --needed mingw-w64-ucrt-x86_64-cmake

安装后重新运行：pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain
"@
    }
    Invoke-CMake -Arguments @('-P', (Join-Path $script:RepoRoot 'cmake\InstallToolchain.cmake')) -Message '工具链安装失败'
    Write-Note '工具链已就绪' 'Green'
}

function Invoke-CompileDatabase {
    # clangd / clice 只在源码旁（仓库根目录）查找 compile_commands.json。
    # 数据库固定按 Release 参数生成：宏定义与编译选项始终与发布构建一致，
    # 并关闭 UPX，避免只生成数据库时还要求安装压缩工具。
    $buildDir = Join-Path $script:RepoRoot 'build\compdb'
    $source = Join-Path $buildDir 'compile_commands.json'
    $target = Join-Path $script:RepoRoot 'compile_commands.json'

    Write-Step '配置编译数据库目录（Release 参数，关闭 UPX）'
    Invoke-CMake -Arguments @('--preset', 'release', '-B', $buildDir, '-DSCLTK_ENABLE_UPX=OFF') -Message 'CMake 配置失败'

    if (-not (Test-Path -LiteralPath $source)) {
        throw ("未生成编译数据库：{0}" -f $source)
    }

    Write-Step ("同步到仓库根目录（{0}）" -f $target)
    # 内容未变化时不改写根目录文件，避免语言服务因时间戳变化而重复索引。
    if ((Test-Path -LiteralPath $target) -and
        (Get-FileHash -LiteralPath $source).Hash -eq (Get-FileHash -LiteralPath $target).Hash) {
        Write-Note '内容未变化，无需更新'
    }
    else {
        Copy-Item -LiteralPath $source -Destination $target -Force
    }

    $count = @((Get-Content -LiteralPath $target -Raw -Encoding UTF8 | ConvertFrom-Json)).Count
    Write-Note ("{0}（{1} 个编译单元）" -f $target, $count) 'Green'
}

Push-Location $script:RepoRoot
try {
    switch ($Command) {
        'toolchain' { Write-Host ("SCLTK 工具链维护，仓库 {0}" -f $script:RepoRoot) -ForegroundColor Cyan }
        'compile-db' { Write-Host ("SCLTK 编译数据库，仓库 {0}" -f $script:RepoRoot) -ForegroundColor Cyan }
        default { Write-Host ("SCLTK 构建：预设 {0}，仓库 {1}" -f $Preset, $script:RepoRoot) -ForegroundColor Cyan }
    }

    Write-Step '检查仓库结构'
    foreach ($required in 'CMakeLists.txt', 'CMakePresets.json', 'cmake\toolchain-packages.txt') {
        if (-not (Test-Path -LiteralPath (Join-Path $script:RepoRoot $required))) {
            throw ("当前目录不是完整的 SCLTK 仓库，缺少：{0}" -f $required)
        }
    }
    Write-Note '仓库结构正常' 'Green'

    Write-Step '定位 MSYS2'
    $msys2 = Get-Msys2Root
    if (-not $msys2) {
        throw @"
未找到 MSYS2。请先安装后重新运行本脚本：

  1. 从 https://www.msys2.org 下载并安装 MSYS2（默认 C:\msys64）；
  2. 重新打开终端，再次运行：pwsh -ExecutionPolicy Bypass -File .\build.ps1。

若 MSYS2 安装在非默认位置，可用 -Msys2Root <安装目录> 指定。
"@
    }
    Write-Note $msys2 'Green'

    Write-Step '准备 PATH'
    foreach ($directory in (Join-Path $msys2 'ucrt64\bin'), (Join-Path $msys2 'usr\bin')) {
        Add-ToPath $directory -Persist:(-not $NoPersistPath)
        Write-Note $directory
    }

    if ($Command -eq 'toolchain') {
        Invoke-ToolchainInstall
        Write-Host "`n工具链流程完成。" -ForegroundColor Green
        return
    }

    Write-Step '校验构建工具'
    $tools = 'g++', 'cmake', 'ninja', 'windres', 'ccache', 'ld.lld'
    # upx 只在 Release 构建中压缩产物；compile-db 关闭了 UPX。
    if ($Command -eq 'build' -and $Preset -like 'release*') { $tools += 'upx' }

    $missing = @()
    foreach ($tool in $tools) {
        $resolved = (Get-Command $tool -ErrorAction SilentlyContinue).Source
        if ($resolved) { Write-Note ("{0,-8} {1}" -f $tool, $resolved) 'Green' }
        else { $missing += $tool }
    }
    if ($missing) {
        throw @"
缺少必需工具：$($missing -join ', ')。

构建不会自动安装 / 更新工具链，请先运行：
  pwsh -ExecutionPolicy Bypass -File .\build.ps1 toolchain
"@
    }

    if ($Command -eq 'compile-db') {
        Invoke-CompileDatabase
        Write-Host "`n编译数据库流程完成。" -ForegroundColor Green
        return
    }

    Write-Step ("配置构建目录（cmake --preset {0}）" -f $Preset)
    Invoke-CMake -Arguments @('--preset', $Preset) -Message 'CMake 配置失败'

    if ($NoBuild) {
        Write-Step '跳过编译（-NoBuild）'
    }
    else {
        Write-Step ("构建（cmake --build --preset {0}）" -f $Preset)
        Invoke-CMake -Arguments @('--build', '--preset', $Preset) -Message '构建失败'

        $artifact = Join-Path $script:RepoRoot ("build\{0}\{1}" -f $Preset,
            $(if ($Preset -like 'debug*') { '__debug__.exe' } else { 'SCLTK.exe' }))
        if (Test-Path -LiteralPath $artifact) {
            $size = (Get-Item -LiteralPath $artifact).Length / 1KB
            Write-Note ("产物：{0}（{1:N1} KiB）" -f $artifact, $size) 'Green'
        }
    }

    Write-Host "`n构建流程完成。" -ForegroundColor Green
}
catch {
    Write-Host ("`n[失败] " + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
finally {
    Pop-Location
}
