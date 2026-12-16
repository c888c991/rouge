# setup_ue_link.ps1 — 一键准备 UE 远程连接（编辑器以外的事全自动）
#
# 推荐用法（脚本在仓库里，随 git 同步，换机器不用重新找）：
#   git clone <repo> 后执行
#   powershell -ExecutionPolicy Bypass -File <repo>\Tools\setup_ue_link.ps1
#
# 没克隆仓库时（自动下载脚本本体，桥脚本从仓库 raw 拉取）：
#   irm https://raw.githubusercontent.com/c888c991/rouge/trae/agent-7HyNWc/Tools/setup_ue_link.ps1 | iex
#
# 文件放哪：
#   ue_bridge.py       优先用仓库里的 Tools/ue_bridge.py（git 管理，跨机器一致）
#   cloudflared.exe    本机缓存 %LOCALAPPDATA%\ue-tools（每台机器各下一次）
#   隧道日志 / link.txt 同上缓存目录，不进仓库
#
# 参数：
#   -Port 8765        桥的端口，需和 ue_bridge.py 默认值一致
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

$BridgeUrl  = 'https://raw.githubusercontent.com/c888c991/rouge/trae/agent-7HyNWc/Tools/ue_bridge.py'
$CfUrl      = 'https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe'
$CacheDir   = Join-Path $env:LOCALAPPDATA 'ue-tools'
$CfPath     = Join-Path $CacheDir 'cloudflared.exe'
$LinkFile   = Join-Path $CacheDir 'link.txt'
$BridgePath = ''

function Step($n, $text) { Write-Host ''; Write-Host "[$n/7] $text" -ForegroundColor Cyan }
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
            $m = Select-String -Path $f -Pattern 'https://[a-z0-9.\-]+\.(trycloudflare\.com|pinggy\.link|pinggy\.io|lhr\.life|localhost\.run)' -AllMatches -ErrorAction Stop |
                Select-Object -Last 1
            if ($m) { return $m.Matches[0].Value }
        } catch { }
    }
    return ''
}

function Start-TunnelProc($exe, $argList, $tag) {
    New-Item -ItemType Directory -Force -Path $CacheDir | Out-Null
    $out = Join-Path $CacheDir "tunnel-$tag.log"
    $err = "$out.err"
    Remove-Item $out, $err -ErrorAction SilentlyContinue
    $proc = Start-Process -FilePath $exe -ArgumentList $argList `
        -RedirectStandardOutput $out -RedirectStandardError $err `
        -WindowStyle Hidden -PassThru
    Set-Content -Path (Join-Path $CacheDir 'tunnel.pid') -Value $proc.Id -Encoding ASCII
    $deadline = (Get-Date).AddSeconds(45)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        $u = Get-TunnelUrl @($out, $err)
        if ($u) { return $u }
        if ($proc.HasExited) { break }
    }
    return ''
}

function Test-Bridge($token) {
    try {
        return Invoke-RestMethod -Uri "http://127.0.0.1:$Port/health" `
            -Headers @{ 'X-Bridge-Token' = $token } -TimeoutSec 20
    } catch {
        return $null
    }
}

function Test-BridgePing($token) {
    try {
        return Invoke-RestMethod -Uri "http://127.0.0.1:$Port/ping" `
            -Headers @{ 'X-Bridge-Token' = $token } -TimeoutSec 5
    } catch {
        return $null
    }
}

Write-Host 'UE 远程连接 · 环境准备' -ForegroundColor White

# ---------------------------------------------------------------- 1 编辑器
Step 1 '定位编辑器与工程'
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
$projectDir = Split-Path $projectFile -Parent
Ok "编辑器已打开: $projectFile"

$log = Get-LatestLog $projectFile
if (-not $log) {
    Warn '没找到 Saved\Logs 目录，Python 检测跳过'
} else {
    Note "最新日志: $($log.Name)"
}

# ---------------------------------------------------------------- 2 桥脚本
Step 2 '准备 ue_bridge.py（仓库优先）'
$candidates = @()
if ($PSScriptRoot) { $candidates += (Join-Path $PSScriptRoot 'ue_bridge.py') }
$candidates += (Join-Path $projectDir 'Tools\ue_bridge.py')

