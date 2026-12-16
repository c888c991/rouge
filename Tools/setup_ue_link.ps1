# setup_ue_link.ps1 — 一键准备 UE 远程连接（编辑器以外的事全自动）
#
# 用法（PowerShell，普通权限即可）：
#   irm https://raw.githubusercontent.com/c888c991/rouge/trae/agent-7HyNWc/Tools/setup_ue_link.ps1 -OutFile "$env:USERPROFILE\ue-tools\setup_ue_link.ps1"
#   powershell -ExecutionPolicy Bypass -File "$env:USERPROFILE\ue-tools\setup_ue_link.ps1"
#
# 参数：
#   -Port 8765        桥的端口，需和脚本内默认值一致
#   -NoTunnel         只准备本地，不开公网隧道
#   -EnablePython     检测到 Python 插件未启用时，自动写进 .uproject（需编辑器已关闭）

[CmdletBinding()]
param(
    [int]$Port = 8765,
    [switch]$NoTunnel,
    [switch]$EnablePython
)

$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$BridgeUrl    = 'https://raw.githubusercontent.com/c888c991/rouge/trae/agent-7HyNWc/Tools/ue_bridge.py'
$CfUrl        = 'https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe'
$ToolsDir     = Join-Path $env:USERPROFILE 'ue-tools'
$BridgePath   = Join-Path $ToolsDir 'ue_bridge.py'
$CfPath       = Join-Path $ToolsDir 'cloudflared.exe'
$TunnelOut    = Join-Path $ToolsDir 'tunnel.out.log'
$TunnelErr    = Join-Path $ToolsDir 'tunnel.err.log'
$LinkFile     = Join-Path $ToolsDir 'link.txt'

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

function Get-LatestLog($projectFile) {
    $logDir = Join-Path (Split-Path $projectFile -Parent) 'Saved\Logs'
    if (-not (Test-Path $logDir)) { return $null }
    Get-ChildItem $logDir -Filter '*.log' -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
}

function Get-TokenFromLog($logPath) {
    if (-not $logPath -or -not (Test-Path $logPath)) { return '' }
    try {
        $tail = Get-Content $logPath -Tail 4000 -ErrorAction Stop
    } catch {
        return ''
    }
    $hit = $tail | Select-String -Pattern 'token:\s*([A-Za-z0-9_\-]+)' | Select-Object -Last 1
    if ($hit) { return $hit.Matches[0].Groups[1].Value }
    return ''
}

function Get-TunnelUrl($files) {
    foreach ($f in $files) {
        if (-not (Test-Path $f)) { continue }
        try {
            $m = Select-String -Path $f -Pattern 'https://[a-z0-9-]+\.trycloudflare\.com' -AllMatches -ErrorAction Stop |
                Select-Object -Last 1
            if ($m) { return $m.Matches[0].Value }
        } catch { }
    }
    return ''
}

