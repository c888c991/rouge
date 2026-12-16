# setup_ue_mcp.ps1 — 一键把 UE 接到 MCP（unreal-mcp）
#
# 做的事：定位工程 → 准备 Node 22 → 本地安装 @jjpxdev/unreal-mcp →
#        写 .unrealmcp.json + 打开 Python Remote Execution → 冒烟测试 → 输出 Trae 配置
#
# 用法（任意目录）：
#   irm https://raw.githubusercontent.com/c888c991/rouge/trae/agent-7HyNWc/Tools/setup_ue_mcp.ps1 | iex
#
# 参数：
#   -ProjectPath <uproject 路径>   编辑器没开时直接指定工程
#   -SkipSmoke                     跳过冒烟测试
#   -InstallNode                   本地没有 Node 22+ 时自动下载便携版

[CmdletBinding()]
param(
    [string]$ProjectPath = '',
    [switch]$SkipSmoke,
    [switch]$NoInstallNode
)

$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$McpPackage = '@jjpxdev/unreal-mcp'
$NodeShasums = 'https://nodejs.org/dist/latest-v22.x/SHASUMS256.txt'
$NodeDistBase = 'https://nodejs.org/dist/latest-v22.x/'
$CacheDir = Join-Path $env:LOCALAPPDATA 'ue-tools'
$McpDir = Join-Path $CacheDir 'mcp'
$BinPath = Join-Path $McpDir 'node_modules\@jjpxdev\unreal-mcp\dist\bin.js'
$NodePath = ''
$NpmCmd = ''
$PythonIniSection = '[/Script/PythonScriptPlugin.PythonScriptPluginUserSettings]'

function Step($n, $text) { Write-Host ''; Write-Host "[$n/6] $text" -ForegroundColor Cyan }
function Ok($text)       { Write-Host "      OK   $text" -ForegroundColor Green }
function Warn($text)     { Write-Host "      注意 $text" -ForegroundColor Yellow }
function Fail($text)     { Write-Host "      失败 $text" -ForegroundColor Red }
function Note($text)     { Write-Host "      $text" -ForegroundColor Gray }

function Get-EditorProc {
    Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -and $_.CommandLine -match '\.uproject' } |
        Select-Object -First 1
}

function Get-ProjectFromProc($proc) {
    if (-not $proc -or -not $proc.CommandLine) { return $null }
    $m = [regex]::Match($proc.CommandLine, '"([^"]+\.uproject)"|(\S+\.uproject)')
    if (-not $m.Success) { return $null }
    if ($m.Groups[1].Success) { return $m.Groups[1].Value }
    return $m.Groups[2].Value
}

function Get-NodeVersion($exe) {
    try {
        $raw = (@(& $exe -v 2>$null) -join '').Trim()
        if ($raw -match 'v(\d+)\.(\d+)\.(\d+)') { return [version]"{0}.{1}.{2}" -f $Matches[1], $Matches[2], $Matches[3] }
    } catch { }
    return $null
}

# 只改目标段里的指定键，其余段落原样保留
function Set-IniKeys($path, $section, $kv) {
    $lines = @()
    if (Test-Path $path) { $lines = @(Get-Content $path) }

    $blocks = @()
    $current = @{ header = $null; lines = @() }
    foreach ($line in $lines) {
        if ($line.Trim().StartsWith('[') -and $line.Trim().EndsWith(']')) {
            $blocks += $current
            $current = @{ header = $line.Trim(); lines = @() }
        } else {
            $current['lines'] = @($current['lines']) + $line
        }
    }
    $blocks += $current

    $changed = $false
    $target = $null
    foreach ($b in $blocks) { if ($b['header'] -eq $section) { $target = $b; break } }
    if (-not $target) {
        $target = @{ header = $section; lines = @() }
        $blocks += $target
        $changed = $true
    }

    $body = @($target['lines'])
    $keep = $body.Count
    while ($keep -gt 0 -and $body[$keep - 1].Trim() -eq '') { $keep-- }
    $body = @($body | Select-Object -First $keep)

    foreach ($key in $kv.Keys) {
        $value = $kv[$key]
        $hit = $false
        for ($i = 0; $i -lt $body.Count; $i++) {
            if ($body[$i] -match ('^\s*' + [regex]::Escape($key) + '\s*=')) {
                if ($body[$i].Trim() -ne "$key=$value") {
                    $body[$i] = "$key=$value"
                    $changed = $true
                }
                $hit = $true
                break
            }
        }
        if (-not $hit) {
            $body = $body + "$key=$value"
            $changed = $true
        }
    }
    $target['lines'] = $body

    if ($changed) {
        $out = @()
        foreach ($b in $blocks) {
            if ($b['header']) { $out += $b['header'] }
            $out += $b['lines']
        }
        while ($out.Count -gt 1 -and $out[0].Trim() -eq '') { $out = @($out[1..($out.Count - 1)]) }
        if ($out.Count -eq 1 -and $out[0].Trim() -eq '') { $out = @() }
        New-Item -ItemType Directory -Force -Path (Split-Path $path) | Out-Null
        [IO.File]::WriteAllLines($path, $out, (New-Object System.Text.UTF8Encoding($false)))
    }
    return $changed
}

