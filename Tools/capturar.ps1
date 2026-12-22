# Lanza el visualizador sin ventana, aplica parámetros, guarda una captura y se cierra.
# Ejemplo: Tools/capturar.ps1 -Salida C:\tmp\a.png -Parametros 'spin=0.9 inclination=80'
param(
    [Parameter(Mandatory)] [string]$Salida,
    [string]$Parametros = '',
    [int]$Fotogramas = 200,
    [int]$Ancho = 1920,
    [int]$Alto = 1080,
    [switch]$ConPanel,
    [string]$Ejecutable = '',   # Juego empaquetado; vacío = editor en modo -game.
    [int]$LimiteSegundos = 600
)
. "$PSScriptRoot\common.ps1"

$ruta = $PSCmdlet.GetUnresolvedProviderPathFromPSPath($Salida)
if ($ruta -match '\s') { throw "La consola de Unreal no admite espacios en la ruta: $ruta" }
if (Test-Path $ruta) { Remove-Item $ruta }
$panel = if ($ConPanel) { ' ui' } else { '' }
$ordenes = "DisableAllScreenMessages, bh.Capture $($ruta -replace '\\', '/') $Fotogramas$panel quit"
if ($Parametros) { $ordenes = "bh.Set $Parametros, $ordenes" }
$log = Join-Path $ProjectRoot "Saved\Logs\captura_$([IO.Path]::GetFileNameWithoutExtension($ruta)).log"

$programa = if ($Ejecutable) { $Ejecutable } else { $Editor }
$inicio = if ($Ejecutable) { @() } else { @("`"$UProject`"", '-game') }
$proceso = Start-Process $programa -PassThru -ArgumentList ($inicio + @(
    '-RenderOffScreen', '-ForceRes', "-ResX=$Ancho", "-ResY=$Alto",
    '-unattended', '-nosplash', '-NoSound', "-abslog=`"$log`"", "-ExecCmds=`"$ordenes`""))
if (-not $proceso.WaitForExit($LimiteSegundos * 1000)) {
    $proceso.Kill()
    throw "La captura superó $LimiteSegundos s; revisa $log"
}
if (-not (Test-Path $ruta)) { throw "No se generó $ruta; revisa $log" }
Write-Output "Captura: $ruta"
