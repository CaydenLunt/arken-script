<#
.SYNOPSIS
Runs the C suite, formatter tests, VSIX packaging and isolated VS Code checks.
.DESCRIPTION
Windows runner. Finds Git Bash and initializes installed Visual Studio C++ tools
when using cl. Requires Node/npm, cached VSCE and VS Code. Installs no tools.
Run in a child PowerShell process as documented in tests/README.md.
#>
[CmdletBinding()]
param(
    [string]$BashPath,
    [string]$Compiler = $(if ($env:CC) { $env:CC } else { 'cl' }),
    [string]$CodeCommand = 'code.cmd'
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$extensionRoot = Join-Path $repoRoot 'tools\vscode'
$results = [Collections.Generic.List[object]]::new()

function Invoke-Stage([string]$Name, [scriptblock]$Action) {
    Write-Host "`n=== $Name ==="
    try {
        & $Action
        $results.Add([pscustomobject]@{ Stage = $Name; Result = 'PASS' })
    } catch {
        Write-Host "FAIL: $($_.Exception.Message)" -ForegroundColor Red
        $results.Add([pscustomobject]@{ Stage = $Name; Result = 'FAIL' })
    }
}

Push-Location $repoRoot
$previousCompiler = $env:CC
try {
    Invoke-Stage 'C frontend tests' {
        if (-not $BashPath) {
            $git = Get-Command git.exe -ErrorAction SilentlyContinue
            $candidates = @(
                $(if ($git) { Join-Path (Split-Path (Split-Path $git.Source -Parent) -Parent) 'bin\bash.exe' }),
                "$env:ProgramFiles\Git\bin\bash.exe",
                "$env:LOCALAPPDATA\Programs\Git\bin\bash.exe"
            )
            $BashPath = $candidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
        }
        if (-not $BashPath -or -not (Test-Path -LiteralPath $BashPath)) {
            throw 'Git Bash not found. Supply -BashPath with the path to Git for Windows bash.exe.'
        }
        if ($Compiler -in @('cl', 'cl.exe') -and -not (Get-Command $Compiler -ErrorAction SilentlyContinue)) {
            $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
            if (-not (Test-Path -LiteralPath $vswhere)) {
                throw 'MSVC is unavailable. Use a Visual Studio developer shell or supply -Compiler gcc/clang.'
            }
            $installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
            if ($LASTEXITCODE -ne 0 -or -not $installation) { throw 'Visual Studio C++ tools were not found.' }
            Import-Module (Join-Path $installation 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
            Enter-VsDevShell -VsInstallPath $installation -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
        }
        $env:CC = $Compiler
        & $BashPath (Join-Path $PSScriptRoot 'run-tests.sh').Replace('\', '/')
        if ($LASTEXITCODE -ne 0) { throw "C suite exited with code $LASTEXITCODE" }
    }

    Push-Location $extensionRoot
    try {
        Invoke-Stage 'Formatter tests' {
            & npm.cmd test
            if ($LASTEXITCODE -ne 0) { throw "Formatter tests exited with code $LASTEXITCODE" }
        }
        Invoke-Stage 'VSIX packaging' {
            & npm.cmd run package
            if ($LASTEXITCODE -ne 0) { throw "Packaging exited with code $LASTEXITCODE. Ensure the official VSCE packager is cached (see tools/vscode/README.md)." }
        }
        if ($results[$results.Count - 1].Result -eq 'PASS') {
            Invoke-Stage 'VS Code installation and formatting' {
                $shell = (Get-Process -Id $PID).Path
                & $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $extensionRoot 'tests\test-vscode.ps1') -CodeCommand $CodeCommand
                if ($LASTEXITCODE -ne 0) { throw "VS Code checks exited with code $LASTEXITCODE" }
            }
        } else {
            Write-Host 'VS Code checks skipped because packaging failed; an older VSIX will not be tested.'
            $results.Add([pscustomobject]@{ Stage = 'VS Code installation and formatting'; Result = 'SKIPPED' })
        }
    } finally {
        Pop-Location
    }
} finally {
    $env:CC = $previousCompiler
    Pop-Location
}

Write-Host "`n=== Combined results ==="
$results | Format-Table -AutoSize | Out-Host
if (@($results | Where-Object { $_.Result -ne 'PASS' }).Count) { exit 1 }
exit 0
