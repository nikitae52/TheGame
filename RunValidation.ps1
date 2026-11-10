param([switch]$Capture)
$ErrorActionPreference = 'Stop'
$projectPath = $PSScriptRoot
$editorPath = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$reportPath = Join-Path $projectPath 'docs\runtime_validation.json'
$logPath = Join-Path $projectPath 'docs\runtime_validation.log'
$arguments = @("`"$projectPath\TheGame.uproject`"", '/Game/Prototype/Maps/L_Exploration', '-game', '-unattended', '-nosound', '-NoSplash', '-JRPGSmokeTest', '-ShaderWorkingDir=Saved/Shaders', '-ExecCmds=DisableAllScreenMessages', "`"-abslog=$logPath`"")
if ($Capture) { $arguments += @('-JRPGCapture', '-windowed', '-ResX=1280', '-ResY=720', '-RenderOffscreen') }
else { $arguments += '-nullrhi' }
if (Test-Path -LiteralPath $reportPath) { Move-Item -LiteralPath $reportPath -Destination ($reportPath + '.' + (Get-Date -Format 'yyyyMMdd_HHmmss') + '.bak') }
$process = Start-Process -FilePath $editorPath -ArgumentList $arguments -WorkingDirectory $projectPath -WindowStyle Hidden -PassThru
Write-Output "Validation process: $($process.Id). Log: $logPath"
$completed = $process.WaitForExit(1200000)
if (-not $completed) { throw "Validation timed out. Inspect process $($process.Id) and $logPath." }
if ($process.ExitCode -ne 0) { throw "Validation process failed with exit code $($process.ExitCode). Inspect $logPath." }
if (-not (Test-Path -LiteralPath $reportPath)) { throw "Validation produced no report; exit code $($process.ExitCode). Inspect $logPath." }
$report = Get-Content -Raw -LiteralPath $reportPath | ConvertFrom-Json
$report | ConvertTo-Json
if (-not $report.passed) { throw 'Encounter validation failed.' }
