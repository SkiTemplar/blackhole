# BlackHole

Visualizador de un agujero negro de Kerr en Unreal Engine 5.6. Cada píxel integra en la GPU
la geodésica nula del fotón que llega a la cámara; la distorsión no es un efecto de pantalla.

![Disco de acreción con espín 0,9](docs/capturas/disco.jpg)

| M87*, gas translúcido | M87* a la resolución del EHT |
|---|---|
| ![Gas de M87*](docs/capturas/m87-gas.jpg) | ![Vista del EHT](docs/capturas/m87-eht.jpg) |

## Qué se calcula

- **Curvatura de la luz**: ecuaciones de Hamilton en coordenadas de Kerr-Schild, con RK4 y paso
  proporcional al radio. Espín ajustable entre -0,998 y 0,998 (0 = Schwarzschild).
- **Disco de acreción**: disco fino y opaco de Page y Thorne (1974), desde la ISCO, con color de
  cuerpo negro (ley de Planck y funciones CIE 1931).
- **Desplazamiento de frecuencia**: Doppler y gravitatorio exactos para gas en órbita circular.
- **Oscurecimiento de borde**: ley de Chandrasekhar para una atmósfera dominada por dispersión.
- **Gas grueso y translúcido** (`bh.Set gas=1`; preajustes M87* y Sgr A*): emisión y absorción sincrotrón térmica a
  230 GHz a lo largo de cada rayo. El transporte reproduce los cinco casos publicados por Gold et al. (2020) para
  verificar los códigos del EHT, con menos del 2 % de diferencia.
- **Retardo de la luz**: cada punto del disco se ve en el instante en que emitió.
- **Cámara en movimiento**: quieta, en órbita o en caída libre, con la aberración y el Doppler exactos de su velocidad.
  Ver «Cámara en órbita y en caída».

## Qué es ilustrativo

- La turbulencia y el detalle fino del disco (el modelo analítico es axisimétrico); con los deslizadores a 0 desaparecen.
- El reparto del gas grueso: leyes de potencias suaves (Broderick y Loeb, 2006) con giro y caída, no una simulación de
  fluidos. Densidad, temperatura y campo están **elegidos** para dar el flujo y el tamaño del anillo que midió el EHT,
  así que esa coincidencia no es una predicción. Sus grumos (deslizador de turbulencia) son inventados y su color, falso:
  brilla en ondas de radio. Las estrellas que se ven a través tampoco saldrían en una imagen de radio.
- «Como lo vería el EHT» (`bh.Set telescope=1`) convoluciona con un haz gaussiano de 20 microsegundos de arco y usa su
  escala de color. No simula la reconstrucción a partir de los telescopios ni la orientación real en el cielo.
- El acabado: exposición automática, resplandor, gradación de color y grano.
- El cielo es real, pero **visto desde la Tierra**: ni M87* ni otro agujero lejano lo tendrían. Su orientación, su nivel
  respecto al disco y el contraste entre estrellas son libres. `bh.Set realsky=0` vuelve al cielo procedimental.
- La exposición es relativa al pico del disco, salvo con «Brillo real» (`bh.Set real=1 filter=10`): ahí es fija y el disco
  tiene su luminancia absoluta tras un filtro de 10^`filter`. El nivel del cielo respecto al disco sigue siendo libre.
- Los chorros polares (`bh.Set jet=0.7`): forma y brillo inventados. La curvatura de su luz y el Doppler, con gas a 0,9 c, sí se calculan.
- Por debajo de 1e-8 de Eddington el disco se vuelve transparente, para dejar solo la deformación del cielo.
- El preajuste «Estilo cine» quita el Doppler y el desplazamiento gravitatorio: no es lo que se vería.
- El modo científico (`F` o `bh.Set scientific=1`) apaga turbulencia, detalle y acabado sin perder los valores elegidos.

## Uso

Abrir `BlackHole.uproject` y pulsar *Play*.

| Control | Acción |
|---|---|
| Arrastrar con el botón izquierdo | Orbitar |
| Rueda | Acercar o alejar |
| `Espacio` | Pausar; la imagen acumula hasta 1024 muestras por píxel |
| `G` | Ver desde fuera las geodésicas del observador; otra vez para volver |
| `H` | Mostrar u ocultar el panel |
| `F` | Activar o quitar el modo científico |
| `C` | Guardar una captura en `Saved/Screenshots` |

La vista de geodésicas congela al observador y dibuja un abanico de sus rayos, trazados con el
integrador de CPU: rojos los que acaban en el horizonte, naranjas los que vienen del disco y azules
los del cielo. Está en coordenadas cartesianas de Kerr-Schild, donde el horizonte es un esferoide achatado.

