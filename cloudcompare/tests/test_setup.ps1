# Tests of cloudcompare/python/setup_env.ps1. Needs an x64 Python 3.13 on the machine and access
# to PyPI. Everything is created in a temporary folder whose path contains spaces.
# It does not install Python.
$ErrorActionPreference = 'Stop'
$onWindows = $env:OS -eq 'Windows_NT'
$shell = (Get-Process -Id $PID).Path
$temp = [IO.Path]::GetTempPath()
$work = Join-Path $temp "l2t setup test $PID"
$package = Join-Path $work 'package (copy)'
$root = Join-Path $work 'user data'
$script:failures = 0

New-Item -ItemType Directory -Force -Path $package | Out-Null
Copy-Item (Join-Path $PSScriptRoot '../python/*') $package -Recurse -Force
Copy-Item (Join-Path $PSScriptRoot '../../python/las2therion') $package -Recurse -Force

function Run([string[]]$extra = @()) {
    $arguments = @('-NoProfile', '-NonInteractive')
    if ($onWindows) { $arguments += '-ExecutionPolicy', 'Bypass' }
    $arguments += '-File', (Join-Path $package 'setup_env.ps1'), '-Machine', '-Root', $root
    $output = 'go' | & $shell @arguments @extra
    return [pscustomobject]@{ Code = $LASTEXITCODE; Text = ($output -join "`n") }
}

function Expect([string]$name, $result, [int]$code, [string[]]$contains, [string[]]$lacks) {
    $ok = $result.Code -eq $code
    foreach ($text in $contains) { $ok = $ok -and $result.Text.Contains($text) }
    foreach ($text in $lacks) { $ok = $ok -and -not $result.Text.Contains($text) }
    if ($ok) { Write-Host "PASS  $name" }
    else { $script:failures++; Write-Host "FAIL  $name (exit $($result.Code))`n$($result.Text)" }
}

# A Store alias on PATH must not be started.
$aliases = Join-Path $work 'Microsoft/WindowsApps'
$aliasRan = Join-Path $work 'alias-ran'
New-Item -ItemType Directory -Force -Path $aliases | Out-Null
foreach ($name in 'python', 'python3', 'python3.13') {
    if ($onWindows) { Set-Content (Join-Path $aliases "$name.cmd") "@echo off`r`necho ran>`"$aliasRan`"`r`nexit /b 9009" }
    else {
        Set-Content (Join-Path $aliases $name) "#!/bin/sh`ntouch '$aliasRan'`nexit 9009"
        chmod +x (Join-Path $aliases $name)
    }
}
$oldPath = $env:PATH
$env:PATH = $aliases + [IO.Path]::PathSeparator + $env:PATH
Expect 'Store aliases are skipped' (Run '-Check') 2 'Skipping Store alias'
if (Test-Path -LiteralPath $aliasRan) { $script:failures++; Write-Host 'FAIL  a Store alias was executed' }
$env:PATH = $oldPath

# setup.bat: from the plugin folder and from the package root, both with spaces.
if ($onWindows) {
    $unpacked = Join-Path $work 'unpacked package (x64)'
    $inner = Join-Path $unpacked 'plugins\Las2Therion_python'
    New-Item -ItemType Directory -Force -Path $inner | Out-Null
    Copy-Item (Join-Path $package '*') $inner -Recurse
    Copy-Item (Join-Path $package 'setup.bat') $unpacked
    $env:LAS2THERION_NO_PAUSE = '1'
    foreach ($bat in (Join-Path $package 'setup.bat'), (Join-Path $unpacked 'setup.bat')) {
        $log = Join-Path $work 'bat.log'
        $process = Start-Process cmd.exe -ArgumentList "/d /s /c `"`"$bat`" -Check -Root `"$root`"`"" `
            -Wait -PassThru -NoNewWindow -RedirectStandardOutput $log
        $result = [pscustomobject]@{ Code = $process.ExitCode; Text = (Get-Content -LiteralPath $log) -join "`n" }
        Expect "setup.bat in $(Split-Path $bat)" $result 2 'Environment location:', 'code 2'
    }
    $env:LAS2THERION_NO_PAUSE = $null
} else { Write-Host 'SKIP  setup.bat (Windows only)' }

$venv = Join-Path $root '.venv'
$venvPython = Join-Path $venv $(if ($onWindows) { 'Scripts\python.exe' } else { 'bin/python' })
$marker = Join-Path $venv 'marker'

Expect 'check before setup changes nothing' (Run '-Check') 2 '##L2T|env|missing', '##L2T|python|found'
if (Test-Path -LiteralPath $root) { $script:failures++; Write-Host 'FAIL  -Check created files' }

Expect 'first setup' (Run) 0 '##L2T|stage|venv|', '##L2T|stage|deps|', '##L2T|deps|installed'
Set-Content -LiteralPath $marker -Value 'survives unless the environment is recreated'

Expect 'second setup does nothing' (Run) 0 'Nothing to do' '##L2T|stage|venv|', '##L2T|stage|deps|'
Expect 'check after setup' (Run '-Check') 0 '##L2T|env|created', '##L2T|deps|installed'

& $venvPython -m pip uninstall -y -q scipy
Expect 'missing dependency is detected' (Run '-Check') 2 '##L2T|deps|missing'
Expect 'missing dependency is restored' (Run) 0 '##L2T|deps|installed' '##L2T|stage|venv|'

$numpy = & $venvPython -c 'import numpy, os; print(os.path.dirname(numpy.__file__))'
Remove-Item -LiteralPath (Join-Path $numpy '__init__.py')
Set-Content -LiteralPath (Join-Path $numpy '__init__.py') -Value 'raise ImportError(1)'
Expect 'broken dependency is detected' (Run '-Check') 2 '##L2T|deps|missing'
Expect 'broken dependency is repaired' (Run) 0 'Repairing dependencies', '##L2T|deps|installed'
if (-not (Test-Path -LiteralPath $marker)) { $script:failures++; Write-Host 'FAIL  environment was recreated' }

Remove-Item -LiteralPath $venvPython -Force
Expect 'damaged environment is detected' (Run '-Check') 2 '##L2T|env|damaged'
Expect 'damaged environment is recreated' (Run) 0 '##L2T|stage|venv|', '##L2T|deps|installed'

New-Item -ItemType Directory -Force -Path $root | Out-Null
$held = [IO.File]::Open((Join-Path $root 'setup.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
Expect 'concurrent setup is refused' (Run) 1 'already running'
$held.Dispose()

Remove-Item -LiteralPath (Join-Path $package 'requirements.txt')
Expect 'incomplete package is reported' (Run) 1 '##L2T|error|', 'requirements.txt is missing'

Remove-Item -LiteralPath $work -Recurse -Force
if ($script:failures) { Write-Host "$($script:failures) test(s) failed"; exit 1 }
Write-Host 'All setup tests passed'
exit 0  # not the exit code of the last setup run, which CI would report
