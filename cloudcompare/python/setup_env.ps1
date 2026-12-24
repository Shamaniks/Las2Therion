# Creates the per-user Las2Therion Python environment. Used by the plugin's
# "Setup Python Environment" button and by setup.bat. Keep this file ASCII:
# Windows PowerShell 5.1 reads files without a BOM in the ANSI code page.
#
# Exit codes: 0 ready, 1 failed, 2 not ready (-Check), 3 Python must be installed
# and no consent was given.
[CmdletBinding()]
param(
    [switch]$Check,    # report the state, change nothing
    [switch]$Yes,      # install Python without asking
    [switch]$Machine,  # "##L2T|key|value" lines for the plugin
    [string]$Root      # default: %LOCALAPPDATA%\Las2Therion
)

$ErrorActionPreference = 'Stop'

# The last 3.13 release with a Windows installer (later ones are source only).
# URL and SHA-256 as published on python.org/downloads/release/python-31317/
$PythonVersion = '3.13.17'
$InstallerUrl = "https://www.python.org/ftp/python/$PythonVersion/python-$PythonVersion-amd64.exe"
$InstallerSha256 = '5da012101ba2e17113a9a1cd901e9ce1441086f2b7ecb5de06ec94163899a190'

$OnWindows = $env:OS -eq 'Windows_NT'
if (-not $Root) {
    if (-not $env:LOCALAPPDATA) { Write-Host 'LOCALAPPDATA is not set.'; exit 1 }
    $Root = Join-Path $env:LOCALAPPDATA 'Las2Therion'
}
$Venv = Join-Path $Root '.venv'
$VenvPython = Join-Path $Venv $(if ($OnWindows) { 'Scripts\python.exe' } else { 'bin/python' })
$pipUpgrade = Join-Path $Venv 'pip-upgrade.pending'  # pip is replacing itself
$Requirements = Join-Path $PSScriptRoot 'requirements.txt'
$Probe = Join-Path $PSScriptRoot 'setup_probe.py'
$script:LogFile = $null
# Exists from just before the Python installer starts until its result is verified.
$InstallMarker = Join-Path $Root 'python-install.pending'
$DownloadStallSeconds = 60
$OwnPythonDir = if ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'Programs\Python\Python313' }

# A host application (CloudCompare's Python plugin, conda, ...) must not leak into
# the interpreters started here.
foreach ($name in 'PYTHONHOME', 'PYTHONPATH', 'PYTHONSTARTUP', 'VIRTUAL_ENV', '__PYVENV_LAUNCHER__', 'PIP_TARGET', 'PIP_PREFIX') {
    [Environment]::SetEnvironmentVariable($name, $null)
}
$env:PYTHONUTF8 = '1'
$env:PYTHONDONTWRITEBYTECODE = '1'
$env:PIP_USER = '0'
# Stops the newer "py" (Python install manager) from installing on its own.
$env:PYTHON_MANAGER_AUTOMATIC_INSTALL = 'false'

try { [Console]::OutputEncoding = New-Object Text.UTF8Encoding $false } catch { }
if ($Machine) {
    $script:Out = New-Object IO.StreamWriter([Console]::OpenStandardOutput(), (New-Object Text.UTF8Encoding $false))
    $script:Out.AutoFlush = $true
    # The plugin says "go" once it controls this process and all its future children.
    # Nothing may be started before that.
    if ([Console]::In.ReadLine() -ne 'go') { exit 1 }
}

function Write-Line([string]$text) {
    # Never fails: the plugin may have closed while the Python installer is running.
    if ($script:LogFile) { try { Add-Content -LiteralPath $script:LogFile -Value $text -Encoding UTF8 } catch { } }
    if ($Machine) { try { $script:Out.WriteLine($text) } catch { } } else { Write-Host $text }
}

function Send([string]$key, [string]$value) {
    if ($Machine) { Write-Line "##L2T|$key|$($value -replace '[\r\n]+', ' ')" }
}

function Set-Stage([string]$id, [string]$text) {
    Send 'stage' "$id|$text"
    if (-not $Machine) { Write-Line ''; Write-Line "== $text" }
    elseif ($script:LogFile) { Add-Content -LiteralPath $script:LogFile -Value "== $text" -Encoding UTF8 }
}

