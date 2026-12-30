# Copia el plugin a la carpeta de plugins de Windows. Pide permiso de administrador.
$ErrorActionPreference = 'Stop'
$yo = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()

if (-not $yo.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    $exe = (Get-Process -Id $PID).Path
    $proceso = Start-Process $exe -Verb RunAs -Wait -PassThru -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit $proceso.ExitCode
}

try {
    $nombre = 'Ultimate Omni Drum Design.vst3'
    $origen = Join-Path $PSScriptRoot "build\Ocho_artefacts\Release\VST3\$nombre"
    $carpeta = Join-Path $env:CommonProgramFiles 'VST3'
    $destino = Join-Path $carpeta $nombre

    if (-not (Test-Path $origen)) { throw 'Falta compilar el plugin.' }
    if (Get-Process -Name 'FL64', 'FL' -ErrorAction SilentlyContinue) { throw 'Cierra FL Studio y vuelve a intentar.' }

    New-Item -ItemType Directory $carpeta -Force | Out-Null
    if (Test-Path $destino) { Remove-Item $destino -Recurse -Force }
    Copy-Item $origen $destino -Recurse

    $dll = "Contents\x86_64-win\$nombre"
    if ((Get-FileHash (Join-Path $origen $dll)).Hash -ne (Get-FileHash (Join-Path $destino $dll)).Hash) { throw 'La copia no quedó igual.' }

    # El nombre provisional: es el mismo plugin y no deben quedar los dos.
    $viejo = Join-Path $carpeta 'Ocho.vst3'
    if (Test-Path $viejo) { Remove-Item $viejo -Recurse -Force }

    Write-Host "Listo: $destino" -ForegroundColor Green
    Start-Sleep -Seconds 3
    exit 0
}
catch {
    Write-Host "No se instaló: $_" -ForegroundColor Red
    Start-Sleep -Seconds 10
    exit 1
}