Write-Host 'UE ↔ MCP 一键配置（unreal-mcp）' -ForegroundColor White

# ---------------------------------------------------------------- 1 工程
Step 1 '定位 UE 工程'
$projectFile = $ProjectPath
if (-not $projectFile) {
    $proc = Get-EditorProc
    if ($proc) { $projectFile = Get-ProjectFromProc $proc }
}
if (-not $projectFile -or -not (Test-Path $projectFile)) {
    Fail "找不到工程：$projectFile"
    Note '请先打开 UE 编辑器，或带参数运行：-ProjectPath "C:/path/Your.uproject"'
    exit 1
}
$projectFile = (Resolve-Path $projectFile).Path
$projectDir = Split-Path $projectFile -Parent
Ok "工程: $projectFile"

# ---------------------------------------------------------------- 2 Node
Step 2 '准备 Node.js 22+'
$existing = Get-Command node -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if ($existing) {
    $nodeExe = $existing.Source
    if (-not $nodeExe) { $nodeExe = $existing.Path }
    if (-not $nodeExe) { $nodeExe = 'node' }
    $v = Get-NodeVersion $nodeExe
    if ($v -and $v -ge [version]'22.0.0') {
        $NodePath = $nodeExe
        Ok "已在 PATH: $NodePath (v$v)"
    } else {
        $shown = if ($v) { "v$v" } else { '无法识别' }
        Warn "PATH 里的 Node 版本不可用（$shown），需要 >= 22"
    }
}

if (-not $NodePath) {
    $portable = Join-Path $CacheDir 'node\node.exe'
    if (Test-Path $portable) {
        $v = Get-NodeVersion $portable
        if ($v -and $v -ge [version]'22.0.0') {
            $NodePath = $portable
            Ok "复用便携版: $NodePath (v$v)"
        }
    }
}

if (-not $NodePath) {
    if ($NoInstallNode) {
        Warn '没有可用的 Node 22+'
        Note '自行安装: winget install -e --id OpenJS.NodeJS.LTS，装完重跑本脚本'
        Note '或去掉 -NoInstallNode 让脚本自动下载便携版'
        exit 1
    }
    Note '下载便携版 Node 22（约 35MB，解压到本机缓存，不需要管理员权限）'
    New-Item -ItemType Directory -Force -Path (Join-Path $CacheDir 'node') | Out-Null
    try {
        $shasums = (Invoke-WebRequest -Uri $NodeShasums -UseBasicParsing).Content
        $name = ([regex]::Match($shasums, '(node-v[\d.]+-win-x64\.zip)')).Groups[1].Value
        if (-not $name) { throw "SHASUMS 里没找到 win-x64.zip" }
        $zip = Join-Path $CacheDir $name
        Invoke-WebRequest -Uri ($NodeDistBase + $name) -OutFile $zip -UseBasicParsing
        Expand-Archive -Path $zip -DestinationPath (Join-Path $CacheDir 'node-tmp') -Force
        $inner = Get-ChildItem (Join-Path $CacheDir 'node-tmp') -Directory | Select-Object -First 1
        Copy-Item (Join-Path $inner.FullName '*') (Join-Path $CacheDir 'node') -Recurse -Force
        $NodePath = Join-Path $CacheDir 'node\node.exe'
        Ok "便携版就绪: $NodePath"
    } catch {
        Fail "下载 Node 失败: $($_.Exception.Message)"
        Note '可手动安装: winget install -e --id OpenJS.NodeJS.LTS'
        exit 1
    }
}

$NpmCmd = Join-Path (Split-Path $NodePath -Parent) 'npm.cmd'
if (-not (Test-Path $NpmCmd)) {
    $npmOnPath = Get-Command npm.cmd -ErrorAction SilentlyContinue
    if ($npmOnPath) { $NpmCmd = $npmOnPath.Source }
}
if (-not (Test-Path $NpmCmd)) {
    Fail "找不到 npm.cmd（Node 目录: $(Split-Path $NodePath -Parent)）"
    exit 1
}
Ok "npm: $NpmCmd"

# ---------------------------------------------------------------- 3 安装 MCP
Step 3 '安装 MCP 服务器'
if (Test-Path $BinPath) {
    Ok "已安装: $BinPath"
} else {
    New-Item -ItemType Directory -Force -Path $McpDir | Out-Null
    $mirror = 'https://registry.npmmirror.com'
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'

    Note "npm install $McpPackage（首次约 1 分钟）"
    & $NpmCmd install --prefix $McpDir $McpPackage --no-audit --no-fund --fetch-retries=2 2>&1 |
        ForEach-Object { Note $_ }

    if (-not (Test-Path $BinPath)) {
        Warn "默认源失败（exit=$LASTEXITCODE），改用国内镜像 $mirror 重试"
        & $NpmCmd install --prefix $McpDir $McpPackage --no-audit --no-fund `
            --registry $mirror --fetch-retries=2 2>&1 | ForEach-Object { Note $_ }
    }
    $ErrorActionPreference = $prevEap

    if (-not (Test-Path $BinPath)) {
        Fail "安装后仍找不到 $BinPath"
        Note '手动排查: npm config get registry / ping registry.npmjs.org'
        Note "也可手动执行: & `"$NpmCmd`" install --prefix `"$McpDir`" $McpPackage --registry $mirror"
        exit 1
    }
    Ok "已安装: $BinPath"
}