# Runs a program, returns its exit code and output. -Echo also shows the output.
function Invoke-Tool([string]$file, [string[]]$arguments, [switch]$Echo) {
    $lines = New-Object Collections.Generic.List[string]
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'  # 5.1 turns stderr lines into errors
    $code = -1
    try {
        $global:LASTEXITCODE = -1
        & $file @arguments 2>&1 | ForEach-Object {
            # 5.1 shows an empty stderr line as "System.Management.Automation.RemoteException".
            $line = if ($_ -is [Management.Automation.ErrorRecord]) { $_.Exception.Message } else { "$_" }
            $lines.Add($line)
            if ($Echo) { Write-Line $line }
        }
        $code = $global:LASTEXITCODE
    } catch {
        $lines.Add("$_")
    } finally {
        $ErrorActionPreference = $previous
    }
    return [pscustomobject]@{ Code = $code; Lines = $lines }
}

# An installer that an earlier setup.bat run left behind (the plugin's own runs are
# killed as a whole). Matched by path: it runs from our folder, or from the copy the
# installer makes of itself in a ".cr" temporary folder.
function Test-InstallerRunning {
    $processes = Get-Process -Name 'python-3.13.*-amd64' -ErrorAction SilentlyContinue
    foreach ($process in $processes) {
        $path = $process.Path
        if (-not $path -or $path -match '[\\/]\.cr[\\/]' -or
            $path.StartsWith($Root + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
            return $true
        }
    }
    return $false
}

# Details of an interpreter, or $null if it does not run.
function Get-PythonInfo([string]$exe) {
    $result = Invoke-Tool $exe @('-E', '-s', $Probe, 'info')
    if ($result.Code -ne 0) { return $null }
    $json = $result.Lines | Where-Object { $_.StartsWith('{') } | Select-Object -Last 1
    if (-not $json) { return $null }
    return $json | ConvertFrom-Json
}

# Files in WindowsApps are Store "app execution aliases". Running one without the app
# installed opens Microsoft Store, so they are never started. (A real Store Python is
# not usable either, see setup_probe.py.)
function Test-StoreAlias([string]$path) {
    return $path -match '[\\/]WindowsApps[\\/]'
}

function Get-PythonCandidates {
    # 1. PATH
    foreach ($name in 'python', 'python3', 'python3.13') {
        Get-Command $name -CommandType Application -All -ErrorAction SilentlyContinue |
            ForEach-Object { $_.Source }
    }
    if (-not $OnWindows) { return }
    # 2. Windows Python Launcher
    $launcher = Get-Command py.exe -CommandType Application -All -ErrorAction SilentlyContinue |
        Where-Object { -not (Test-StoreAlias $_.Source) } | Select-Object -First 1
    if ($launcher) {
        $result = Invoke-Tool $launcher.Source @('-3.13', '-X', 'utf8', '-c', 'import sys; print(sys.executable)')
        if ($result.Code -eq 0) { $result.Lines | Select-Object -Last 1 }
    }
    # 3. Registry (PEP 514), then the default install folders
    foreach ($hive in 'HKCU:\Software', 'HKLM:\Software') {
        foreach ($tag in '3.13', '3.13-64') {
            $key = "$hive\Python\PythonCore\$tag\InstallPath"
            if (Test-Path $key) {
                $item = Get-ItemProperty $key
                if ($item.ExecutablePath) { $item.ExecutablePath }
                elseif ($item.'(default)') { Join-Path $item.'(default)' 'python.exe' }
            }
        }
    }
    if ($OwnPythonDir) { Join-Path $OwnPythonDir 'python.exe' }
    if ($env:ProgramFiles) { Join-Path $env:ProgramFiles 'Python313\python.exe' }
    # Python install manager (its "py" is a WindowsApps alias, skipped above)
    if ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'Python\pythoncore-3.13-64\python.exe' }
}

