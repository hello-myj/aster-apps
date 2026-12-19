param([switch]$DeviceOnly)

$ErrorActionPreference = 'Stop'
$sdk = if ($env:ASTER_SDK) {
    (Resolve-Path -LiteralPath $env:ASTER_SDK).Path
} else {
    Join-Path $PSScriptRoot '../../aster-sdk'
}
$originalWasi = $env:ASTER_WASI_SDK
$originalWamrc = $env:ASTER_WAMRC
Push-Location $PSScriptRoot
try {
    $cliArgs = @()
    if (Test-Path -LiteralPath "$sdk/aster.exe" -PathType Leaf) {
        $cli = "$sdk/aster.exe"
    } elseif (Test-Path -LiteralPath "$sdk/tools/aster.py" -PathType Leaf) {
        $cli = 'python'
        $cliArgs = @("$sdk/tools/aster.py")
        # A Windows SDK source checkout may have downloaded the native tools locally.
        $wasi = "$sdk/build/windows-downloads/wasi-sdk-app"
        $wamrc = "$sdk/build/windows-downloads/wamrc-riscv-aster-llvm18/wamrc.exe"
        if (-not $originalWasi -and (Test-Path -LiteralPath "$wasi/bin/clang.exe" -PathType Leaf)) {
            $env:ASTER_WASI_SDK = $wasi
        }
        if (-not $originalWamrc -and -not $env:ASTER_WAMRC_WSL -and (Test-Path -LiteralPath $wamrc -PathType Leaf)) {
            $env:ASTER_WAMRC = $wamrc
        }
    } elseif ($env:ASTER_SDK) {
        throw 'ASTER_SDK must point to a directory containing aster.exe or tools/aster.py.'
    } else {
        $cli = 'aster'
    }

    & $cli @cliArgs build . --target riscv --aot
    if ($LASTEXITCODE) { throw 'Aster build failed' }
    & $cli @cliArgs verify dist/riscv/aster.tidalrecords.ast --target riscv
    if ($LASTEXITCODE) { throw 'Aster verification failed' }
    if (-not $DeviceOnly) {
        node tools/browser.cjs
        if ($LASTEXITCODE) { throw 'Offline build failed' }
    }
} finally {
    $env:ASTER_WASI_SDK = $originalWasi
    $env:ASTER_WAMRC = $originalWamrc
    Pop-Location
}
