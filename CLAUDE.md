# CLAUDE.md — BlackHole

## Qué es

Visualizador en tiempo real de un agujero negro de Kerr: trazado de geodésicas nulas en GPU,
disco relativista de Page-Thorne y panel de parámetros. Qué es física y qué es ilustrativo está
en `README.md`; mantener esa separación al añadir efectos.

## Stack

- Unreal Engine 5.6 (`C:/Program Files/Epic Games/UE_5.6`; variable `UE_ROOT` para cambiarlo), C++20.
- `Source/BlackHoleRender/`: física pura en doble precisión y `FBlackHoleViewExtension` (RDG).
  Carga en `PostConfigInit` porque registra global shaders.
- `Source/BlackHole/`: subsistema con el estado, cámara orbital, vista 3D de geodésicas
  (`AGeodesicDiagram`, sobre `GeodesicFan` del otro módulo), panel Slate, comandos `bh.*` y tests.
- `Shaders/` (ruta virtual `/BlackHole`): `BlackHoleTrace.usf` traza y `BlackHoleComposite.usf` compone.
- Sin `.uasset`: el cielo real son dos ficheros sueltos de `Content/Sky` (`Tools/generar_cielo.py`), que se leen al
  arrancar; `SkyCatalog.cpp` y `BlackHoleSky.ush` comparten la búsqueda por celdas. El nivel es `/Engine/Maps/Entry`. Log: `LogBlackHole`.

## Convenciones físicas

- Unidades G = c = M = 1; 1 M = 100 unidades de Unreal; eje de giro en +Z; se invierte Y (Unreal es levógiro).
- El rayo se traza hacia atrás como fotón futuro en el Kerr de espín opuesto (`TraceSpin = -Spin`).
- `CameraMotion.cpp` lleva la cámara en órbita y en caída: solo cambia la tétrada y el primer paso, así que la cámara quieta
  debe dar la misma imagen píxel a píxel. El trazado no cubre el interior del horizonte.
- `Shaders/BlackHoleGas.ush` y `GasModel.cpp` también son réplicas; tras tocarlos, `Tools/test.ps1 -Filter BlackHole.Gas`.
- `Shaders/KerrGeodesic.ush` y `KerrGeodesic.cpp` llevan las mismas ecuaciones: cambiar ambos.
- Tras tocar el trazador: tests y `Tools/validar_sombra.py` con a = 0, 0,9 y -0,998 (receta en `README.md`), también con la cámara en órbita y en caída.

## Cómo compilar / ejecutar

```powershell
powershell -File Tools/build.ps1                  # editor (Development)
powershell -File Tools/build.ps1 -Target Game     # juego
```

Con el editor abierto, `Build.bat` falla por Live Coding: cerrarlo antes de compilar.

## Tests

```powershell
powershell -File Tools/test.ps1 [-Filter <prefijo>]
```

Automation Tests en `Source/BlackHole/Tests/*.cpp`; el script falla si algún test no pasa
o si no se ejecuta ninguno. Regla: la lógica que mueve números va en funciones puras con su
test, sin depender del mundo ni de actores.
