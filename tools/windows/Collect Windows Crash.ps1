[CmdletBinding()]
param(
    [ValidateSet('Auto', 'Vulkan', 'D3D12')]
    [string]$GraphicsApi = 'Vulkan'
)

# Run outside the game so its exit status survives a failure in the game or driver.
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot 'GoinQuackersRecompiled.exe'
$stamp = (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0, 6)
$report = $null
foreach ($base in @($PSScriptRoot, (Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'GoinQuackersRecompiled'))) {
    try {
        $candidate = Join-Path $base ('Diagnostics/' + $stamp + '-' + $GraphicsApi)
        $null = New-Item -ItemType Directory -Path $candidate -Force
        # Verify write access, including when an existing directory is readable only.
        'Starting diagnostics' | Set-Content -LiteralPath (Join-Path $candidate 'exit-report.txt') -Encoding UTF8
        $report = $candidate
        break
    } catch { }
}
if (-not $report) { throw 'Cannot create a diagnostic report beside the game or in LocalAppData.' }

$started = Get-Date
$details = @(
    ('Graphics API for this run: ' + $GraphicsApi)
    ('Started: ' + $started.ToString('o'))
)
$runnerStatus = 0
try {
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
        throw 'Place these diagnostic files beside GoinQuackersRecompiled.exe, then try again.'
    }
    $details += 'Game SHA256: ' + (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
    Write-Host ('Starting the game with ' + $GraphicsApi + '. Reproduce the failure, or close the game to finish.')
    $game = New-Object System.Diagnostics.Process
    $game.StartInfo.FileName = $exe
    $game.StartInfo.WorkingDirectory = $PSScriptRoot
    $game.StartInfo.Arguments = '--graphics-api ' + $GraphicsApi
    $game.StartInfo.UseShellExecute = $false
    if (-not $game.Start()) { throw 'Windows did not start the game.' }
    $details += 'Process ID: ' + $game.Id
    $game.WaitForExit()
    $code = $game.ExitCode
    $hex = [BitConverter]::ToUInt32([BitConverter]::GetBytes([int]$code), 0).ToString('X8')
    $details += 'Process exit code: ' + $code + ' (0x' + $hex + ')'
    $game.Dispose()
} catch {
    $details += 'Launcher error: ' + $_.Exception.Message
    $runnerStatus = 1
}
$ended = Get-Date
$details += 'Ended: ' + $ended.ToString('o')
$details += 'A zero exit code alone does not prove that gameplay succeeded.'
$details | Set-Content -LiteralPath (Join-Path $report 'exit-report.txt') -Encoding UTF8

# Preserve this run's log. The game can fall back to LocalAppData in a read-only folder.
$logs = @(
    foreach ($name in @('GoinQuackers-session.log', 'GoinQuackers-launcher.log')) {
        Join-Path (Join-Path $PSScriptRoot 'logs') $name
        Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) ('GoinQuackersRecompiled/logs/' + $name)
        Join-Path $PSScriptRoot $name
        Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) ('GoinQuackersRecompiled/' + $name)
    }
)
$logIndex = 0
foreach ($log in ($logs | Select-Object -Unique)) {
    if ((Test-Path -LiteralPath $log -PathType Leaf) -and (Get-Item -LiteralPath $log).LastWriteTime -ge $started.AddSeconds(-2)) {
        $logIndex++
        Copy-Item -LiteralPath $log -Destination (Join-Path $report ('session-' + $logIndex + '.log'))
    }
}

# Windows may record a failure that bypassed the game's own exception handler.
try {
    Start-Sleep -Seconds 2
    $events = @(Get-WinEvent -FilterHashtable @{
        LogName = 'Application'; Id = @(1000, 1001, 1026)
        StartTime = $started.AddSeconds(-2); EndTime = (Get-Date)
    } -ErrorAction Stop | Where-Object {
        $_.Message -like '*GoinQuackersRecompiled.exe*' -or
        $_.ToXml() -like '*GoinQuackersRecompiled.exe*'
    } | Select-Object TimeCreated, Id, ProviderName, Message)
    ConvertTo-Json -InputObject $events -Depth 4 | Set-Content -LiteralPath (Join-Path $report 'windows-events.json') -Encoding UTF8
} catch {
    ('Windows event query: ' + $_.Exception.Message) | Set-Content -LiteralPath (Join-Path $report 'windows-events.txt') -Encoding UTF8
}

try {
    $archive = $report + '.zip'
    Compress-Archive -LiteralPath $report -DestinationPath $archive -CompressionLevel Optimal
    Write-Host ('Report ZIP: ' + $archive)
} catch {
    Write-Host ('Could not create ZIP: ' + $_.Exception.Message)
    Write-Host ('Report folder: ' + $report)
    $runnerStatus = 1
}
exit $runnerStatus
