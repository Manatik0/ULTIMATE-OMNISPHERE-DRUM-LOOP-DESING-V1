# Copia el plugin a la carpeta de plugins de Windows. Pide permiso de administrador.
$ErrorActionPreference = 'Stop'
$yo = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()

if (-not $yo.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    $exe = (Get-Process -Id $PID).Path
    $proceso = Start-Process $exe -Verb RunAs -Wait -PassThru -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit $proceso.ExitCode
}

try {
    $carpeta = Join-Path $env:CommonProgramFiles 'VST3'
    $plugins = @{
        'Ultimate Omni Drum Design.vst3' = 'Ocho_artefacts'
        'Omni Drum Audio.vst3'           = 'OmniAudio_artefacts'
    }

    if (Get-Process -Name 'FL64', 'FL' -ErrorAction SilentlyContinue) { throw 'Cierra FL Studio y vuelve a intentar.' }

    foreach ($nombre in $plugins.Keys) {
        if (-not (Test-Path (Join-Path $PSScriptRoot "build\$($plugins[$nombre])\Release\VST3\$nombre"))) { throw "Falta compilar $nombre." }
    }

    New-Item -ItemType Directory $carpeta -Force | Out-Null

    foreach ($nombre in $plugins.Keys) {
        $origen = Join-Path $PSScriptRoot "build\$($plugins[$nombre])\Release\VST3\$nombre"
        $destino = Join-Path $carpeta $nombre
        if (Test-Path $destino) { Remove-Item $destino -Recurse -Force }
        Copy-Item $origen $destino -Recurse

        $dll = "Contents\x86_64-win\$nombre"
        if ((Get-FileHash (Join-Path $origen $dll)).Hash -ne (Get-FileHash (Join-Path $destino $dll)).Hash) { throw "La copia de $nombre no quedó igual." }
    }

    # El nombre provisional y los dos con los que se probó el audio: ya no se usan.
    foreach ($viejo in 'Ocho.vst3', 'Prueba de audio Omni.vst3', 'Prueba de puente Omni.vst3') {
        $ruta = Join-Path $carpeta $viejo
        if (Test-Path $ruta) { Remove-Item $ruta -Recurse -Force }
    }

    Write-Host "Listo: $($plugins.Keys -join ', ')" -ForegroundColor Green
    Start-Sleep -Seconds 3
    exit 0
}
catch {
    Write-Host "No se instaló: $_" -ForegroundColor Red
    Start-Sleep -Seconds 10
    exit 1
}