# ---------------------------------------------------------------- 4 UE 侧配置
Step 4 '写 UE 侧配置'
$cfgFile = Join-Path $projectDir '.unrealmcp.json'
$cfg = @{
    projectPath   = '.'
    platform      = 'Win64'
    configuration = 'Development'
} | ConvertTo-Json -Depth 5
[IO.File]::WriteAllText($cfgFile, $cfg, (New-Object System.Text.UTF8Encoding($false)))
Ok ".unrealmcp.json 已写入: $cfgFile"

$iniPath = Join-Path $projectDir 'Saved\Config\WindowsEditor\EditorPerProjectUserSettings.ini'
$iniChanged = Set-IniKeys $iniPath $PythonIniSection ([ordered]@{
    bRemoteExecution                     = 'True'
    RemoteExecutionMulticastGroupEndpoint = '239.0.0.1:6766'
    RemoteExecutionMulticastBindAddress   = '127.0.0.1'
})
if ($iniChanged) {
    Ok "已开启 Python Remote Execution（写入 $iniPath）"
    Warn '这一项需要重启 UE 编辑器才生效'
} else {
    Ok 'Python Remote Execution 已是开启状态'
}

# ---------------------------------------------------------------- 5 冒烟测试
Step 5 '冒烟测试（探测编辑器）'
if ($SkipSmoke) {
    Warn '已跳过（-SkipSmoke）'
} else {
    $outLog = Join-Path $CacheDir 'mcp-smoke.out.log'
    $errLog = Join-Path $CacheDir 'mcp-smoke.err.log'
    Remove-Item $outLog, $errLog -ErrorAction SilentlyContinue
    $env:UNREAL_MCP_PROJECT_PATH = $projectFile
    $p = Start-Process -FilePath $NodePath -ArgumentList @("`"$BinPath`"") `
        -RedirectStandardOutput $outLog -RedirectStandardError $errLog `
        -WindowStyle Hidden -PassThru
    Start-Sleep -Seconds 12
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }

    $err = ''
    if (Test-Path $errLog) { $err = Get-Content $errLog -Raw }
    $out = ''
    if (Test-Path $outLog) { $out = Get-Content $outLog -Raw }
    $all = "$err`n$out"

    $engineLine = ($all -split "`n" | Where-Object { $_ -match '\[unreal-mcp\].*(Engine|Project)' } | Select-Object -First 4)
    if ($engineLine) { $engineLine | ForEach-Object { Note $_.Trim() } }

    if ($all -match 'No Unreal Editor nodes|nodes found|ECONNREFUSED|EPERM|EADDRINUSE') {
        Warn '没探测到编辑器节点'
        Note '最常见原因：改完 ini 后没有重启 UE。重启编辑器，再重跑本脚本第 5 步'
        Note "完整日志: $errLog"
    } elseif ($p.HasExited -and $p.ExitCode -ne 0) {
        Warn "服务启动即退出（exit=$($p.ExitCode)），日志末尾："
        ($all -split "`n" | Select-Object -Last 10) | ForEach-Object { Note $_ }
    } else {
        Ok 'MCP 服务器能正常启动（编辑器节点探测结果见上）'
    }
}

# ---------------------------------------------------------------- 6 Trae 配置
Step 6 'Trae 里的 MCP 配置（已复制到剪贴板）'
$nodeFwd = $NodePath -replace '\\', '/'
$binFwd = $BinPath -replace '\\', '/'
$projFwd = $projectFile -replace '\\', '/'
$json = @"
{
  "mcpServers": {
    "unreal-mcp": {
      "command": "$nodeFwd",
      "args": ["$binFwd"],
      "env": {
        "UNREAL_MCP_PROJECT_PATH": "$projFwd"
      }
    }
  }
}
"@
Write-Host $json -ForegroundColor White
try { Set-Clipboard -Value $json; Ok '已复制到剪贴板' } catch { Warn '复制剪贴板失败，请手动选中上面的 JSON' }

Write-Host ''
Note '粘贴位置：Trae 设置 → MCP → 添加（选 stdio / JSON 方式）→ 粘贴 → 保存'
Note '保存后 MCP 会显示已连接；回到对话告诉我一声，我这边就能看到 unreal-mcp 的工具'
if ($iniChanged) {
    Write-Host ''
    Warn '重要：Remote Execution 是刚开启的，必须先重启 UE 编辑器，MCP 才能连上'
    Note '重启后再跑一次本脚本（或直接在 Trae 里重连 MCP）验证'
}
