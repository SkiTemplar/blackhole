# Graba sin ventana las tomas de una lista, una detrás de otra, en PNG numerados a 30 fps.
# Cada línea de la lista: nombre | preajuste | pistas de bh.Film. Ejemplo:
#   orbita | inicial | distance=62:44 inclination=85:74 azimuth=-8:32
param(
    [Parameter(Mandatory)] [string]$Lista,
    [Parameter(Mandatory)] [string]$Destino,
    [int]$Fotogramas = 330,
    [int]$Muestras = 10,
    [int]$Ancho = 1920,
    [int]$Alto = 1080,
    [int]$LimiteSegundos = 900
)
. "$PSScriptRoot\common.ps1"

$raiz = $PSCmdlet.GetUnresolvedProviderPathFromPSPath($Destino) -replace '\\', '/'
if ($raiz -match '\s') { throw "La consola de Unreal no admite espacios en la ruta: $raiz" }
foreach ($linea in Get-Content $Lista -Encoding UTF8 | Where-Object { $_.Trim() }) {
    $nombre, $preajuste, $pistas = $linea.Split('|').Trim()
    $carpeta = "$raiz/$nombre"
    New-Item -ItemType Directory -Force $carpeta | Out-Null
    # Los fotogramas de una toma anterior harían pasar por buena una que no ha grabado nada.
    $esFotograma = { $_.Name -match '^\d{5}\.png$' }
    Get-ChildItem $carpeta -Filter *.png | Where-Object $esFotograma | Remove-Item
    $log = Join-Path $ProjectRoot "Saved\Logs\toma_$nombre.log"
    $ordenes = "DisableAllScreenMessages, bh.Preset $preajuste, bh.Film $carpeta $Fotogramas $Muestras $pistas quit"
    $proceso = Start-Process $Editor -PassThru -ArgumentList @(
        "`"$UProject`"", '-game', '-RenderOffScreen', '-ForceRes', "-ResX=$Ancho", "-ResY=$Alto",
        '-unattended', '-nosplash', '-NoSound', '-UseFixedTimeStep', '-FPS=60',
        "-abslog=`"$log`"", "-ExecCmds=`"$ordenes`"")
    if (-not $proceso.WaitForExit($LimiteSegundos * 1000)) {
        $proceso.Kill()
        throw "La toma $nombre superó $LimiteSegundos s; revisa $log"
    }
    $total = @(Get-ChildItem $carpeta -Filter *.png | Where-Object $esFotograma).Count
    if ($total -ne $Fotogramas) { throw "La toma $nombre tiene $total de $Fotogramas fotogramas; revisa $log" }
    Write-Output "Toma: $carpeta ($total fotogramas)"
}