function Find-Python {
    $seen = @{}
    foreach ($candidate in Get-PythonCandidates) {
        if (-not $candidate -or $seen.ContainsKey($candidate)) { continue }
        $seen[$candidate] = $true
        if (Test-StoreAlias $candidate) { Write-Line "Skipping Store alias $candidate"; continue }
        if (-not (Test-Path -LiteralPath $candidate -PathType Leaf)) { continue }
        $info = Get-PythonInfo $candidate
        if (-not $info) { continue }
        if ($info.problem) { Write-Line "Skipping $candidate ($($info.version): $($info.problem))"; continue }
        if ($script:DistrustOwnInstall -and $OwnPythonDir -and
            $info.executable.StartsWith($OwnPythonDir, [StringComparison]::OrdinalIgnoreCase)) {
            Write-Line "Skipping $candidate (its installation did not finish)"
            continue
        }
        return $info
    }
    return $null
}

function Save-Download([string]$url, [string]$target) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $partial = "$target.part"
    $response = $null; $source = $null; $sink = $null
    try {
        $request = [Net.WebRequest]::Create($url)
        $request.Proxy.Credentials = [Net.CredentialCache]::DefaultCredentials
        $request.Timeout = 1000 * $DownloadStallSeconds  # waiting for the server to answer
        $response = $request.GetResponse()
        $total = $response.ContentLength
        $source = $response.GetResponseStream()
        $sink = [IO.File]::Create($partial)
        $buffer = New-Object byte[] 262144
        $done = 0; $shown = -10
        while ($true) {
            # A stream timeout is not honoured by every .NET version, so wait explicitly.
            $pending = $source.ReadAsync($buffer, 0, $buffer.Length)
            if (-not $pending.Wait(1000 * $DownloadStallSeconds)) { throw "no data for $DownloadStallSeconds seconds" }
            $read = $pending.Result
            if ($read -le 0) { break }
            $sink.Write($buffer, 0, $read)
            $done += $read
            if ($total -gt 0) {
                $percent = [int][Math]::Floor(100 * $done / $total)
                Send 'progress' "$percent"
                if (-not $Machine -and $percent -ge $shown + 10) { Write-Line "  $percent%"; $shown = $percent }
            }
        }
        if ($total -gt 0 -and $done -ne $total) { throw 'the connection closed early' }
        $sink.Dispose()
        Move-Item -LiteralPath $partial -Destination $target -Force
    } catch {
        throw "Could not download Python from python.org ($($_.Exception.Message)). Check the internet connection or proxy and retry."
    } finally {
        if ($sink) { $sink.Dispose() }
        if ($source) { $source.Dispose() }
        if ($response) { $response.Dispose() }
        # Gone already after success; a killed process is covered at the next start.
        Remove-Item -LiteralPath $partial -Force -ErrorAction SilentlyContinue
    }
}

function Test-Installer([string]$path) {
    $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    if ($hash -ne $InstallerSha256) {
        throw 'The downloaded Python installer does not match the checksum published by python.org. It was not run.'
    }
    $signature = Get-AuthenticodeSignature -LiteralPath $path
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN="?Python Software Foundation') {
        throw "The digital signature of the Python installer is not valid ($($signature.Status)). It was not run."
    }
}

