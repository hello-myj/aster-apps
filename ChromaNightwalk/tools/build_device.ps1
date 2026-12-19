# Build on Windows using an Aster SDK checkout or the installed CLI.
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$sdk = if ($env:ASTER_SDK) {
    (Resolve-Path -LiteralPath $env:ASTER_SDK).Path
} else {
    Join-Path $project '../../aster-sdk'
}
$oldWasi = $env:ASTER_WASI_SDK
$oldWamrc = $env:ASTER_WAMRC
Push-Location -LiteralPath $project
try {
    $arguments = @()
    if (Test-Path -LiteralPath "$sdk/aster.exe" -PathType Leaf) {
        $executable = "$sdk/aster.exe"
    } elseif (Test-Path -LiteralPath "$sdk/tools/aster.py" -PathType Leaf) {
        $executable = 'python'
        $arguments = @("$sdk/tools/aster.py")
        # Source checkouts may have the native tools in the SDK download cache.
        $cache = Join-Path $sdk 'build/windows-downloads'
        $wasi = Join-Path $cache 'wasi-sdk-app'
        $wamrc = Join-Path $cache 'wamrc-riscv-aster-llvm18/wamrc.exe'
        if (!$oldWasi -and (Test-Path -LiteralPath "$wasi/bin/clang.exe")) {
            $env:ASTER_WASI_SDK = $wasi
        }
        if (!$oldWamrc -and !$env:ASTER_WAMRC_WSL -and (Test-Path -LiteralPath $wamrc)) {
            $env:ASTER_WAMRC = $wamrc
        }
    } elseif ($env:ASTER_SDK) {
        throw 'ASTER_SDK must point to a directory containing aster.exe or tools/aster.py.'
    } else {
        $executable = 'aster'
    }
    & $executable @arguments build . --target riscv --aot
    if ($LASTEXITCODE) { throw "build failed: $LASTEXITCODE" }
    & $executable @arguments verify dist/riscv/aster.chromanightwalk.ast --target riscv
    if ($LASTEXITCODE) { throw "verify failed: $LASTEXITCODE" }
} finally {
    $env:ASTER_WASI_SDK = $oldWasi
    $env:ASTER_WAMRC = $oldWamrc
    Pop-Location
}
