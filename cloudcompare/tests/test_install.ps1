# Tests the Python installation logic of setup_env.ps1 with a mock installer: nothing
# is downloaded or installed. A temporary copy of the script gets replacement
# functions for discovery, download, verification and Start-Process.
$ErrorActionPreference = 'Stop'
$onWindows = $env:OS -eq 'Windows_NT'
$shell = (Get-Process -Id $PID).Path
$work = Join-Path ([IO.Path]::GetTempPath()) "l2t install test $PID"
$package = Join-Path $work 'package (copy)'
$script:failures = 0
New-Item -ItemType Directory -Force -Path $package | Out-Null
Copy-Item (Join-Path $PSScriptRoot '../python/*') $package -Recurse -Force
Copy-Item (Join-Path $PSScriptRoot '../../python/las2therion') $package -Recurse -Force

$mocks = @'
$OnWindows = $true
function Find-Python {
    if ($script:installerRan -and -not $env:L2T_NO_PYTHON) {
        return [pscustomobject]@{ version = '3.13.17'; executable = 'mock'; problem = '' }
    }
}
function Save-Download([string]$url, [string]$target) { Set-Content -LiteralPath $target -Value 'mock' }
function Test-Installer([string]$path) { }
function Start-Process($FilePath, $ArgumentList, [switch]$Wait, [switch]$PassThru, [switch]$NoNewWindow) {
    $script:installerRan = $true
    Add-Content -LiteralPath (Join-Path $Root 'calls.txt') -Value $ArgumentList
    return [pscustomobject]@{ ExitCode = [int]$env:L2T_EXIT_CODE }
}

'@
$scriptFile = Join-Path $package 'setup_env.ps1'
$source = [IO.File]::ReadAllText($scriptFile)
$at = $source.IndexOf('$lock = $null')
if ($at -lt 0) { throw 'setup_env.ps1 changed: no insertion point' }
[IO.File]::WriteAllText($scriptFile, $source.Insert($at, $mocks))

# Runs the copy as the plugin does: says "go" (unless told otherwise) and closes stdin.
function Run([string]$name, [string]$answer = 'go') {
    $root = Join-Path $work $name
    $info = New-Object Diagnostics.ProcessStartInfo
    $info.FileName = $shell
    $policy = if ($onWindows) { '-ExecutionPolicy Bypass ' } else { '' }
    $info.Arguments = "-NoProfile -NonInteractive $policy-File `"$scriptFile`" -Machine -Yes -Root `"$root`""
    $info.UseShellExecute = $false
    $info.RedirectStandardInput = $true
    $info.RedirectStandardOutput = $true
    $process = [Diagnostics.Process]::Start($info)
    if ($answer) { $process.StandardInput.Write("$answer`n") }
    $process.StandardInput.Close()
    $output = $process.StandardOutput.ReadToEndAsync()
    if (-not $process.WaitForExit(60000)) { $process.Kill(); throw "$name hangs" }
    $calls = Join-Path $root 'calls.txt'
    return [pscustomobject]@{
        Code = $process.ExitCode
        Text = $output.Result
        Calls = @(if (Test-Path -LiteralPath $calls) { Get-Content -LiteralPath $calls })
        Marker = Test-Path -LiteralPath (Join-Path $root 'python-install.pending')
    }
}

function Check([string]$name, [bool]$ok, $result) {
    if ($ok) { Write-Host "PASS  $name" }
    else { $script:failures++; Write-Host "FAIL  $name (exit $($result.Code))`n$($result.Text)`n$($result.Calls)" }
}

function Set-Pending([string]$name) {
    New-Item -ItemType Directory -Force -Path (Join-Path $work $name) | Out-Null
    Set-Content (Join-Path $work "$name/python-install.pending") 'x'
}

$env:L2T_EXIT_CODE = '0'
$env:L2T_NO_PYTHON = $null

$r = Run 'closed' ''
Check 'without "go" nothing is done' ($r.Code -eq 1 -and $r.Calls.Count -eq 0 -and -not $r.Marker) $r

Set-Pending 'interrupted'
$r = Run 'interrupted'
Check 'interrupted install is repaired' ($r.Calls.Count -eq 1 -and $r.Calls[0].StartsWith('/repair ') -and -not $r.Marker) $r

$env:L2T_NO_PYTHON = '1'
$r = Run 'broken'
Check 'unusable result: repair is tried, marker stays' ($r.Code -eq 1 -and $r.Calls.Count -eq 2 -and
    $r.Calls[1].StartsWith('/repair ') -and $r.Marker) $r
$env:L2T_NO_PYTHON = $null

$env:L2T_EXIT_CODE = '1602'
$r = Run 'cancelled'
Check 'failed installer keeps the marker' ($r.Code -eq 1 -and $r.Marker -and $r.Text.Contains('was cancelled')) $r
$env:L2T_EXIT_CODE = '0'

# A process with the installer's name stands for an installer that is still running.
$exeName = if ($onWindows) { 'python-3.13.17-amd64.exe' } else { 'python-3.13.17-amd64' }
$sleeper = if ($onWindows) { "$env:SystemRoot\System32\PING.EXE" }
    else { (Get-Command sleep -CommandType Application | Select-Object -First 1).Source }
$sleepArguments = if ($onWindows) { '-n 120 127.0.0.1' } else { '120' }
foreach ($case in @(
        @{ Name = 'busy-root'; Folder = 'busy-root'; Blocks = $true },
        @{ Name = 'busy-cleanroom'; Folder = 'temp/.cr'; Blocks = $true },
        @{ Name = 'busy-other'; Folder = 'downloads'; Blocks = $false })) {
    $folder = Join-Path $work $case.Folder
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    $fake = Join-Path $folder $exeName
    Copy-Item $sleeper $fake
    $running = Start-Process $fake -ArgumentList $sleepArguments -PassThru
    try {
        Start-Sleep -Seconds 1
        Set-Pending $case.Name
        $r = Run $case.Name
        $refused = $r.Calls.Count -eq 0 -and $r.Text.Contains('still running')
        Check "installer running from $($case.Folder): blocks=$($case.Blocks)" ($refused -eq $case.Blocks) $r
    } finally {
        Stop-Process -Id $running.Id -Force -ErrorAction SilentlyContinue
        $running.WaitForExit()
    }
}

Remove-Item -LiteralPath $work -Recurse -Force
if ($script:failures) { Write-Host "$($script:failures) test(s) failed"; exit 1 }
Write-Host 'All install-logic tests passed'
exit 0
