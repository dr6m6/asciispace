param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference = 'Stop'
$version = (Get-Content VERSION -Raw).Trim()
$wix = if ($env:WIX) { Join-Path $env:WIX 'bin' } else { Split-Path (Get-Command candle.exe).Source }
$installer = Join-Path $Work "asciispace-$version-windows-x64.msi"
& "$wix\candle.exe" -nologo -arch x64 -out "$Work\studio.wixobj" "$Work\studio.wxs"
if ($LASTEXITCODE) { throw 'WiX compilation failed' }
& "$wix\light.exe" -nologo -out $installer "$Work\studio.wixobj"
if ($LASTEXITCODE) { throw 'WiX linking failed' }

# Install and uninstall only on a fresh, disposable Actions runner.
$installed = Join-Path $env:LOCALAPPDATA 'asciispace-studio\asciispace.exe'
if (Test-Path $installed) { throw 'Unexpected previous installation' }
function Invoke-StudioInstaller([string]$mode) {
    $log = Join-Path $Work "msi-$mode.log"
    $process = Start-Process msiexec.exe -ArgumentList "/$mode `"$installer`" /qn /norestart /l*v `"$log`"" -PassThru -Wait
    if ($process.ExitCode) {
        Get-Content $log -Tail 30
        throw "MSI $mode failed ($($process.ExitCode))"
    }
}
Invoke-StudioInstaller 'i'
try {
    $test = Start-Process $installed -ArgumentList '--smoke' -PassThru -Wait
    if ($test.ExitCode) { throw 'Installed studio smoke test failed' }
} finally {
    Invoke-StudioInstaller 'x'
}
if (Test-Path $installed) { throw 'Uninstall left the studio executable behind' }
Copy-Item $installer (Join-Path $Work 'package')
