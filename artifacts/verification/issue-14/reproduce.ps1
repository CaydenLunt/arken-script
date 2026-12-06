$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio C++ tools not found' }
Import-Module (Join-Path $installation 'Common7/Tools/Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $installation -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
Push-Location $repo
try {
    git rev-parse HEAD | Set-Content (Join-Path $PSScriptRoot 'revision.txt')
    $env:CC = 'cl'
    & 'C:/Program Files/Git/bin/bash.exe' tests/run-tests.sh 2>&1 | Tee-Object -FilePath (Join-Path $PSScriptRoot 'full-suite.log')
    if ($LASTEXITCODE -ne 0) { throw 'C suite failed' }
    Push-Location $PSScriptRoot
    try {
        & cl.exe /nologo /std:c11 /W4 /WX /TC probe.c ../../../compiler/frontend/lexer/lexer.c /Fe:probe.exe 2>&1 | Tee-Object -FilePath build.log
        if ($LASTEXITCODE -ne 0) { throw 'Probe build failed' }
        & ./probe.exe | Tee-Object -FilePath probe.log
        if ($LASTEXITCODE -ne 0) { throw 'Probe failed' }
    } finally { Pop-Location }
    Get-FileHash -Algorithm SHA256 -LiteralPath compiler/frontend/lexer/lexer.c,compiler/frontend/lexer/lexer.h,tests/lexer/test_lexer.c,tests/run-tests.sh,(Join-Path $PSScriptRoot 'probe.c') | Select-Object Path,Hash | ConvertTo-Json | Set-Content (Join-Path $PSScriptRoot 'source-hashes.json')
} finally { Pop-Location }