Consola: `bh.Preset m87` (`inicial`, `m87`, `sgra`, `tranquilo`, `schwarzschild`, `cuasar`, `cine`), `bh.Set spin=0.9 distance=40 inclination=80`, `bh.Set geodesics=1 roll=90 rays=41` y `bh.Capture <fichero.png> [fotogramas] [ui] [quit]`.

`bh.Film <carpeta> <fotogramas> <muestras> distance=62:46 azimuth=0:40 [quit]` graba una toma a 30 fps en PNG numerados: cada
fotograma acumula sus muestras con el tiempo detenido, el reloj empieza en cero y la exposición es fija (se ajusta con `exposure`),
así que dos tomas iguales salen idénticas: `Tools/comparar_tomas.py <carpeta> <carpeta>` lo comprueba. `Tools/rodar.ps1` graba una lista de tomas sin abrir ventanas.

## Cámara en órbita y en caída

`bh.Set motion=0|1|2`, o los tres botones de la sección «Cámara»:

- **Quieta** (0): observador estático, suspendido a distancia fija. Arrastrarla con el ratón o moverla con `bh.Film` solo cambia
  el punto de vista: ese desplazamiento no añade aberración.
- **En órbita** (1): geodésica de radio constante en el sentido del disco. La inclinación elegida es la del extremo de la órbita,
  así que fuera del ecuador la cámara sube y baja, y con espín el plano precesa. Llega hasta donde su velocidad es 0,9 c, algo por
  fuera de la órbita del fotón. Dentro de la ISCO la órbita existe, pero es inestable.
- **En caída** (2): momento angular nulo, desde el reposo en el infinito. **No cruza el horizonte**: se detiene al llegar a 0,986 c, entre 1,03 (sin espín) y
  1,27 veces su radio (espín 0,998). Más cerca, la simple precisión de la GPU ya desvía el borde de la sombra más de un píxel. Además,
  el trazado sigue el rayo hacia atrás en el tiempo, con unas coordenadas que no contienen el interior del agujero, y en el horizonte
  los momentos de los fotones divergen. Cruzarlo exigiría integrar en otras coordenadas.

Con `travel=0` la cámara no recorre su trayectoria y la imagen es la de ese instante. El ritmo del tiempo es el de un observador
lejano, así que la caída se ralentiza al acercarse. En la ergosfera, los rayos con energía no positiva en el infinito se pintan
negros: no vienen del cielo, pero se perdería la luz del disco que llegase por ellos.

## Cielo real

`Content/Sky` se genera con `Tools/generar_cielo.py` (la cabecera explica qué descargar):

- Vía Láctea: *Deep Star Maps 2020*, NASA/Goddard Space Flight Center Scientific Visualization Studio, a partir de
  Gaia DR2 (ESA/Gaia/DPAC). https://svs.gsfc.nasa.gov/4851/
- Estrellas: catálogo Hipparcos (ESA, 1997), vía VizieR (I/239), CDS, Estrasburgo.

Al mapa se le quita el punteado de estrellas sin resolver, que ampliado parecía grano.
Las estrellas se dibujan una a una para que sigan nítidas donde la gravedad amplía el cielo.
Las posiciones y los colores son reales; el contraste es artístico: la diferencia de brillo entre estrellas
está algo comprimida y el fondo difuso más tenue se lleva a negro.

## Compilar y probar

```powershell
powershell -File Tools/build.ps1                  # editor (Development)
powershell -File Tools/build.ps1 -Target Game     # juego
powershell -File Tools/test.ps1                   # Automation Tests sin interfaz
powershell -File Tools/package.ps1                # ejecutable distribuible en Build/Windows
```

Con el editor abierto, la compilación por línea de comandos falla por Live Coding: cerrarlo antes.

Validar la sombra trazada en GPU contra el borde analítico (tolerancia de 1 píxel):

```powershell
powershell -File Tools/capturar.ps1 -Salida .scratch\s.png -Parametros 'spin=0.9 distance=30 inclination=90 fov=50 silhouette=1'
uv run --with pillow --with numpy python Tools/validar_sombra.py .scratch\s.png 0.9 30 50
# Con la cámara en movimiento: motion=1 travel=0 y «orbita», o motion=2 travel=0 y «caida».
```

## Licencia

El código se publica con licencia [MIT](LICENSE). Los datos de `Content/Sky` no entran en ella: derivan del mapa de
NASA/Goddard SVS (Gaia DR2, ESA/Gaia/DPAC) y del catálogo Hipparcos (ESA), y conservan las condiciones y los créditos
de sus fuentes, citados en «Cielo real».