# /repair also completes an interrupted installation; a plain run of an already
# registered version only "modifies" it. With nothing registered it installs.
function Invoke-Installer([string]$installer, [bool]$repair) {
    $installLog = Join-Path $Root 'python-install.log'
    # Per user, no administrator rights. The launcher is left out because by default
    # it installs for all users. PATH is not modified.
    $arguments = "/quiet InstallAllUsers=0 Include_launcher=0 PrependPath=0 Include_pip=1 Include_test=0 /log `"$installLog`""
    if ($repair) { $arguments = "/repair $arguments" }
    # -NoNewWindow starts it directly (not through the shell), so it is our child
    # and is stopped together with this script.
    $process = Start-Process -FilePath $installer -ArgumentList $arguments -Wait -PassThru -NoNewWindow
    switch ($process.ExitCode) {
        0 { }
        3010 { Write-Line 'The installer asks for a restart of Windows.' }
        1602 { throw 'The Python installation was cancelled.' }
        1618 { throw 'Another installation is running. Wait for it to finish and retry.' }
        default { throw "The Python installer failed with code $($process.ExitCode). Log: $installLog" }
    }
}

function Install-Python {
    if (-not $OnWindows) { throw 'Python 3.13 was not found. Automatic installation is available on Windows only.' }
    foreach ($module in 'Microsoft.PowerShell.Security', 'Microsoft.PowerShell.Utility') {
        # A PSModulePath inherited from PowerShell 7 can hide the built-in modules.
        Import-Module (Join-Path $PSHOME "Modules\$module") -ErrorAction SilentlyContinue
    }
    $installer = Join-Path $Root "python-$PythonVersion-amd64.exe"

    Set-Stage 'download' "Downloading Python $PythonVersion..."
    $cached = (Test-Path -LiteralPath $installer) -and
        ((Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash -eq $InstallerSha256)
    if (-not $cached) { Save-Download $InstallerUrl $installer }
    try { Test-Installer $installer }
    catch { Remove-Item -LiteralPath $installer -Force; throw }

    Set-Stage 'install_python' 'Installing Python for your user account...'
    $interrupted = Test-Path -LiteralPath $InstallMarker
    Set-Content -LiteralPath $InstallMarker -Value (Get-Date -Format s)

    Invoke-Installer $installer $interrupted
    $script:DistrustOwnInstall = $false
    $python = Find-Python
    if (-not $python -and -not $interrupted) {
        # Python may be registered as installed although its files are gone.
        Write-Line 'No working Python after installing; repairing.'
        Invoke-Installer $installer $true
        $python = Find-Python
    }
    if (-not $python) {
        throw "Python was installed but no working 3.13 was found. Repair or remove Python 3.13 in Settings > Apps, then retry. Log: $(Join-Path $Root 'python-install.log')"
    }
    Remove-Item -LiteralPath $InstallMarker -Force
    Remove-Item -LiteralPath $installer -Force -ErrorAction SilentlyContinue
    return $python
}

function Invoke-Pip([string[]]$arguments) {
    $all = @('-E', '-s', '-m', 'pip', '--disable-pip-version-check', '--no-input') + $arguments
    $result = Invoke-Tool $VenvPython $all -Echo
    if ($result.Code -ne 0) {
        $text = $result.Lines -join "`n"
        $hint = 'See the details for the output of the installer.'
        if ($text -match 'No space left|Errno 28') { $hint = 'The disk is full.' }
        elseif ($text -match 'ConnectionError|ProxyError|SSLError|Could not fetch|getaddrinfo|Read timed out|from versions: none') {
            $hint = 'The package server could not be reached. Check the internet connection or proxy.'
        }
        elseif ($text -match 'Access is denied|WinError 5|WinError 32') { $hint = 'A file is in use. Close programs using this environment.' }
        $last = $result.Lines | Where-Object { $_ -match '^ERROR:' } | Select-Object -Last 1
        throw "Installing dependencies failed. $hint $last"
    }
}

function Test-Dependencies {
    return Invoke-Tool $VenvPython @('-X', 'utf8', '-E', '-s', $Probe, 'verify', $Requirements)
}

