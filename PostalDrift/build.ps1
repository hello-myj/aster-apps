param([switch]$Refresh, [switch]$VerifyArt)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$wasm=$env:ASTER_WASI_SDK
$aot=$env:ASTER_WAMRC
try {
    $sdk=if ($env:ASTER_SDK) { $env:ASTER_SDK } else { Join-Path $PSScriptRoot '../../aster-sdk' }
    $params=@()
    if (Test-Path -LiteralPath "$sdk/aster.exe" -PathType Leaf) {
        $cli="$sdk/aster.exe"
    } elseif (Test-Path -LiteralPath "$sdk/tools/aster.py" -PathType Leaf) {
        $cli='python'
        $params=@("$sdk/tools/aster.py")
        $cache="$sdk/build/windows-downloads"
        if (!$wasm -and (Test-Path "$cache/wasi-sdk-app/bin/clang.exe")) {
            $env:ASTER_WASI_SDK="$cache/wasi-sdk-app"
        }
        if (!$aot -and !$env:ASTER_WAMRC_WSL -and (Test-Path "$cache/wamrc-riscv-aster-llvm18/wamrc.exe")) {
            $env:ASTER_WAMRC="$cache/wamrc-riscv-aster-llvm18/wamrc.exe"
        }
    } else { $cli='aster' }
    if ($Refresh -or $VerifyArt) {
        if ($Refresh -or !(Test-Path -LiteralPath res/motors.bin)) {
            node tools/motors/bake.cjs
            if ($LASTEXITCODE) { throw 'Vehicle art failed' }
        }
        if ($Refresh -or !(Test-Path -LiteralPath res/scenery.bin)) {
            node tools/scenery/pack.cjs --no-preview
            if ($LASTEXITCODE) { throw 'Scenery art failed' }
        }
    }
    if ($Refresh) {
        python tools/font.py
        if ($LASTEXITCODE) { throw 'Font compilation failed' }
        node tools/prints.cjs
        if ($LASTEXITCODE) { throw 'Art compilation failed' }
    }
    if ($VerifyArt) {
        node tools/prints.cjs --check
        if ($LASTEXITCODE) { throw 'Art check failed' }
    }
    & $cli @params build . --target riscv --hardware osptek-p4 --aot
    if ($LASTEXITCODE) { throw 'Aster build failed' }
    & $cli @params verify dist/riscv/osptek-p4/aster.postaldrift.ast --target riscv
    if ($LASTEXITCODE) { throw 'Package verification failed' }
} finally {
    $env:ASTER_WASI_SDK=$wasm
    $env:ASTER_WAMRC=$aot
    Pop-Location
}
