$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$exePath = Join-Path $projectRoot 'build-ninja\launchboard.exe'
$secretPath = Join-Path $projectRoot '.launchboard-dbpass'
$stdoutLog = Join-Path $env:TEMP 'launchboard-server.log'
$stderrLog = Join-Path $env:TEMP 'launchboard-server-error.log'

if (-not (Test-Path $exePath)) {
    Write-Host 'Launchboard has not been built yet. Follow step 5 in SETUP_GUIDE.md.' -ForegroundColor Yellow
    Read-Host 'Press Enter to close'
    exit 1
}
if (-not (Test-Path $secretPath)) {
    Write-Host 'Local database credentials are not configured. Follow step 6 in SETUP_GUIDE.md.' -ForegroundColor Yellow
    Read-Host 'Press Enter to close'
    exit 1
}

Add-Type -AssemblyName System.Security
$entropy = [Text.Encoding]::UTF8.GetBytes('Launchboard local database credential v1')
$encryptedPassword = [Convert]::FromBase64String((Get-Content -Raw $secretPath).Trim())
$passwordBytes = [Security.Cryptography.ProtectedData]::Unprotect($encryptedPassword, $entropy, [Security.Cryptography.DataProtectionScope]::LocalMachine)
$databasePassword = [Text.Encoding]::UTF8.GetString($passwordBytes)
[Array]::Clear($passwordBytes, 0, $passwordBytes.Length)

$env:DATABASE_DRIVER = 'mysql'
$env:DATABASE_CONNECTION = "DRIVER={MySQL ODBC 26.10 Unicode Driver};SERVER=127.0.0.1;PORT=3306;DATABASE=launchboard;USER=launchboard;PASSWORD=$databasePassword;OPTION=3;"
$env:PORT = '8080'
Remove-Variable databasePassword, encryptedPassword, passwordBytes

try {
    $server = Start-Process -FilePath $exePath -WorkingDirectory $projectRoot -WindowStyle Hidden -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog -PassThru
} catch {
    Write-Host 'Windows Application Control blocked Launchboard because this build is unsigned.' -ForegroundColor Red
    Write-Host 'Ask your IT administrator to sign or allow build-ninja\launchboard.exe, then run this launcher again.'
    Write-Host 'Details: ' $_.Exception.Message
    Read-Host 'Press Enter to close'
    exit 2
}

$ready = $false
for ($attempt = 0; $attempt -lt 20; $attempt++) {
    if ($server.HasExited) { break }
    try {
        $health = Invoke-RestMethod -Uri 'http://127.0.0.1:8080/api/health' -TimeoutSec 1
        if ($health.status -eq 'ok') { $ready = $true; break }
    } catch { Start-Sleep -Milliseconds 500 }
}

if (-not $ready) {
    if ($server.HasExited) {
        Write-Host 'Launchboard stopped during startup. Check the MySQL service and its ODBC driver.' -ForegroundColor Red
        if (Test-Path $stderrLog) { Get-Content $stderrLog -Tail 12 }
    } else {
        Write-Host 'Launchboard did not respond on port 8080. Check whether another app is using that port.' -ForegroundColor Red
    }
    Read-Host 'Press Enter to close'
    exit 3
}

Start-Process 'http://localhost:8080'
Write-Host 'Launchboard is running at http://localhost:8080' -ForegroundColor Green
Write-Host 'This window can stay open. Press Enter here when you are finished to stop the server.'
Read-Host | Out-Null
if (-not $server.HasExited) { Stop-Process -Id $server.Id -Force }
