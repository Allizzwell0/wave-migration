# Run from any directory. The archives and executables stay in this checkout.
[CmdletBinding()]
param([uri]$Proxy, [switch]$WithDebugger)

$ErrorActionPreference = 'Stop'
$toolRoot = Join-Path (Split-Path -Parent $PSScriptRoot) '.tools'
$cache = Join-Path $toolRoot 'downloads'
$curl = Join-Path $env:SystemRoot 'System32\curl.exe'
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'

function Install-Xpack($Name, $Version, $Directory, $Executable, $Sha256) {
    $archive = "xpack-$Name-$Version-win32-x64.zip"
    $url = "https://github.com/xpack-dev-tools/$Name-xpack/releases/download/v$Version/$archive"
    $zip = Join-Path $cache $archive
    $dest = Join-Path $toolRoot $Directory
    $program = Join-Path $dest "bin\$Executable.exe"
    $stamp = Join-Path $dest '.installed-sha256'
    if ((Test-Path -LiteralPath $program) -and (Test-Path -LiteralPath $stamp) -and
        ((Get-Content -LiteralPath $stamp -Raw).Trim() -eq $Sha256)) {
        Write-Host "$Name $Version is installed in $dest"
        return
    }

    if (!(Test-Path -LiteralPath $zip) -or (Get-FileHash -LiteralPath $zip).Hash -ne $Sha256) {
        Write-Host "Downloading $archive"
        $proxyArgs = @()
        if ($Proxy) { $proxyArgs = @('--proxy', $Proxy.AbsoluteUri) }
        $partial = "$zip.part"
        & $curl --fail --location --retry 2 @proxyArgs --output $partial $url
        if ($LASTEXITCODE -ne 0) { throw "Download failed: $url" }
        if ((Get-FileHash -LiteralPath $partial).Hash -ne $Sha256) {
            throw "SHA-256 mismatch: $partial"
        }
        Move-Item -LiteralPath $partial -Destination $zip -Force
    }

    New-Item -ItemType Directory -Path $dest -Force | Out-Null
    Write-Host "Installing $Name $Version in $dest"
    & $tar -xf $zip --strip-components 1 -C $dest
    if ($LASTEXITCODE -ne 0) { throw "Extraction failed: $zip" }
    & $program --version
    if ($LASTEXITCODE -ne 0) { throw "Could not start $program" }
    Set-Content -LiteralPath $stamp -Value $Sha256 -Encoding ascii
}

New-Item -ItemType Directory -Path $cache -Force | Out-Null
$lock = [IO.File]::Open((Join-Path $toolRoot 'setup.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
try {
    Install-Xpack 'arm-none-eabi-gcc' '14.2.1-1.1' 'arm-gcc' 'arm-none-eabi-gcc' '0b2d496b383ba578182eb57b3f7d35ff510e36eda56257883b902fa07c3bba55'
    if ($WithDebugger) {
        Install-Xpack 'openocd' '0.12.0-7' 'openocd' 'openocd' '6bfd3c97135aafef8affc9af1acf34fd0e2b9ca26044506f6abd7f95b7630052'
    }
} finally {
    $lock.Dispose()
}
Write-Host 'For programming, install STM32CubeProgrammer and its ST-LINK driver from ST:'
Write-Host 'https://www.st.com/en/development-tools/stm32cubeprog.html'
Write-Host 'Then run mingw32-make cube-check in 02_Firmware/F407_Wave_Reference.'
Write-Host 'OpenOCD is only needed for optional F5 source debugging (-WithDebugger).'
