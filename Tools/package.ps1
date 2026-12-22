# Compila, cocina y empaqueta el juego para Windows en Build\Windows.
param(
    [ValidateSet('Development', 'Shipping')] [string]$Configuration = 'Development',
    [switch]$Incremental   # Reutiliza el cocinado anterior: mucho más rápido si solo cambia el código.
)
. "$PSScriptRoot\common.ps1"

$cmdArgs = @('BuildCookRun', "-project=$UProject", '-noP4', '-utf8output', '-platform=Win64',
    "-clientconfig=$Configuration", '-build', '-cook', '-stage', '-pak', '-archive',
    "-archivedirectory=$(Join-Path $ProjectRoot 'Build')")
if ($Incremental) { $cmdArgs += '-iterate' }
$code = Invoke-Native $RunUAT $cmdArgs '(error|Error:|BUILD SUCCESSFUL|BUILD FAILED|ExitCode)'
if ($code -ne 0) { throw "El empaquetado falló con código $code" }
