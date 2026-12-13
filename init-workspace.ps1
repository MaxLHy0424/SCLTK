<#
.SYNOPSIS
    SCLTK 工作区初始化脚本（可重复运行）。

.DESCRIPTION
    自动完成以下工作：
      1. 探测本机已安装的 MSYS2（SCLTK 使用的 UCRT64 工具链来源，需预先安装）；
      2. 通过 pacman 安装或更新构建所需的软件包（cmake / ninja / gcc / lld / upx / ccache 等）；
      3. 把 MSYS2 的 ucrt64\bin 与 usr\bin 加入当前会话和用户 PATH；
      4. 使用 CMake 预设配置构建目录；
      5. 生成并同步 compile_commands.json 到仓库根目录（供 clangd / clice 使用）；
      6. 视需要编译项目。

    脚本完全幂等：已安装的软件包、已配置的构建目录都会被跳过或增量更新，
    因此可以随时重复运行以修复环境或更新工具链。

.PARAMETER Preset
    构建预设，默认 debug。
    debug / release 使用常规工具链；debug-ccache / release-ccache 额外启用 ccache 编译缓存。

.PARAMETER Msys2Root
    本机 MSYS2 的根目录（例如 C:\msys64）。省略时自动探测。

.PARAMETER Build
    配置完成后立即编译。

.PARAMETER NoBuild
    配置完成后不编译，也不询问。

.PARAMETER SkipToolchain
    跳过 pacman 安装 / 更新步骤，仅做配置与编译数据库生成。

.PARAMETER NoPersistPath
    不把 MSYS2 目录写入用户 PATH，只影响当前会话。

.PARAMETER NonInteractive
    不进行任何交互询问（未显式指定 -Build 时不编译）。

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1

.EXAMPLE
    pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1 -Preset release -NoBuild

.EXAMPLE
    # 指定 MSYS2 位置并立即编译
    pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1 -Msys2Root C:\msys64 -Build
#>
[CmdletBinding()]
param(
    [ValidateSet('debug', 'release', 'debug-ccache', 'release-ccache')]
    [string]$Preset = 'debug',
    [string]$Msys2Root,
    [switch]$Build,
    [switch]$NoBuild,
    [switch]$SkipToolchain,
    [switch]$NoPersistPath,
    [switch]$NonInteractive
)

$ErrorActionPreference = 'Stop'

