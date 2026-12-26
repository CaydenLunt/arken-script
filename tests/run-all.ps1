<#
.SYNOPSIS
Runs frontend and Backend tests, formatter tests, VSIX packaging and isolated VS Code checks.
.DESCRIPTION
Windows runner. Finds Git Bash and initializes installed Visual Studio C++ tools
when using cl. Requires Node/npm, locked VSCE installed by npm ci and VS Code. Installs no tools.
Run in a child PowerShell process as documented in tests/README.md.
#>
[CmdletBinding()]
param(
    [string]$BashPath,
    [string]$Compiler = $(if ($env:CC) { $env:CC } else { 'cl' }),
    [string]$CodeCommand = 'code.cmd',
    [Alias('-gen-artifact', 'gen-artifact')]
    [switch]$GenArtifact
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
$extensionRoot = Join-Path $repoRoot 'tools\vscode'
$results = [Collections.Generic.List[object]]::new()

# Windows PowerShell -File binds the double dash as an alias. Direct
# invocation from a PowerShell prompt passes it as a positional string.
if ($BashPath -eq '--gen-artifact') {
    $GenArtifact = $true
    $BashPath = $null
}

function Invoke-CheckCommand([string]$Executable) {
    if (-not $GenArtifact) {
        & $Executable @args
        return
    }
    $command = Get-Command $Executable -CommandType Application | Select-Object -First 1
    # Windows PowerShell wraps redirected native stderr as error records.
    # Let the stage judge the command by exit code, even when it warns.
    $ErrorActionPreference = 'Continue'
    & $command @args 2>&1 | ForEach-Object {
        $log.WriteLine($_.ToString())
        Write-Host $_
    }
}

function Invoke-Stage([string]$Name, [scriptblock]$Action) {
    Write-Host "`n=== $Name ==="
    if ($GenArtifact) { $log.WriteLine("=== $Name ===") }
    try {
        & $Action
        $results.Add([pscustomobject]@{ Stage = $Name; Result = 'PASS' })
    } catch {
        Write-Host "FAIL: $($_.Exception.Message)" -ForegroundColor Red
        if ($GenArtifact) { $log.WriteLine("FAIL: $($_.Exception.Message)") }
        $results.Add([pscustomobject]@{ Stage = $Name; Result = 'FAIL' })
    }
}

Push-Location $repoRoot
$previousCompiler = $env:CC
try {
    if ($GenArtifact) {
        $started = [DateTime]::UtcNow
        $id = 'arken-verification-' + $started.ToString('yyyyMMdd-HHmmss-fffZ')
        New-Item -ItemType Directory -Force -Path (Join-Path $repoRoot artifacts) | Out-Null
        $revision = $state = 'unknown'
        if (Get-Command git.exe -ErrorAction SilentlyContinue) {
            $head = git.exe rev-parse --verify --quiet HEAD
            if ($LASTEXITCODE -eq 0) { $revision = $head }
            $changes = git.exe status --porcelain
            if ($LASTEXITCODE -eq 0) {
                $state = if ($changes) { 'dirty' } else { 'clean' }
            }
        }
        $log = [IO.StringWriter]::new()
    }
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
        Invoke-CheckCommand $BashPath (Join-Path $PSScriptRoot 'run-tests.sh').Replace('\', '/')
        if ($LASTEXITCODE -ne 0) { throw "C suite exited with code $LASTEXITCODE" }
    }

    if ($GenArtifact) {
        $backendStart = [DateTime]::UtcNow
        $offset = $log.GetStringBuilder().Length
    }
    Invoke-Stage 'Backend' {
        Invoke-CheckCommand wsl.exe --exec bash tests/target/native.sh
        if ($LASTEXITCODE -ne 0) { throw "Backend exited with code $LASTEXITCODE" }
    }
    if ($GenArtifact) {
        $backendLog = $log.ToString().Substring($offset)
        $backendEnd = [DateTime]::UtcNow
    }

    Push-Location $extensionRoot
    try {
        Invoke-Stage 'Formatter tests' {
            Invoke-CheckCommand npm.cmd test
            if ($LASTEXITCODE -ne 0) { throw "Formatter tests exited with code $LASTEXITCODE" }
        }
        Invoke-Stage 'VSIX packaging' {
            Invoke-CheckCommand npm.cmd run package
            if ($LASTEXITCODE -ne 0) { throw "Packaging exited with code $LASTEXITCODE. Run npm ci in tools/vscode (see tools/vscode/README.md)." }
        }
        if ($results[$results.Count - 1].Result -eq 'PASS') {
            Invoke-Stage 'VS Code installation and formatting' {
                $shell = (Get-Process -Id $PID).Path
                Invoke-CheckCommand $shell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $extensionRoot 'tests\test-vscode.ps1') -CodeCommand $CodeCommand
                if ($LASTEXITCODE -ne 0) { throw "VS Code checks exited with code $LASTEXITCODE" }
            }
        } else {
            Write-Host 'VS Code checks skipped because packaging failed; an older VSIX will not be tested.'
            if ($GenArtifact) { $log.WriteLine('SKIPPED: VS Code checks require successful packaging.') }
            $results.Add([pscustomobject]@{ Stage = 'VS Code installation and formatting'; Result = 'SKIPPED' })
        }
    } finally {
        Pop-Location
    }
} finally {
    $env:CC = $previousCompiler
    Pop-Location
    if ($GenArtifact -and $log) { $log.Dispose() }
}