foreach ($c in $candidates) {
    if ($c -and (Test-Path $c)) { $BridgePath = $c; break }
}

if ($BridgePath) {
    Ok "使用仓库内脚本: $BridgePath"
    Note 'git pull 即可跨机器保持最新，不需要重复下载'
} else {
    $cached = Join-Path $CacheDir 'ue_bridge.py'
    $legacy = Join-Path $env:USERPROFILE 'ue_bridge.py'
    if (Test-Path $cached) {
        $BridgePath = $cached
        Ok "使用缓存副本: $BridgePath"
    } elseif (Test-Path $legacy) {
        $BridgePath = $legacy
        Ok "使用已下载的副本: $BridgePath"
    } else {
        New-Item -ItemType Directory -Force -Path $CacheDir | Out-Null
        try {
            Invoke-WebRequest -Uri $BridgeUrl -OutFile $cached -UseBasicParsing
            $BridgePath = $cached
            Ok "已下载: $BridgePath"
            Warn '当前用的是缓存副本；把仓库克隆到本机后，建议改用仓库里的 Tools/ue_bridge.py'
        } catch {
            Fail "下载 ue_bridge.py 失败: $($_.Exception.Message)"
            exit 1
        }
    }
}

# ---------------------------------------------------------------- 3 cloudflared
Step 3 '准备 cloudflared'
if ($NoTunnel) {
    Warn '已跳过（-NoTunnel）'
} elseif (Test-Path $CfPath) {
    Ok "本机缓存已有: $CfPath"
} elseif (Get-Command cloudflared -ErrorAction SilentlyContinue) {
    $CfPath = (Get-Command cloudflared).Source
    Ok "复用已安装的 cloudflared: $CfPath"
} else {
    New-Item -ItemType Directory -Force -Path $CacheDir | Out-Null
    try {
        Invoke-WebRequest -Uri $CfUrl -OutFile $CfPath -UseBasicParsing
        Ok "已下载: $CfPath"
    } catch {
        Fail "下载 cloudflared 失败: $($_.Exception.Message)"
        Note '可手动安装: winget install -e --id Cloudflare.cloudflared'
        exit 1
    }
}