try {
    [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
    $OutputEncoding = [System.Text.Encoding]::UTF8
}
catch {
}

# 脚本位于仓库根目录，因此其所在目录即为仓库根目录。
$script:RepoRoot = $PSScriptRoot
$script:Pacman = $null
$script:Msys2 = $null
$script:StepIndex = 0
$script:StartTime = Get-Date

function Write-Step {
    param([string]$Message)
    $script:StepIndex++
    Write-Host ""
    Write-Host ("[{0}] {1}" -f $script:StepIndex, $Message) -ForegroundColor Cyan
}

function Write-Detail {
    param([string]$Message)
    Write-Host ("     " + $Message)
}

function Write-Ok {
    param([string]$Message)
    Write-Host ("     " + $Message) -ForegroundColor Green
}

function Write-Warn {
    param([string]$Message)
    Write-Host ("     " + $Message) -ForegroundColor Yellow
}

function Fail {
    param([string]$Message)
    Write-Host ""
    Write-Host ("[失败] " + $Message) -ForegroundColor Red
    exit 1
}

# 在候选目录中判断是否为有效的 MSYS2 根目录（必须带 pacman）。
function Test-Msys2Root {
    param([string]$Directory)
    if ([string]::IsNullOrWhiteSpace($Directory)) { return $false }
    return (Test-Path -LiteralPath (Join-Path $Directory 'usr\bin\pacman.exe'))
}

# 依次从参数、环境变量、PATH、注册表和常见安装位置探测 MSYS2。
function Find-Msys2Root {
    $candidates = New-Object System.Collections.Generic.List[string]

    if ($Msys2Root) { $candidates.Add($Msys2Root) }
    if ($env:MSYS2_ROOT) { $candidates.Add($env:MSYS2_ROOT) }
    if ($env:MSYS2_ROOT_DIR) { $candidates.Add($env:MSYS2_ROOT_DIR) }

    $pacmanCommand = Get-Command pacman -ErrorAction SilentlyContinue
    if ($pacmanCommand) {
        # <root>\usr\bin\pacman.exe -> <root>
        $candidates.Add((Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $pacmanCommand.Source))))
    }

    $uninstallKeys = @(
        'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall'
    )
    foreach ($key in $uninstallKeys) {
        if (-not (Test-Path -LiteralPath $key)) { continue }
        Get-ChildItem -LiteralPath $key -ErrorAction SilentlyContinue | ForEach-Object {
            $property = Get-ItemProperty -LiteralPath $_.PSPath -ErrorAction SilentlyContinue
            if ($property -and $property.PSObject.Properties['DisplayName'] -and $property.DisplayName -match '^MSYS2') {
                if ($property.PSObject.Properties['InstallLocation'] -and $property.InstallLocation) {
                    $candidates.Add($property.InstallLocation)
                }
                if ($property.PSObject.Properties['UninstallString'] -and $property.UninstallString) {
                    if ($property.UninstallString -match '"?([A-Za-z]:\\[^"]+)\\uninstall\.exe') {
                        $candidates.Add($Matches[1])
                    }
                }
            }
        }
    }
    foreach ($common in 'C:\msys64', 'C:\msys2', 'C:\software\msys2', 'C:\tools\msys64', (Join-Path $env:LOCALAPPDATA 'msys64')) {
        $candidates.Add($common)
    }
    foreach ($candidate in $candidates) {
        if (Test-Msys2Root $candidate) { return (Resolve-Path -LiteralPath $candidate).Path }
    }
    return $null
}
function Add-SessionPath {
    param([string]$Directory)
    $parts = @($env:PATH -split ';' | Where-Object { $_ -ne '' })
    if ($parts -notcontains $Directory) {
        $env:PATH = $Directory + ';' + $env:PATH
    }
}
function Add-UserPath {
    param([string]$Directory)
    $current = [Environment]::GetEnvironmentVariable('Path', 'User')
    if (-not $current) { $current = '' }
    $parts = @($current -split ';' | Where-Object { $_ -ne '' })
    if ($parts -contains $Directory) { return }

    if ($current.TrimEnd(';') -eq '') {
        $updated = $Directory
    }
    else {
        $updated = $current.TrimEnd(';') + ';' + $Directory
    }
    [Environment]::SetEnvironmentVariable('Path', $updated, 'User')
    Write-Detail ("已写入用户 PATH：{0}" -f $Directory)
}
function Get-ToolchainPackages {
    param([string]$ListPath)
    if (-not (Test-Path -LiteralPath $ListPath)) { Fail ("未找到软件包清单：{0}" -f $ListPath) }
    return @(Get-Content -LiteralPath $ListPath -Encoding UTF8 |
        ForEach-Object { $_.Trim() } |
        Where-Object { $_ -ne '' -and -not $_.StartsWith('#') })
}
function Invoke-PacmanPackages {
    param([string[]]$Packages)

    $env:MSYSTEM = 'UCRT64'
    $arguments = @('-Syyu', '--needed', '--noconfirm', '--disable-download-timeout') + $Packages

    Write-Detail ("正在执行：pacman {0}" -f ($arguments -join ' '))
    & $script:Pacman @arguments | Out-Host
    $exitCode = $LASTEXITCODE

    if ($exitCode -ne 0) {
        # 全新安装时 pacman 偶尔会因核心库刚更新而要求重试一次。
        Write-Warn ("pacman 返回 {0}，重试一次..." -f $exitCode)
        & $script:Pacman @arguments | Out-Host
        $exitCode = $LASTEXITCODE
    }
    if ($exitCode -ne 0) {
        $lockFile = Join-Path $script:Msys2 'var\lib\pacman\db.lck'
        if (Test-Path -LiteralPath $lockFile) {
            Write-Warn ("检测到数据库锁：{0}" -f $lockFile)
            Write-Warn '请关闭其他 pacman / MSYS2 终端后重试，或在确认无 pacman 运行时手动删除该文件。'
        }
        Fail @"
pacman 执行失败（退出码 $exitCode）。
可能的处理办法：
  - 若提示签名 / 密钥错误，先运行：pacman -Sy --needed msys2-keyring；
  - 若提示网络错误，检查代理设置后重试（脚本可安全重复运行）。
"@
    }
}
function Get-ToolVersion {
    param([string]$Executable)
    try {
        $line = & $Executable --version 2>&1 | Select-Object -First 1
        if ($null -eq $line) { return '' }
        return ([string]$line).Trim()
    }
    catch {
        return ''
    }
}
function Get-CommandInPath {
    param([string]$Name)
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    return $null
}
Push-Location $script:RepoRoot
try {
    Write-Host ""
    Write-Host "=============================================" -ForegroundColor Cyan
    Write-Host " SCLTK 工作区初始化" -ForegroundColor Cyan
    Write-Host " 仓库：$script:RepoRoot" -ForegroundColor Cyan
    Write-Host " 预设：$Preset" -ForegroundColor Cyan
    Write-Host "=============================================" -ForegroundColor Cyan
    Write-Step '检查仓库结构'
    foreach ($required in 'CMakeLists.txt', 'CMakePresets.json', 'cmake\toolchain-packages.txt') {
        if (-not (Test-Path -LiteralPath (Join-Path $script:RepoRoot $required))) {
            Fail ("当前目录不是完整的 SCLTK 仓库，缺少：{0}" -f $required)
        }
    }
    Write-Ok '仓库结构正常'
    Write-Step '探测 MSYS2'
    $script:Msys2 = Find-Msys2Root
    if (-not $script:Msys2) {
        Fail @"
未找到 MSYS2。请先完成安装并重新运行本脚本：

  1. 从 https://www.msys2.org 下载并安装 MSYS2（默认安装到 C:\msys64）；
  2. 安装完成后重新打开终端，再次运行：
     pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1

如果 MSYS2 安装在非默认位置，可显式指定：
     pwsh -ExecutionPolicy Bypass -File .\init-workspace.ps1 -Msys2Root <安装目录>
"@
    }
    Write-Ok ("已找到 MSYS2：{0}" -f $script:Msys2)
    $script:Pacman = Join-Path $script:Msys2 'usr\bin\pacman.exe'
    $ucrtBin = Join-Path $script:Msys2 'ucrt64\bin'
    $usrBin = Join-Path $script:Msys2 'usr\bin'
    Write-Step '配置 PATH'
    Add-SessionPath $ucrtBin
    Add-SessionPath $usrBin
    Write-Detail ("当前会话已加入：{0}" -f $ucrtBin)
    Write-Detail ("当前会话已加入：{0}" -f $usrBin)
    if (-not $NoPersistPath) {
        Add-UserPath $ucrtBin
        Add-UserPath $usrBin
    }
    else {
        Write-Detail '已按 -NoPersistPath 跳过用户 PATH 持久化'
    }
    if ($SkipToolchain) {
        Write-Step '跳过工具链安装（-SkipToolchain）'
    }
    else {
        Write-Step '安装 / 更新 MSYS2 工具链软件包'
        $packages = Get-ToolchainPackages -ListPath (Join-Path $script:RepoRoot 'cmake\toolchain-packages.txt')
        Write-Detail ("共 {0} 个软件包：{1}" -f $packages.Count, ($packages -join ' '))
        Invoke-PacmanPackages -Packages $packages
        Write-Ok '工具链软件包已就绪'
    }

    # 4. 校验工具 ------------------------------------------------------------
    Write-Step '校验构建工具'
    $requiredTools = @('g++', 'cmake', 'ninja', 'windres')
    $optionalTools = @('ccache', 'upx', 'ld.lld')
    $missing = @()

    foreach ($tool in $requiredTools) {
        $path = Get-CommandInPath $tool
        if ($path) {
            Write-Ok ("{0,-8} {1}" -f $tool, $path)
        }
        else {
            $missing += $tool
        }
    }
    foreach ($tool in $optionalTools) {
        $path = Get-CommandInPath $tool
        if ($path) {
            Write-Ok ("{0,-8} {1}" -f $tool, $path)
        }
        else {
            Write-Warn ("{0,-8} 未找到（可选）" -f $tool)
        }
    }
    if ($missing.Count -gt 0) {
        Fail ("缺少必需工具：{0}。请检查 PATH 或重新运行本脚本。" -f ($missing -join ', '))
    }

    $cmake = Get-CommandInPath 'cmake'
    Write-Detail ("g++  {0}" -f (Get-ToolVersion (Get-CommandInPath 'g++')))
    Write-Detail ("cmake {0}" -f (Get-ToolVersion $cmake))

    # 5. 配置构建目录 ---------------------------------------------------------
    Write-Step ("配置构建目录（cmake --preset {0}）" -f $Preset)
    & $cmake --preset $Preset | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Fail ("CMake 配置失败（退出码 {0}）。请检查上方输出。" -f $LASTEXITCODE)
    }

    # CMakePresets.json 中的 base 预设以 build/${presetName} 作为构建目录。
    $buildDir = Join-Path (Join-Path $script:RepoRoot 'build') $Preset
    Write-Ok ("构建目录：{0}" -f $buildDir)

    # 6. 生成并同步 compile_commands.json ------------------------------------
    Write-Step '生成 compile_commands.json'
    & $cmake --build --preset $Preset --target compdb | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Fail ("同步编译数据库失败（退出码 {0}）。" -f $LASTEXITCODE)
    }

    $compdbBuild = Join-Path $buildDir 'compile_commands.json'
    $compdbRoot = Join-Path $script:RepoRoot 'compile_commands.json'
    if (-not (Test-Path -LiteralPath $compdbBuild)) {
        Fail ("未生成编译数据库：{0}" -f $compdbBuild)
    }
    if (-not (Test-Path -LiteralPath $compdbRoot)) {
        Fail ("未同步编译数据库到仓库根目录：{0}" -f $compdbRoot)
    }

    $entryCount = 0
    try {
        # Windows PowerShell 5.1 与 PowerShell 7 的 ConvertFrom-Json 对顶层数组的处理不同，这里显式统计。
        $entries = Get-Content -LiteralPath $compdbRoot -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($null -eq $entries) {
            $entryCount = 0
        }
        elseif ($entries -is [System.Array]) {
            $entryCount = $entries.Length
        }
        else {
            $entryCount = @($entries).Count
        }
    }
    catch {
        $entryCount = -1
    }
    Write-Ok ("{0}（{1} 个编译单元）" -f $compdbRoot, $entryCount)

    # 7. 编译（可选）---------------------------------------------------------
    $shouldBuild = $false
    if ($Build -and $NoBuild) {
        Fail '-Build 与 -NoBuild 不能同时使用。'
    }
    elseif ($Build) {
        $shouldBuild = $true
    }
    elseif ($NoBuild) {
        $shouldBuild = $false
    }
    elseif (-not $NonInteractive -and [Environment]::UserInteractive -and -not [Console]::IsInputRedirected) {
        Write-Host ""
        $answer = Read-Host ("是否现在编译 {0} 版本？[Y/n]" -f $Preset)
        if ([string]::IsNullOrWhiteSpace($answer) -or $answer -match '^(y|yes|是|好|ok)$') {
            $shouldBuild = $true
        }
    }

    if ($shouldBuild) {
        Write-Step ("编译项目（cmake --build --preset {0}）" -f $Preset)
        & $cmake --build --preset $Preset | Out-Host
        if ($LASTEXITCODE -ne 0) {
            Fail ("编译失败（退出码 {0}）。请检查上方输出。" -f $LASTEXITCODE)
        }
        $artifact = if ($Preset -like 'debug*') { '__debug__.exe' } else { 'SCLTK.exe' }
        $artifactPath = Join-Path $buildDir $artifact
        if (Test-Path -LiteralPath $artifactPath) {
            $size = [Math]::Round((Get-Item -LiteralPath $artifactPath).Length / 1KB, 1)
            Write-Ok ("产物：{0}（{1} KiB）" -f $artifactPath, $size)
        }
    }
    else {
        Write-Step '跳过编译'
        Write-Detail ("可稍后执行：cmake --build --preset {0}" -f $Preset)
    }

    # 8. 总结 ----------------------------------------------------------------
    $elapsed = (Get-Date) - $script:StartTime
    Write-Host ""
    Write-Host "=============================================" -ForegroundColor Green
    Write-Host (" 初始化完成，用时 {0:N1} 秒" -f $elapsed.TotalSeconds) -ForegroundColor Green
    Write-Host "=============================================" -ForegroundColor Green
    Write-Host " 常用命令："
    Write-Host "   cmake --preset debug   && cmake --build --preset debug"
    Write-Host "   cmake --preset release && cmake --build --preset release"
    Write-Host "   cmake --build --preset debug --target toolchain   # 更新工具链"
    Write-Host " 本脚本可随时重复运行，用于修复环境或更新工具链。"
    Write-Host ""
}
catch {
    Write-Host ""
    Write-Host ("[失败] " + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
finally {
    Pop-Location
}
