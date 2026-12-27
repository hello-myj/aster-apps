param([switch]$Full)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    function Invoke-PostalCheck {
        param([string]$CommandName,[string[]]$Arguments)
        & $CommandName @Arguments
        if ($LASTEXITCODE) { throw "Failed to run $CommandName $Arguments" }
    }
    & .\build.ps1 -VerifyArt:$Full
    $app='dist/riscv/osptek-p4/aster.postaldrift.ast'
    $start=(Get-FileHash -LiteralPath $app).Hash
    Invoke-PostalCheck node @('tests/sim.cjs')
    Invoke-PostalCheck node @('tests/tour.cjs','--perfect','--record')
    Invoke-PostalCheck node @('tests/controls.cjs')
    Invoke-PostalCheck node @('tests/update.cjs')
    Invoke-PostalCheck node @('tests/occlusion.cjs')
    Invoke-PostalCheck python @('tools/theme.py','--check')
    Invoke-PostalCheck node @('tests/personal.cjs')
    Invoke-PostalCheck node @('tests/town.cjs','--record')
    Invoke-PostalCheck node @('tests/collect.cjs','--record')
    Invoke-PostalCheck node @('tests/relay.cjs')
    Invoke-PostalCheck node @('tests/archive.cjs')
    Invoke-PostalCheck python @('tools/showcase.py')
    if ($Full) {
        $py='../../aster-sim/.venv/Scripts/python.exe'
        if ($env:ASTER_SIM_ROOT -and (Test-Path "$env:ASTER_SIM_ROOT/.venv/Scripts/python.exe")) {
            $py="$env:ASTER_SIM_ROOT/.venv/Scripts/python.exe"
        }
        if (!(Test-Path -LiteralPath $py)) { $py='python' }
        Invoke-PostalCheck $py @('tests/desktop.py')
        Invoke-PostalCheck $py @('tests/desktop.py','--tour')
        Invoke-PostalCheck $py @('tests/desktop.py','--song')
        Invoke-PostalCheck node @('tests/balance.cjs')
        Invoke-PostalCheck node @('tools/motors/bake.cjs','--check')
        Invoke-PostalCheck node @('tools/scenery/pack.cjs','--check')
        Invoke-PostalCheck python @('-X','utf8','tools/music/effects.py','--check')
        Invoke-PostalCheck python @('-X','utf8','tools/music/score.py','--check')
        Invoke-PostalCheck python @('-X','utf8','tools/music/town_score.py','--check','--album','--preview')
        Copy-Item -LiteralPath build/music/PostalDrift-OST-24.zip,build/music/preview-24.mp3 -Destination dist
        Invoke-PostalCheck node @('tools/preview.cjs')
        Invoke-PostalCheck node @('tools/preview.cjs','--first')
        Invoke-PostalCheck node @('tests/report.cjs','--media')
    }
    if ((Get-FileHash -LiteralPath $app).Hash -ne $start) { throw 'The AST changed during testing' }
    Write-Output "Postal Drift verified $start"
} finally {
    Pop-Location
}