# ---------------------------------------------------------------------------
$lock = $null
try {
    foreach ($file in $Requirements, $Probe) {
        if (-not (Test-Path -LiteralPath $file)) { throw "The plugin package is incomplete: $file is missing." }
    }
    if (-not $Check) {
        New-Item -ItemType Directory -Force -Path $Root | Out-Null
        try { $lock = [IO.File]::Open((Join-Path $Root 'setup.lock'), 'OpenOrCreate', 'ReadWrite', 'None') }
        catch { throw 'Another Las2Therion setup is already running.' }
        Remove-Item -Path (Join-Path $Root '*.part') -Force -ErrorAction SilentlyContinue
        $script:LogFile = Join-Path $Root 'setup.log'
        Set-Content -LiteralPath $script:LogFile -Value "Las2Therion setup $(Get-Date -Format s)" -Encoding UTF8
    }

    Set-Stage 'detect' 'Detecting Python...'
    Send 'path' $Venv
    if (-not $Machine) { Write-Line "Environment location: $Venv" }

    # A working environment also proves that its Python exists.
    $python = $null
    $environmentOk = $false
    # A pip that was stopped while replacing itself cannot be trusted.
    if ((Test-Path -LiteralPath $VenvPython) -and -not (Test-Path -LiteralPath $pipUpgrade)) {
        $info = Get-PythonInfo $VenvPython
        if ($info -and -not $info.problem -and (Invoke-Tool $VenvPython @('-E', '-s', '-m', 'pip', '--version')).Code -eq 0) {
            $environmentOk = $true
            $python = $info
        }
    }
    $script:DistrustOwnInstall = Test-Path -LiteralPath $InstallMarker
    if (-not $python) {
        # An installer left running by a closed or killed setup.
        if (-not $Check -and $script:DistrustOwnInstall -and (Test-InstallerRunning)) {
            throw 'The Python installer from an earlier setup is still running. Wait a few minutes and retry.'
        }
        $python = Find-Python
    }

    if ($python) { Send 'python' "found|$($python.version)"; Write-Line "Python $($python.version): $($python.executable)" }
    else { Send 'python' 'missing|'; Write-Line 'Python 3.13: not found' }

    if ($environmentOk) { Send 'env' 'created' }
    elseif (Test-Path -LiteralPath $Venv) { Send 'env' 'damaged'; Write-Line 'The existing environment is damaged.' }
    else { Send 'env' 'missing' }

    $ready = $false
    if ($environmentOk) {
        $verification = Test-Dependencies
        $ready = $verification.Code -eq 0
        $verification.Lines | ForEach-Object { Write-Line $_ }
    }
    Send 'deps' $(if ($ready) { 'installed' } else { 'missing' })

    if ($ready) {
        Set-Stage 'done' 'The environment is ready. Nothing to do.'
        exit 0
    }
    if (-not $environmentOk -and $script:DistrustOwnInstall) {
        $notice = 'An earlier Python installation was interrupted; setup will check and repair it.'
        Send 'notice' $notice
        Write-Line $notice
    }
    if ($Check) { exit 2 }

    if (-not $environmentOk) {
        if (-not $python) {
            if (-not $Yes) {
                if ($Machine) { exit 3 }
                Write-Line ''
                Write-Line "Python 3.13 was not found. Setup can download Python $PythonVersion (about 29 MB) from"
                Write-Line 'python.org and install it for your user account only. No administrator rights are needed.'
                Write-Line 'Installing means accepting the Python license: https://docs.python.org/3.13/license.html'
                if ((Read-Host 'Install Python now? [y/N]') -notmatch '^\s*y') { Write-Line 'Nothing was installed.'; exit 3 }
            }
            $python = Install-Python
            Send 'python' "found|$($python.version)"
        }

        Set-Stage 'venv' 'Creating the environment...'
        if (Test-Path -LiteralPath $Venv) {
            try { Remove-Item -LiteralPath $Venv -Recurse -Force }
            catch { throw "Could not remove the damaged environment in $Venv. Close programs that use it and retry." }
        }
        $result = Invoke-Tool $python.executable @('-E', '-s', '-m', 'venv', $Venv) -Echo
        if ($result.Code -ne 0) { throw "Could not create the environment in $Venv. $($result.Lines | Select-Object -Last 1)" }
        Send 'env' 'created'
    }

    Set-Stage 'deps' 'Installing dependencies...'
    Set-Content -LiteralPath $pipUpgrade -Value 'x'
    Invoke-Pip @('install', '--upgrade', 'pip')
    Remove-Item -LiteralPath $pipUpgrade -Force
    Invoke-Pip @('install', '--only-binary=:all:', '-r', $Requirements)

    Set-Stage 'verify' 'Verifying the installation...'
    $verification = Test-Dependencies
    if ($verification.Code -ne 0) {
        # pip considers a damaged package installed; replace the files.
        $verification.Lines | ForEach-Object { Write-Line $_ }
        Set-Stage 'deps' 'Repairing dependencies...'
        Invoke-Pip @('install', '--force-reinstall', '--no-cache-dir', '--only-binary=:all:', '-r', $Requirements)
        Set-Stage 'verify' 'Verifying the installation...'
        $verification = Test-Dependencies
        if ($verification.Code -ne 0) { throw "Verification failed. $($verification.Lines | Select-Object -Last 1)" }
    }
    $verification.Lines | ForEach-Object { Write-Line $_ }
    Send 'deps' 'installed'
    Set-Stage 'done' 'Completed. The environment is ready.'
    exit 0
} catch {
    $message = $_.Exception.Message
    Send 'error' $message
    Write-Line "ERROR: $message"
    if ($script:LogFile) { Write-Line "Log: $($script:LogFile)" }
    exit 1
} finally {
    if ($lock) { $lock.Dispose() }
}
