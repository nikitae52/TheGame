$ErrorActionPreference = 'Stop'
$projectPath = $PSScriptRoot
$enginePath = 'C:\Program Files\Epic Games\UE_5.8\Engine'
$dotnetPath = Join-Path $enginePath 'Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe'
$launcherProject = Join-Path $projectPath 'tools\WorkspaceBuild\WorkspaceBuild.csproj'
$previousDotnetHome = $env:DOTNET_CLI_HOME
try {
    $env:DOTNET_CLI_HOME = Join-Path $projectPath 'Saved\Dotnet'
    & $dotnetPath build $launcherProject --nologo --verbosity quiet
    if ($LASTEXITCODE -ne 0) { throw 'Could not build workspace build launcher.' }
    $launcherDll = Join-Path $projectPath 'tools\WorkspaceBuild\bin\Debug\net10.0\WorkspaceBuild.dll'
    & $dotnetPath $launcherDll $enginePath $projectPath TheGameEditor Win64 Development "-rootdirectory=$(Split-Path -Parent $enginePath)" "-Project=$projectPath\TheGame.uproject" "-Log=$projectPath\docs\native_build.log" -NoEngineChanges -NoHotReloadFromIDE -NoUBA -NoXGE -NoSNDBS -NoFASTBuild -MaxParallelActions=1
    if ($LASTEXITCODE -ne 0) { throw "Unreal build failed with exit code $LASTEXITCODE. See docs/native_build.log." }
} finally {
    $env:DOTNET_CLI_HOME = $previousDotnetHome
}