Write-Host "`n=== Combined results ==="
$results | Format-Table -AutoSize | Out-Host
$failed = @($results | Where-Object { $_.Result -ne 'PASS' }).Count
if ($GenArtifact) {
    function Write-VerificationReport($heading, $filename, $stages, $content, $start, $end, $toolchain) {
    $outcome = if (@($stages | Where-Object { $_.Result -ne 'PASS' }).Count) { 'FAIL' } else { 'PASS' }
    function Encode-Html([string]$Text) { [Net.WebUtility]::HtmlEncode($Text) }
    $path = Join-Path $repoRoot "artifacts\$filename.html"
    $rows = foreach ($row in $stages) {
        "<tr><td>$(Encode-Html $row.Stage)</td><td class='$($row.Result)'>$($row.Result)</td></tr>"
    }
    $output = $content -replace '\x1b\[[0-9;]*m', ''
    @"
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Arken Script Verification - $heading - $outcome - $($started.ToString('yyyyMMdd-HHmmss-fffZ'))</title>
<style>
body { margin: auto; max-width: 960px; padding: 4vw; font: 16px/1.5 system-ui,sans-serif; color: #172b40 }
header { border-top: 5px solid #126a79; padding-top: 1rem }
h1 { margin: 0; font-size: 1.8rem }
h2 { font-size: 1.15rem; margin: 1.6rem 0 .5rem }
dl { display: grid; grid-template-columns: auto 1fr; gap: .4rem 1rem }
dt, small { color: #496075 }
dd { margin: 0; overflow-wrap: anywhere }
table { width: 100%; border-collapse: collapse }
th, td { text-align: left; padding: .65rem; border-bottom: 1px solid #d5dfe6 }
th { background: #edf3f7 }
.PASS, .FAIL, .SKIPPED { font-weight: 700; color: #08714b }
.FAIL { color: #b12535 }
.SKIPPED { color: #885400 }
pre { padding: 1rem; background: #142638; color: #edf6ff; font-size: .84rem; white-space: pre-wrap; overflow-wrap: anywhere }
@media print { pre { background: white; color: black; padding: 0 } }
</style>
</head>
<body>
<header>
<small>ARKEN SCRIPT / VERIFICATION</small>
<h1>$heading &middot; <span class="$outcome">$outcome</span></h1>
</header>
<dl>
<dt>Started</dt><dd>$($start.ToString('u'))</dd>
<dt>Finished</dt><dd>$($end.ToString('u'))</dd>
<dt>Commit</dt><dd><code>$(Encode-Html $revision)</code> ($state working tree at start)</dd>
<dt>Environment</dt><dd>$(Encode-Html ([Environment]::OSVersion.VersionString)) &middot; PowerShell $($PSVersionTable.PSVersion)</dd>
<dt>Requested compiler</dt><dd>$(Encode-Html $toolchain)</dd>
</dl>
<table>
<thead><tr><th>Stage</th><th>Result</th></tr></thead>
<tbody>
$($rows -join [Environment]::NewLine)
</tbody>
</table>
<h2>Run log</h2>
<pre>$(Encode-Html $output)</pre>
<script>
// Capture a static document before adding local clipboard controls.
document.currentScript.remove();
const source = '<!doctype html>\n' + document.documentElement.outerHTML;
document.body.insertAdjacentHTML('afterbegin', ``
  <aside>
    <style>
      aside { margin-bottom: 1rem }
      button { background: #126a79; color: white; border: none; padding: .6rem 1rem;
               border-radius: 6px; font: inherit; cursor: pointer; margin: 0 .4rem .4rem 0 }
      button:hover { background: #104957 }
      textarea { width: 100%; box-sizing: border-box }
      @media print { aside { display: none } }
    </style>
    <button id="title">Copy artifact title</button>
    <button id="source">Copy HTML source</button>
    <span role="status"></span>
    <textarea hidden readonly rows="4" aria-label="Selected text to copy"></textarea>
  </aside>``);
const feedback = document.querySelector('[role="status"]');
const manual = document.querySelector('textarea');
async function copyField(label, text) {
  manual.hidden = true;
  try {
    await navigator.clipboard.writeText(text);
    feedback.textContent = label + ' copied.';
  } catch {
    manual.value = text;
    manual.hidden = false;
    manual.focus();
    manual.select();
    feedback.textContent = label + ' selected. Press Ctrl+C or Command+C.';
  }
}
document.getElementById('title').onclick = () => copyField('Artifact title', document.title);
document.getElementById('source').onclick = () => copyField('HTML source', source);
</script>
</body>
</html>
"@ | Set-Content -LiteralPath $path -Encoding UTF8
    Write-Host "Verification artifact: $path"
    }
    $backend = $results | Where-Object { $_.Stage -eq 'Backend' }
    Write-VerificationReport 'Backend' ($id.Replace('verification', 'backend')) $backend $backendLog $backendStart $backendEnd 'GCC (WSL)'
    Write-VerificationReport 'Combined checks' $id $results ($log.ToString()) $started ([DateTime]::UtcNow) "$Compiler / GCC (WSL)"
}
if ($failed) { exit 1 }
exit 0
