param(
    [switch]$RemoveFirewallRule
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$ExePath = Join-Path $Root "backend\build\Release\xclone_server.exe"

$Procs = Get-Process -Name "xclone_server" -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $ExePath }
if (-not $Procs) {
    Write-Host "[INFO] No running exhibition xclone_server.exe process found." -ForegroundColor Yellow
} else {
    foreach ($p in $Procs) {
        Stop-Process -Id $p.Id -Force
        Write-Host "[OK] Stopped xclone_server.exe (PID $($p.Id))." -ForegroundColor Green
    }
}

if ($RemoveFirewallRule) {
    $FwName = "XClone Exhibition Server (TCP 8080 / UDP 45808)"
    Remove-NetFirewallRule -DisplayName $FwName -ErrorAction SilentlyContinue
    Remove-NetFirewallRule -DisplayName "$FwName UDP" -ErrorAction SilentlyContinue
    Write-Host "[OK] Removed temporary exhibition firewall rules." -ForegroundColor Green
}
