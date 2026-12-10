param(
    [int]$Port = 8080,
    [string]$DbPath = "d:\Twitter-Clone\backend\data\xclone_web_test.db",
    [switch]$NoBrowser
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$ExePath = Join-Path $Root "backend\build\Release\xclone_server.exe"
$WebDir = Join-Path $Root "web"

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  Zeal College X-Clone & Live C++ DSA Exhibition Launcher   " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

# 1. Verify backend executable
if (-not (Test-Path $ExePath)) {
    Write-Host "ERROR: Backend executable not found at $ExePath" -ForegroundColor Red
    Write-Host "Build it first with: cmake --build backend/build --config Release" -ForegroundColor Yellow
    exit 1
}

# 2. Check SQLite database (never delete or overwrite)
$DbDir = Split-Path -Parent $DbPath
if (-not (Test-Path $DbDir)) {
    New-Item -ItemType Directory -Path $DbDir -Force | Out-Null
}
if (Test-Path $DbPath) {
    Write-Host "[OK] Using existing SQLite database: $DbPath" -ForegroundColor Green
} else {
    Write-Host "[INFO] Database will be initialized on startup: $DbPath" -ForegroundColor Yellow
}

# 3. Detect active local IPv4 addresses
$Ips = Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
    Where-Object { $_.IPAddress -notlike "127.*" -and $_.IPAddress -notlike "169.254.*" } |
    Select-Object InterfaceAlias, IPAddress

$SelectedIp = "127.0.0.1"
if ($Ips -and $Ips.Count -eq 1) {
    $SelectedIp = $Ips[0].IPAddress
    Write-Host "[OK] Detected network ($($Ips[0].InterfaceAlias)): $SelectedIp" -ForegroundColor Green
} elseif ($Ips -and $Ips.Count -gt 1) {
    Write-Host "Multiple network interfaces detected:" -ForegroundColor Yellow
    for ($i = 0; $i -lt $Ips.Count; $i++) {
        Write-Host ("  [{0}] {1} -> {2}" -f ($i + 1), $Ips[$i].InterfaceAlias, $Ips[$i].IPAddress)
    }
    $Choice = Read-Host "Select interface number (default 1)"
    $Idx = if ([string]::IsNullOrWhiteSpace($Choice)) { 0 } else { [int]$Choice - 1 }
    if ($Idx -lt 0 -or $Idx -ge $Ips.Count) { $Idx = 0 }
    $SelectedIp = $Ips[$Idx].IPAddress
    Write-Host "[OK] Selected IP: $SelectedIp" -ForegroundColor Green
} else {
    Write-Host "[WARN] No Wi-Fi/LAN IPv4 detected; binding 0.0.0.0 with localhost fallback." -ForegroundColor Yellow
}

# 4. Check port 8080 availability
$Listening = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
if ($Listening) {
    $Proc = Get-Process -Id $Listening[0].OwningProcess -ErrorAction SilentlyContinue
    if ($Proc -and $Proc.Path -eq $ExePath) {
        Write-Host "[OK] Verified xclone_server.exe is already running on port $Port (PID $($Proc.Id))." -ForegroundColor Green
    } else {
        Write-Host "ERROR: Port $Port is already occupied by '$($Proc.Name)' (PID $($Proc.Id))." -ForegroundColor Red
        exit 1
    }
} else {
    # 5. Check Windows Firewall rule (ask operator before modifying)
    $FwName = "XClone Exhibition Server (TCP $Port / UDP 45808)"
    $ExistingRule = Get-NetFirewallRule -DisplayName $FwName -ErrorAction SilentlyContinue
    if (-not $ExistingRule) {
        Write-Host ""
        Write-Host "Windows Firewall check: No exhibition rule found for xclone_server.exe." -ForegroundColor Yellow
        Write-Host "To let phones on the exhibition Wi-Fi connect wirelessly, we can add a" -ForegroundColor Yellow
        Write-Host "scoped firewall rule ONLY for $ExePath on Private/Local networks." -ForegroundColor Yellow
        $Approve = Read-Host "Add scoped Windows Firewall rule now? (y/N)"
        if ($Approve -match "^[Yy]$") {
            try {
                New-NetFirewallRule -DisplayName $FwName -Direction Inbound -Program $ExePath -Action Allow -Profile Private -Protocol TCP -LocalPort $Port | Out-Null
                New-NetFirewallRule -DisplayName "$FwName UDP" -Direction Inbound -Program $ExePath -Action Allow -Profile Private -Protocol UDP -LocalPort 45808 | Out-Null
                Write-Host "[OK] Scoped firewall rules added." -ForegroundColor Green
            } catch {
                Write-Host "[WARN] Could not add firewall rule (run as Administrator if phones cannot reach $SelectedIp`:$Port)." -ForegroundColor Yellow
            }
        }
    }

    # 6. Configure runtime Inspector Key (never hardcoded)
    if ([string]::IsNullOrWhiteSpace($env:XCLONE_INSPECTOR_KEY)) {
        $PromptKey = Read-Host "Enter private Inspector Access Key (leave blank to generate a random key for this session)"
        if ([string]::IsNullOrWhiteSpace($PromptKey)) {
            $Bytes = New-Object byte[] 12
            [System.Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($Bytes)
            $env:XCLONE_INSPECTOR_KEY = [Convert]::ToBase64String($Bytes)
            Write-Host "[INFO] Generated session Inspector Key: $($env:XCLONE_INSPECTOR_KEY)" -ForegroundColor Cyan
        } else {
            $env:XCLONE_INSPECTOR_KEY = $PromptKey
        }
    }

    # 7. Start C++ backend
    Write-Host "Starting C++ backend on 0.0.0.0:$Port ..." -ForegroundColor Cyan
    $ArgsList = @(
        "--host", "0.0.0.0",
        "--port", "$Port",
        "--db", $DbPath,
        "--web-dir", $WebDir,
        "--exhibition-host", $SelectedIp,
        "--seed"
    )
    Start-Process -FilePath $ExePath -ArgumentList $ArgsList -WorkingDirectory $Root -WindowStyle Minimized | Out-Null
    Start-Sleep -Seconds 2
}

# 8. Verify /health
$HealthUrl = "http://$SelectedIp`:$Port/health"
try {
    $Health = Invoke-RestMethod -Uri $HealthUrl -TimeoutSec 4
    Write-Host "[OK] Backend healthy at $HealthUrl (users=$($Health.users), tweets=$($Health.tweets))" -ForegroundColor Green
} catch {
    Write-Host "ERROR: Backend did not respond at $HealthUrl" -ForegroundColor Red
    exit 1
}

$WebUrl = "http://127.0.0.1:$Port/"
$InspUrl = "http://127.0.0.1:$Port/inspector.html"
$ExhUrl = "http://$SelectedIp`:$Port/exhibition.html"

Write-Host ""
Write-Host "Exhibition URLs:" -ForegroundColor Cyan
Write-Host "  Website:        $WebUrl"
Write-Host "  DSA Inspector:  $InspUrl"
Write-Host "  QR Connect:     $ExhUrl"
Write-Host ""

if (-not $NoBrowser) {
    Start-Process $WebUrl
    Start-Process $InspUrl
    Start-Process $ExhUrl
}
