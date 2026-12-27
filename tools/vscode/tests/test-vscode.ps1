param(
    [string]$Vsix = 'arken-script-0.3.0.vsix',
    [string]$CodeCommand = 'code.cmd'
)
$ErrorActionPreference = 'Stop'
$extensionRoot = Split-Path $PSScriptRoot -Parent
$vsixPath = (Resolve-Path (Join-Path $extensionRoot $Vsix)).Path
$codeCli = (Get-Command $CodeCommand -ErrorAction Stop).Source
$codeExe = Join-Path (Split-Path (Split-Path $codeCli -Parent) -Parent) 'Code.exe'
if (-not (Test-Path -LiteralPath $codeExe)) { throw "Cannot locate Code.exe beside $codeCli" }
$runRoot = Join-Path $extensionRoot ('.test-vscode\' + [Guid]::NewGuid().ToString('N'))
$userData = Join-Path $runRoot 'user-data'
$extensions = Join-Path $runRoot 'extensions'
New-Item -ItemType Directory -Path $runRoot -Force | Out-Null
Write-Output "Isolated test artifacts: $runRoot"
& $codeCli --user-data-dir $userData --extensions-dir $extensions --install-extension $vsixPath
if ($LASTEXITCODE -ne 0) { throw 'VSIX installation failed' }
$installed = & $codeCli --user-data-dir $userData --extensions-dir $extensions --list-extensions --show-versions
if ($LASTEXITCODE -ne 0 -or $installed -notcontains 'arken-local.arken-script@0.3.0') {
    throw "Installed version not found: $installed"
}
$installedPath = Join-Path $extensions 'arken-local.arken-script-0.3.0'
if (-not (Test-Path -LiteralPath (Join-Path $installedPath 'package.json'))) {
    throw "Missing installed extension at $installedPath"
}
$previousTestDir = $env:ARK_VSCODE_TEST_DIR
$previousElectronMode = $env:ELECTRON_RUN_AS_NODE
try {
    $workspace = Join-Path $runRoot 'workspace'
    New-Item -ItemType Directory -Path $workspace | Out-Null
    $env:ARK_VSCODE_TEST_DIR = $workspace
    $env:ELECTRON_RUN_AS_NODE = $null
    $arguments = @(
        '--user-data-dir', ('"' + $userData + '"'),
        '--extensions-dir', ('"' + $extensions + '"'),
        ('--extensionDevelopmentPath="' + $installedPath + '"'),
        ('--extensionTestsPath="' + (Join-Path $PSScriptRoot 'extension-host.js') + '"'),
        '--skip-welcome', '--skip-release-notes', '--disable-updates',
        '--disable-workspace-trust', '--disable-telemetry', '--new-window', ('"' + $workspace + '"')
    )
    $process = Start-Process -FilePath $codeExe -ArgumentList $arguments -WindowStyle Hidden -PassThru `
        -RedirectStandardOutput (Join-Path $runRoot 'stdout.log') `
        -RedirectStandardError (Join-Path $runRoot 'stderr.log')
    # Retain the process handle so ExitCode remains available after it exits.
    $processHandle = $process.Handle
    if (-not $process.WaitForExit(90000)) {
        Stop-Process -Id $process.Id
        throw 'VS Code test host timed out after 90 seconds; inspect the retained logs'
    }
    $process.Refresh()
    Get-Content (Join-Path $runRoot 'stdout.log') -Tail 8
    Get-Content (Join-Path $runRoot 'stderr.log') -Tail 8
    if ($process.ExitCode -ne 0) { throw "VS Code tests failed: $($process.ExitCode)" }
    if (-not (Test-Path -LiteralPath (Join-Path $workspace 'passed.json'))) {
        throw 'VS Code exited without the test success marker'
    }
    Get-Content (Join-Path $workspace 'passed.json')
    Write-Output 'PASS: isolated VSIX installation and VS Code extension-host checks'
} finally {
    $env:ARK_VSCODE_TEST_DIR = $previousTestDir
    $env:ELECTRON_RUN_AS_NODE = $previousElectronMode
}