# ---------------------------------------------------------------- 4 Python
Step 4 '检查 Python 插件'
$pythonOn = $false
if ($log) {
    $pythonOn = [bool](Select-String -Path $log.FullName -Pattern 'LogPython|PythonScriptPlugin' -Quiet)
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

# ---------------------------------------------------------------- 5 隧道
Step 5 '启动公网隧道'
$url = ''
$via = ''
if ($NoTunnel) {
    Warn '已跳过（-NoTunnel）'
} else {
    Get-Process cloudflared -ErrorAction SilentlyContinue | ForEach-Object {
        Note "结束旧的 cloudflared 进程 pid=$($_.Id)"
        Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
    }

    for ($i = 1; $i -le 2 -and -not $url; $i++) {
        $url = Start-TunnelProc $CfPath @('tunnel', '--url', "http://127.0.0.1:$Port", '--no-autoupdate') "cf$i"
        if ($url) { $via = 'cloudflared'; break }
        Note "cloudflared 第 $i 次没拿到地址，日志末尾："
        $errFile = Join-Path $CacheDir "tunnel-cf$i.log.err"
        if (Test-Path $errFile) { Get-Content $errFile -Tail 4 | ForEach-Object { Note $_ } }
        Start-Sleep -Seconds 5
    }

    if (-not $url) {
        Warn 'cloudflared 没起来（429 限流是最常见原因），改用 SSH 隧道'
        $ssh = Get-Command ssh.exe -ErrorAction SilentlyContinue
        if (-not $ssh) { $ssh = Get-Command ssh -ErrorAction SilentlyContinue }
        if (-not $ssh) {
            Fail '找不到 ssh.exe，无法建立 SSH 隧道'
            Note '可在 PowerShell（管理员）里装: Add-WindowsCapability -Online -Name OpenSSH.Client~~~~0.0.1.0'
        } else {
            $kh = Join-Path $CacheDir 'known_hosts'
            $opts = @('-o', 'StrictHostKeyChecking=no', '-o', "UserKnownHostsFile=$kh", '-o', 'ServerAliveInterval=30')
            $url = Start-TunnelProc $ssh.Source (@('-p', '443', "-R0:localhost:$Port") + $opts + @('a.pinggy.io')) 'pinggy'
            if ($url) {
                $via = 'pinggy'
            } else {
                Note 'pinggy 未成功，试 localhost.run'
                $url = Start-TunnelProc $ssh.Source (@('-R', "80:localhost:$Port") + $opts + @('nokey@localhost.run')) 'lhr'
                if ($url) { $via = 'localhost.run' }
            }
            if (-not $url) {
                Fail '三种隧道都没成功'
                Note "日志在: $CacheDir\tunnel-*.log"
            }
        }
    }

    if ($url) {
        Ok "隧道已建立（$via）: $url"
        Note "隧道日志: $CacheDir\tunnel-*.log"
    }
}

# ---------------------------------------------------------------- 6 等你操作
Step 6 '现在轮到你：在编辑器里跑一条命令'
$pyPath = $BridgePath -replace '\\', '/'
if ($pyPath -match '\s') {
    Warn '路径里有空格，UE 控制台可能解析失败；建议把仓库放在无空格路径下'
}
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
$healthOk = $null
$deadline = (Get-Date).AddMinutes(10)
$lastHint = Get-Date
while ((Get-Date) -lt $deadline) {
    if (-not $log) { $log = Get-LatestLog $projectFile }
    $candidate = Get-TokenFromLog $log.FullName
    if ($candidate -and (Test-BridgePing $candidate)) {
        $token = $candidate
        break
    }
    if (((Get-Date) - $lastHint).TotalSeconds -ge 30) {
        Note '还在等...（如果一直没反应，检查第 4 步的 Python 是否真的启用）'
        $lastHint = Get-Date
    }
    Start-Sleep -Seconds 2
}

if (-not $token) {
    Fail '超时：没在编辑器日志里找到 token，也没连上桥'
    Note "自查: 在 PowerShell 里跑  curl.exe http://127.0.0.1:$Port/ping"
    Note '若报 connection refused，说明 py 命令没成功执行（Python 插件未启用 / 命令敲错）'
    exit 1
}

Ok '桥已连通（/ping）'
$healthOk = Test-Bridge $token
if (-not $healthOk) {
    Warn '/health 没返回结果，桥在跑但游戏线程接口异常'
    Note '把编辑器 Output Log 里 LogPython 开头的报错发我'
} else {
    if ($healthOk.game_thread -eq $false) { Warn '桥没有注册到游戏线程，unreal API 会报 "outside the main game thread"' }
    if ($healthOk.project_file) { Ok "工程: $($healthOk.project_file)" }
    if ($healthOk.engine_version) { Ok "引擎: $($healthOk.engine_version)" }
    if (-not $healthOk.in_editor) { Warn '桥不在编辑器进程内（in_editor=false），实际使用时应由编辑器的 py 命令启动' }
}

# ---------------------------------------------------------------- 7 验证
Step 7 '端到端验证'
$finalUrl = $url
if ($finalUrl) {
    try {
        $null = Invoke-RestMethod -Uri "$finalUrl/health" -Headers @{ 'X-Bridge-Token' = $token } -TimeoutSec 20
        Ok "公网链路可用: $finalUrl"
    } catch {
        Fail "隧道已建立但外部自检失败: $($_.Exception.Message)"
        Note "把隧道日志发我看: $CacheDir\tunnel-*.log"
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
New-Item -ItemType Directory -Force -Path $CacheDir | Out-Null
$lines | Set-Content $LinkFile -Encoding UTF8
Note "已另存一份: $LinkFile"
Write-Host ''
Write-Host '收尾提示：' -ForegroundColor Cyan
Note "桥脚本: $BridgePath"
Note "本机缓存: $CacheDir（cloudflared / 日志 / link.txt，不进仓库）"
Note '断开: 任务管理器结束 cloudflared.exe；桥随编辑器退出而消失'
Note '换机器: 重新 clone 仓库 → 跑本脚本 → 在编辑器里跑一次 py 命令即可'