function Test-Bridge($token) {
    try {
        $r = Invoke-RestMethod -Uri "http://127.0.0.1:$Port/health" `
            -Headers @{ 'X-Bridge-Token' = $token } -TimeoutSec 10
        return $r
    } catch {
        return $null
    }
}

Write-Host 'UE 远程连接 · 环境准备' -ForegroundColor White
Write-Host "工具目录: $ToolsDir"

# ---------------------------------------------------------------- 1 工具
Step 1 '准备工具（ue_bridge.py / cloudflared）'
New-Item -ItemType Directory -Force -Path $ToolsDir | Out-Null

if (Test-Path $BridgePath) {
    Ok "ue_bridge.py 已存在"
} else {
    $fallback = Join-Path $env:USERPROFILE 'ue_bridge.py'
    if (Test-Path $fallback) {
        Copy-Item $fallback $BridgePath
        Ok "从 $fallback 复制"
    } else {
        try {
            Invoke-WebRequest -Uri $BridgeUrl -OutFile $BridgePath -UseBasicParsing
            Ok "已下载 ue_bridge.py"
        } catch {
            Fail "下载 ue_bridge.py 失败: $($_.Exception.Message)"
            exit 1
        }
    }
}

if (Test-Path $CfPath) {
    Ok 'cloudflared.exe 已存在'
} elseif (Get-Command cloudflared -ErrorAction SilentlyContinue) {
    $CfPath = (Get-Command cloudflared).Source
    Ok "复用已安装的 cloudflared: $CfPath"
} elseif ($NoTunnel) {
    Warn '未安装 cloudflared，已跳过（-NoTunnel）'
} else {
    try {
        Invoke-WebRequest -Uri $CfUrl -OutFile $CfPath -UseBasicParsing
        Ok '已下载 cloudflared.exe'
    } catch {
        Fail "下载 cloudflared 失败: $($_.Exception.Message)"
        Note '可手动安装: winget install -e --id Cloudflare.cloudflared'
        exit 1
    }
}

# ---------------------------------------------------------------- 2 编辑器
Step 2 '定位编辑器与工程'
$proc = Get-EditorProc
if (-not $proc) {
    Warn '没检测到已打开的 UE 工程，正在等待编辑器打开...'
    Note '请现在双击你的 .uproject 打开工程；最多等 15 分钟'
    $deadline = (Get-Date).AddMinutes(15)
    while (-not $proc -and (Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 3
        $proc = Get-EditorProc
    }
    if (-not $proc) {
        Fail '仍未检测到编辑器进程，请打开工程后重新运行本脚本'
        exit 1
    }
}
$projectFile = Get-ProjectFromProc $proc
if (-not $projectFile) {
    Fail '检测到编辑器，但读不到 .uproject 路径（可能需要管理员权限）'
    Note '请手动运行这条命令看命令行，然后告诉我:'
    Note 'Get-CimInstance Win32_Process -Filter "Name=''UnrealEditor.exe''" | Select-Object CommandLine'
    exit 1
}
Ok "编辑器已打开: $projectFile"

$log = Get-LatestLog $projectFile
if (-not $log) {
    Warn '没找到 Saved\Logs 目录，Python 检测跳过'
} else {
    Note "最新日志: $($log.Name)"
}

# ---------------------------------------------------------------- 3 Python
Step 3 '检查 Python 插件'
$pythonOn = $false
if ($log) {
    $hit = Select-String -Path $log.FullName -Pattern 'LogPython|PythonScriptPlugin' -Quiet
    $pythonOn = [bool]$hit
}

if ($pythonOn) {
    Ok 'Python 已启用（日志里能看到 LogPython）'
} else {
    $uproject = $null
    try { $uproject = Get-Content $projectFile -Raw | ConvertFrom-Json } catch { $uproject = $null }

    $hasPlugin = $false
    if ($uproject -and $uproject.Plugins) {
        $hasPlugin = [bool]($uproject.Plugins | Where-Object { $_.Name -eq 'PythonScriptPlugin' -and $_.Enabled })
    }

    if ($hasPlugin) {
        Ok '.uproject 里已声明 PythonScriptPlugin（编辑器当前日志未刷新，重启后生效）'
    } elseif ($EnablePython -and $uproject) {
        if (Get-EditorProc) {
            Warn '编辑器正在运行，无法安全改 .uproject；请先关闭编辑器再重跑本脚本并加 -EnablePython'
        } else {
            if (-not ($uproject.Plugins)) {
                $uproject | Add-Member -NotePropertyName Plugins -NotePropertyValue @()
            }
            $uproject.Plugins = @($uproject.Plugins) + @([pscustomobject]@{ Name = 'PythonScriptPlugin'; Enabled = $true })
            Copy-Item $projectFile "$projectFile.bak" -Force
            $json = $uproject | ConvertTo-Json -Depth 10
            [IO.File]::WriteAllText($projectFile, $json, (New-Object System.Text.UTF8Encoding($false)))
            Ok '已写入 PythonScriptPlugin，并备份为 .uproject.bak'
        }
    } else {
        Warn '疑似未启用 Python，需要在编辑器里开一下：'
        Note 'Edit → Plugins → 搜 "Python Editor Script Plugin" → 勾选 → 重启编辑器'
        Note '（UE5 默认通常是开着的，如果 /health 能通就忽略这条）'
        Note '想自动化：关闭编辑器后重跑本脚本并加 -EnablePython'
    }
}

# ---------------------------------------------------------------- 4 隧道
Step 4 '启动公网隧道'
$url = ''
if ($NoTunnel) {
    Warn '已跳过（-NoTunnel）'
} else {
    Get-Process cloudflared -ErrorAction SilentlyContinue | ForEach-Object {
        Note "结束旧的 cloudflared 进程 pid=$($_.Id)"
        Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
    }
    Remove-Item $TunnelOut, $TunnelErr -ErrorAction SilentlyContinue
    Start-Process -FilePath $CfPath `
        -ArgumentList @('tunnel', '--url', "http://127.0.0.1:$Port", '--no-autoupdate') `
        -RedirectStandardOutput $TunnelOut -RedirectStandardError $TunnelErr `
        -WindowStyle Hidden | Out-Null

    $deadline = (Get-Date).AddSeconds(60)
    while ((Get-Date) -lt $deadline -and -not $url) {
        Start-Sleep -Seconds 2
        $url = Get-TunnelUrl @($TunnelErr, $TunnelOut)
    }
    if ($url) {
        Ok "隧道已建立: $url"
        Note "隧道日志: $TunnelErr"
    } else {
        Fail '60 秒内没拿到隧道地址，日志末尾：'
        if (Test-Path $TunnelErr) { Get-Content $TunnelErr -Tail 15 }
        Note "可直接手动运行: & `"$CfPath`" tunnel --url http://127.0.0.1:$Port"
    }
}

# ---------------------------------------------------------------- 5 等你操作
Step 5 '现在轮到你：在编辑器里跑一条命令'
$pyPath = $BridgePath -replace '\\', '/'
Write-Host ''
Write-Host '  ① 在 UE 编辑器底部 Output Log 左侧把下拉框从 Log 切到 Cmd' -ForegroundColor White
Write-Host '  ② 粘贴下面这行并回车（只这一条，编辑器重启后需重跑）：' -ForegroundColor White
Write-Host ''
Write-Host "     py $pyPath" -ForegroundColor Green
Write-Host ''
Note '脚本这边正在盯日志找 token，执行完会自动继续（最多等 10 分钟）'

$stale = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
if ($stale) {
    Warn "端口 $Port 已经有进程在监听（可能是上次没关的桥）"
    Note "查占用: Get-NetTCPConnection -LocalPort $Port | Select-Object OwningProcess"
    Note '如果是残留的 python 进程，先结束它，再执行上面的 py 命令'
}

$token = ''
$deadline = (Get-Date).AddMinutes(10)
$lastHint = Get-Date
while ((Get-Date) -lt $deadline) {
    if (-not $log) { $log = Get-LatestLog $projectFile }
    $candidate = Get-TokenFromLog $log.FullName
    if ($candidate) {
        $health = Test-Bridge $candidate
        if ($health) { $token = $candidate; $healthOk = $health; break }
    }
    if (((Get-Date) - $lastHint).TotalSeconds -ge 30) {
        Note '还在等...（如果一直没反应，检查第 3 步的 Python 是否真的启用）'
        $lastHint = Get-Date
    }
    Start-Sleep -Seconds 2
}

if (-not $token) {
    Fail '超时：没在编辑器日志里找到 token，也没连上 /health'
    Note "自查: 在 PowerShell 里跑  curl.exe http://127.0.0.1:$Port/health"
    Note '若报 connection refused，说明 py 命令没成功执行（Python 插件未启用 / 命令敲错）'
    exit 1
}
Ok "桥已连通（game_thread=$($healthOk.game_thread)）"
Ok "工程: $($healthOk.project_file)"
Ok "引擎: $($healthOk.engine_version)"

# ---------------------------------------------------------------- 6 验证
Step 6 '端到端验证'
$finalUrl = $url
if ($finalUrl) {
    try {
        $r = Invoke-RestMethod -Uri "$finalUrl/health" -Headers @{ 'X-Bridge-Token' = $token } -TimeoutSec 20
        Ok "公网链路可用: $finalUrl"
    } catch {
        Fail "隧道已建立但外部自检失败: $($_.Exception.Message)"
        Note "把隧道日志末尾发我看: $TunnelErr"
        $finalUrl = ''
    }
}

$lines = @(
    '把下面这段发给我：',
    '----------------------------------------',
    ("url: "   + $(if ($finalUrl) { $finalUrl } else { '(隧道未就绪)' })),
    ("token: " + $token),
    '----------------------------------------'
)
$lines | ForEach-Object { Write-Host $_ -ForegroundColor White }
$lines | Set-Content $LinkFile -Encoding UTF8
Note "已另存一份: $LinkFile"
Write-Host ''
Write-Host '收尾提示：' -ForegroundColor Cyan
Note '断开: 任务管理器结束 cloudflared.exe；桥随编辑器退出而消失'
Note '重连: 重启编辑器后再跑一次第 5 步的 py 命令，然后重跑本脚本拿新地址'
