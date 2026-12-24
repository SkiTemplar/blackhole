# Estudio de viabilidad: generador de mundos junto a un agujero negro

Fecha: 24-12-2026. Alcance: lectura de los dos proyectos, cálculos propios y bibliografía. No se ha creado código de
producción ni repositorio, y no se ha construido ningún prototipo: lo que aquí se dice sobre el prototipo es un plan.

Procedencia de cada afirmación: **[código]** leído en el repositorio o en el motor; **[cálculo]** obtenido con las
fórmulas de `KerrPhysics.cpp` llevadas a un script; **[fuente]** publicación enlazada en §8; **[estimación]** juicio sin medir.

## 1. Conclusión

1. **Es viable**, con una condición: el planeta gira alrededor de una estrella y es la estrella la que gira alrededor
   del agujero. El disco de acreción no puede ser a la vez grande, brillante y compatible con agua líquida (§3).
2. **Motor recomendado: Unreal**, con la generación del terreno y la física del mundo en bibliotecas C++ sin motor (§5).
3. **Lo más valioso que se reutiliza** es el trazador de Kerr y el generador de relieve. Lo que no se reutiliza tal cual
   es el dibujado del terreno de Procedural Terrain, escrito para un cuadrado plano de 10 km.
4. **Primer prototipo**: un planeta del tamaño de la Tierra, árido y sin vegetación, con el descenso continuo desde
   400 km hasta 2 m del suelo y M87\* en el cielo, comprobado con siete criterios numéricos (§6).
5. **El mayor riesgo no es la física, es el suelo**: que el relieve global, barato, y los recortes simulados, caros, no
   casen, y que un planeta entero resulte monótono.

Dos premisas del encargo no coinciden con lo que hay en los repositorios:

- La «fase 2 prevista de planeta esférico» de Procedural Terrain **se descartó el 08-07-2026** (`docs/plan-maestro.md`,
  §B.4). El `README.md` de ese proyecto sigue anunciándola porque está desactualizado. El diseño de aquella fase se
  conserva en su historial (`git show 74a63fc:docs/plan-maestro.md`, «FASE D») y aquí se aprovecha.
- Ese mismo plan prevé retomarla «como proyecto aparte». Encaja con esta idea: no conviene hacerla dentro de aquel repositorio.

## 2. Qué se puede reutilizar

### BlackHole (Unreal 5.6)

| Pieza | Ficheros | Uso en el generador | Trabajo |
|---|---|---|---|
| Física de Kerr y disco de Page-Thorne | `Source/BlackHoleRender/Private/KerrPhysics.cpp`, `Blackbody.cpp` | Directo: temperatura, flujo, ISCO y color | Ninguno en Unreal; cambiar `FMath` y `TArray` si pasa a biblioteca común |
| Geodésicas en CPU | `KerrGeodesic.cpp` | Referencia para los tests e irradiancia sobre el planeta | Falta un observador en movimiento: solo existe `MakeStaticTetrad` |
| Trazador en GPU | `Shaders/BlackHoleTrace.usf`, `KerrGeodesic.ush`, `BlackHoleGas.ush` | Fondo del cielo | Pintar en un mapa de cubo además de en pantalla |
| Cielo real | `SkyCatalog.cpp`, `Shaders/BlackHoleSky.ush`, `Tools/generar_cielo.py` | Directo | Ninguno |
| Integración en el fotograma | `BlackHoleViewExtension.cpp` | **Se rehace** | Hoy sustituye toda la escena tras el *motion blur*: taparía el planeta |
| Validación | `Tools/validar_sombra.py`, `Source/BlackHole/Tests/` | Directo: mismo método para el cielo del planeta | Admitir el observador en movimiento |

El proyecto tiene apagadas la iluminación global, las sombras virtuales y los reflejos (`Config/DefaultEngine.ini`), y no
tiene ningún `.uasset`. Un planeta necesita ambas cosas.

### Procedural Terrain (C++20, OpenGL 4.6)

`src/terrain` tiene unas 27 600 líneas, y el objetivo `terrain_gen` de `CMakeLists.txt` compila sin OpenGL: solo usa GLM
y nlohmann-json **[código]**. Las excepciones dentro de esa carpeta son `chunked_terrain.cpp`, `mesher.cpp` y
`faceted_mesh.cpp`, que dependen de `src/render` y no forman parte de `terrain_gen`.

| Pieza | Ficheros en `src/terrain` | ¿Sirve en un planeta? |
|---|---|---|
| Ruido 3D | `noise.cpp` | Sí, ya se muestrea en 3D; usa `float`, así que las octavas finas necesitan coordenadas locales |
| Evolución del paisaje | `lem.cpp`, `strata.cpp`, `lithosol.cpp` | Sí, **por recortes**: `WorldRecipe::sim_margin`, `closed_border` y `crop_window.cpp` ya resuelven un recorte de tierra firme con margen y caudal exterior |
| Impactos | `impacts.cpp`, `worlds/moon.cpp` | Sí. Por recortes, y los cráteres grandes también a escala global |
| Marte, volcán, dunas, cañón | `worlds/*.cpp`, `volcan*.cpp`, `aeolian*.cpp` | Sí, como tipos de recorte |
| Hidrología y ríos | `hydrology.cpp`, `riverscape.cpp`, `floodplain*.cpp` | Solo dentro de un recorte; entre recortes no hay red común |
| Clima y biomas | `ecology.cpp`, `biome.cpp`, `biome_field.cpp` | En parte: supone aire y gravedad terrestres |
| Receta del mundo | `world_recipe.h` | Sí, es el punto de entrada: la física del planeta debe rellenar esta estructura |
| Exportación a Unreal | `unreal_export.cpp` | Atajo útil: ya escribe alturas de 4033² y máscaras. Cuantiza a 16 bits y está pensada para Landscape, que es plano |
| Dibujado | `src/render` (6800 líneas), `src/veg` (3700) | No directamente: cámara en `float`, atmósfera de Tierra plana (`atmosphere_glsl.h`) y sin esfera |

Tres límites que condicionan el diseño:

- **La gravedad está fijada en el código** (9,81 en `volcanism.cpp` y `shore_waves.h`) y la calibración del LEM es
  terrestre. Otro planeta exige convertirla en parámetro, y para la erosión eso es una ley de escala razonada, no una medida.
- **Coste**: 18 s por mundo de 4096² en Release (`docs/auditoria-2026-10/rendimiento.md`, dato de julio; no repetido
  aquí). Cubrir la Tierra con recortes de 10 × 10 km son 5,1 millones: 2,9 años de cálculo **[cálculo]**. El planeta
  entero no se puede simular así; solo unos pocos lugares.
- El proyecto está vivo, con otra sesión trabajando en él. El generador debe consumir una versión fijada, no copiar los ficheros.

## 3. El mundo desde la física

### 3.1 El disco no puede ser el sol

Un disco que ocupa mucho cielo calienta como lo que es: una pared de gas. Con M87\* (6,5·10⁹ masas solares, espín 0,9),
disco hasta 18 M visto a 75° y un planeta a 100 M **[cálculo]**:

| Pico del disco | Tasa (Eddington) | Flujo en el planeta | Temperatura de equilibrio |
|---|---|---|---|
| 1000 K, brasa roja | 2,9·10⁻⁸ | 107 W/m² | 135 K |
| 2000 K, anaranjado | 4,7·10⁻⁷ | 1720 W/m² | 270 K |
| 3000 K, bombilla | 2,4·10⁻⁶ | 8690 W/m² | 405 K |
| 6000 K, como el Sol | 3,8·10⁻⁵ | 139 000 W/m² | 809 K |

Con el valor por defecto de BlackHole (`eddington` = 10⁻⁴) el planeta recibiría 3,7·10⁵ W/m², unas 270 veces lo que la
Tierra. Schnittman (2019) llega por otro camino a la misma conclusión: o el planeta está extremadamente lejos o el agujero
traga una fracción ínfima del límite de Eddington. Añade un matiz que hay que respetar: a tasas tan bajas el disco fino
deja de ser un modelo coherente, porque el gas real sería caliente, tenue y casi transparente.

**Consecuencia de diseño**: una estrella da la luz y el calor; el disco es un objeto oscuro y rojizo, visible sobre todo de
noche. Enseñarlo blanco y brillante debe ser una opción marcada como ilustrativa.

### 3.2 Un escenario que sale en los números

Planeta a 1 UA de una estrella como el Sol, que orbita M87\* a 100 M (6400 UA) **[cálculo]**:

| Magnitud | Valor |
|---|---|
| Diámetro aparente de la sombra | 6,0°, unas 12 lunas llenas |
| Diámetro aparente del disco (18 M) | 20° |
| Órbita de la estrella | 6,4 años, a 0,10 c |
| Aberración y Doppler del cielo | hasta 5,8° y ±10 % en frecuencia |
| Dilatación del tiempo respecto al infinito | 1,5 % |
| Radio de Hill de la estrella | 2,4 UA; el planeta queda a 0,42 radios de Hill |
| Marea del agujero sobre el planeta | 1,2·10⁻⁸ m/s², el 1 % de la que ejerce la Luna |
| Tasa para que el disco aporte el 10 % de la luz de la estrella | 3,7·10⁻⁸, con pico a 1060 K |

El límite de estabilidad de una órbita prógrada es de 0,49 radios de Hill y el de una retrógrada, 0,93 (Domingos et al.,
2006; ajustado para satélites de planetas, aquí es una extrapolación). A 100 M hay poco margen; a 150 M la órbita baja a
0,28 y la sombra sigue midiendo 4°. **La masa importa mucho**: con 10⁸ masas solares el radio de Hill a 100 M es de
0,15 UA y ya no cabe un planeta templado alrededor de una estrella como el Sol.

Se descarta el planeta de Miller de *Interstellar*: exige un espín de al menos 1 − 10⁻¹⁴ (Thorne, citado por Schnittman).
BlackHole limita el espín a 0,998 y traza en precisión simple, que no distingue ese número de 1.

### 3.3 Cadena de generación y qué es riguroso

| Paso | Entrada → salida | Carácter |
|---|---|---|
| Agujero | masa, espín, tasa → sombra, ISCO, temperatura del disco | Riguroso (ya validado en BlackHole) |
| Disco a tasa bajísima | mismo modelo de disco fino | **Idealización**: el gas real no formaría ese disco |
| Radio de 18 M del disco y hueco para la estrella | elegido | Ilustrativo: un disco real puede extenderse más allá de 100 M |
| Órbitas | masas y distancias → año, radio de Hill, estabilidad, marea | Riguroso a primer orden; la estabilidad a largo plazo pide integrar N cuerpos |
| Cielo visto desde el planeta | tetrada del observador en órbita → posición, aberración, Doppler | Riguroso; hay que programarlo |
| Luz sobre el planeta | estrella + disco integrado con el trazador → W/m² y color | Riguroso si se integra el mapa del cielo |
| Planeta sólido | masa y composición → radio, gravedad | Semiempírico: relaciones masa-radio publicadas |
| Temperatura | flujo, albedo → equilibrio; invernadero | Equilibrio riguroso; el invernadero es un parámetro |
| Atmósfera | gas, presión, gravedad, temperatura → altura de escala, color del cielo | Riguroso con la composición **elegida**; que un planeta retenga ese aire solo se acota con el escape térmico |
| Agua | temperatura y presión → hielo, líquido o vapor | Riguroso el estado; la cantidad de agua se elige |
| Continentes | tectónica o ruido → relieve global | Ilustrativo |
| Relieve local | lluvia, gravedad, roca → LEM, cráteres, dunas | Procesos reales con calibración terrestre; en otra gravedad, ley de escala |
| Biomas | temperatura y lluvia → Whittaker | Válido solo para vida como la terrestre |
| Color de la vegetación con otra luz | — | Especulativo |
| Radiación X y ultravioleta, chorros | — | No se modela; en un caso real podría esterilizar el planeta |

La ficha de cada mundo debería mostrar esa columna, igual que hace hoy el `README.md` de BlackHole.

¿Pueden existir planetas ahí? Wada et al. (2019, 2021) proponen que se formen en el polvo alrededor de agujeros
supermasivos, pero a varios pársecs, no a 100 M, y sin observación que lo respalde. Aquí se elige la órbita, no se predice.

## 4. Precisión, del espacio al suelo

El problema se resuelve **separando dos escalas que nunca se mezclan**, no con más bits.

- Con M87\*, la Tierra mide 6,6·10⁻⁷ M. A 100 M, el menor incremento de un `float` es de 7,6·10⁻⁶ M: 73 000 km
  **[cálculo]**. En el trazador el planeta es un punto, y así debe quedarse.
- A la inversa, mover la cámara 100 000 km desplaza el agujero 10⁻⁷ radianes, mil veces menos que un píxel. El cielo
  depende solo de la órbita: **se traza una vez a un mapa de cubo y se refresca despacio**, no en cada fotograma.
- En el suelo, un `float` con origen en el centro del planeta salta de 0,5 en 0,5 m: temblor visible. En `double` el salto
  es de 10⁻⁹ m.
- Unreal 5.6 usa `double` en CPU y su mundo llega a 44 millones de km del origen (`EngineDefines.h:41`) **[código]**: el
  planeta cabe a escala real. La estrella, a 150 millones de km, no; basta una luz direccional.
- En GPU se sigue trabajando en `float`: los vértices de cada parche van relativos a su centro y a la cámara. El error a
  10 km es de 1 mm.
- La profundidad invertida en coma flotante cubre la escala planetaria (Outerra, 2012), y es lo que ya usa Unreal.
- Con parches de 64 celdas, bajar a 0,3 m por celda pide 19 niveles de *quadtree* **[cálculo]**.
- Un recorte de 10 km se genera plano; en su borde la esfera ya ha caído 2 m. Es una corrección pequeña, pero hay que aplicarla.

## 5. Enfoques

Los costes van en líneas afectadas porque el código lo escriben agentes. Escribir 5000 líneas me lleva unos diez minutos;
el tiempo real lo ponen las compilaciones, las capturas y el juicio visual de Rodrigo.

| | A. Unreal con bibliotecas comunes | B. OpenGL propio | C. Híbrido por ficheros |
|---|---|---|---|
| Idea | Proyecto nuevo de Unreal; `terrain_gen` y un `world_model` nuevo se enlazan como bibliotecas | Llevar el trazador a Procedural Terrain y hacer allí la esfera | Procedural Terrain exporta recortes y Unreal solo los dibuja |
| Trazador de Kerr | Se reutiliza; se rehace la composición (~400 líneas) | Portar ~900 líneas de shader y ~1500 de C++ | Como A |
| Generador | Enlazar con `std::execution` y GLM dentro de un módulo de Unreal; sin cambios de fondo | Sin cambios | Sin cambios |
| Esfera con niveles de detalle | Nueva (~1500 líneas) | Nueva (~1500) y pasar cámara, sombras y agua a coordenadas relativas | Como A |
| Atmósfera desde órbita | La del motor, que admite vista desde el espacio y dos luces | Nueva: la actual es de Tierra plana | Como A |
| Agua, hierba y árboles | **Rehacer** (~10 500 líneas de `render` y `veg` no se portan) | **Se conservan**, adaptados | Rehacer |
| Nubes, Nanite, iluminación global | Incluidos | Por hacer | Incluidos |
| Mundos infinitos por semilla | Sí | Sí | No: solo los exportados |

Las líneas son **[estimación]**, salvo el tamaño de lo existente, que está contado.

**Recomendación: A, empezando por C.** El prototipo usa un recorte exportado, que no exige tocar Procedural Terrain ni
resolver el enlazado, y solo si la idea convence se enlaza el generador. Las razones:

- Lo que falta (atmósfera esférica, coordenadas grandes, nubes, luz indirecta) viene hecho en Unreal; lo que se pierde es
  el dibujado de agua y vegetación, y un mundo árido no lo necesita al principio.
- `terrain_gen` ya está separado de OpenGL. No hace falta una biblioteca común nueva para el relieve, solo una fina para
  la física del mundo, sin motor y con tests propios.

**Cuándo elegir B**: si lo que se quiere es explorar a pie los paisajes de Procedural Terrain tal como se ven hoy, con el
agujero como decorado. Es menos trabajo para ese objetivo concreto y peor base para planetas enteros.

Límites conocidos de la atmósfera de Unreal, según su documentación: una sola atmósfera planetaria en pantalla, sin
dispersión múltiple para la segunda luz y posibles defectos al pasar del suelo al espacio. Para un planeta basta; para
varios a la vez, no. Existen complementos comerciales de planetas (WorldScape), que no se han probado.

## 6. Primer prototipo

**«Amanecer en M87\*»**: un planeta árido del tamaño de la Tierra, con cielo de Rayleigh, el escenario de §3.2 y un
descenso continuo de 400 km a 2 m. Relieve global de ruido y cráteres, y **un** recorte de Marte o del volcán exportado
desde Procedural Terrain. Sin agua, vegetación ni nubes: así se prueba lo dudoso, no lo que ya se sabe hacer.

Composición propuesta: trazar el cielo a un mapa de cubo y sumarlo en los píxeles sin geometría, atenuado por la
transmitancia de la atmósfera. Resuelve el tapado del planeta y el coste por fotograma.

| Criterio | Cómo se mide | Umbral |
|---|---|---|
| El agujero está donde dice la física | Sombra en modo silueta frente al borde analítico del observador en órbita | ≤ 1 píxel |
| La tierra tapa el cielo | Píxeles del cielo bajo el horizonte, con el cielo en color de control | 0 |
| Horizonte correcto | Depresión del horizonte a 400 km: 19,8° | ≤ 1 píxel |
| Sin temblor | Reproyección de vértices en `float` frente a `double`, a 2 m del suelo | ≤ 0,1 píxeles |
| Sin grietas ni saltos | Píxeles de fondo entre parches durante todo el descenso | 0 |
| Fluidez | Percentil 99 del fotograma a 1080p en la RTX 4060 portátil | ≤ 16,6 ms |
| Luz coherente | Irradiancia del disco integrada desde el mapa de cubo, frente al trazador de CPU | ≤ 5 % |

Además, un juicio que no se automatiza: dos láminas, desde órbita y desde el suelo, y que a Rodrigo le den ganas de bajar.

**Orden para fallar pronto**: 1) mapa de cubo con el agujero y una esfera lisa delante; 2) esfera con niveles de detalle y
descenso; 3) recorte real encajado; 4) atmósfera y láminas. Si el paso 2 no cumple temblor y fluidez, se para ahí.

Tamaño: unas 2500 líneas **[estimación]**. Contando correcciones, menos de media hora mía de escritura; las compilaciones y
capturas de Unreal lo llevan a una o varias sesiones, según la cola y las veces que haya que repetir.

## 7. Plan y riesgos

| Fase | Contenido | Se pasa si |
|---|---|---|
| 0 | Decisiones de §9 y proyecto nuevo | Rodrigo elige escenario y motor |
| 1 | Prototipo de §6 | Los siete criterios y el visto bueno visual |
| 2 | `world_model`: de la física a la receta (temperatura, aire, agua, gravedad) | La Tierra y Marte salen reconocibles con sus datos reales |
| 3 | Enlazar `terrain_gen` y generar recortes según la zona visitada | Misma semilla, mismo recorte; borde sin escalón |
| 4 | Agua, nubes y biomas | Un mundo oceánico y uno templado |
| 5 | Catálogo: semillas, ficha con lo riguroso y lo ilustrativo, viaje entre mundos | Diez mundos distintos a simple vista |

| Riesgo que puede matarlo | Señal | Respuesta |
|---|---|---|
| El recorte simulado no casa con el relieve global | Se ve un cuadrado desde el aire | Tomar del relieve global el contorno del LEM; si no basta, limitar el paseo al recorte |
| Un planeta entero es enorme y aburrido | Diez minutos de vuelo sin nada que mirar | Lugares elegidos, no todo el globo; amplificación en GPU (Cortial et al., 2020) |
| El cielo correcto decepciona: disco oscuro y rojizo | La lámina nocturna no impresiona | Exposición nocturna y un modo «cine» rotulado como ilustrativo |
| La memoria: 32 GB compartidos con otras sesiones y 8 GB de vídeo | Procesos cerrados por falta de RAM, como ya ocurrió | Un solo Unreal a la vez; recortes en caché de disco |
| La atmósfera de Unreal falla en la transición | Saltos o anillos al subir | Atmósfera propia en shader; es un coste acotado |
| Dos proyectos vivos que se estorban | Cambios en `terrain_gen` rompen los mundos | Versión fijada y sus pruebas `Golden.*` como contrato |
| Alcance sin fin | La fase 2 empieza sin cerrar la 1 | Las puertas de esta tabla |

## 8. Qué existe ya

| Trabajo | Qué aporta | Qué deja libre |
|---|---|---|
| [SpaceEngine](https://spaceengine.org/news/blog220830/) | Lo más parecido: agujeros negros con geodésicas y discos volumétricos junto a planetas procedurales a escala real | En 2022 citaba como mejora futura que los agujeros iluminasen planetas; no he comprobado si ya lo hace. No he encontrado que simule la erosión de sus relieves |
| [Outerra](https://outerra.blogspot.com/2012/11/maximizing-depth-buffer-range-and.html) | La Tierra entera, del espacio al suelo; referencia en precisión de profundidad | Solo la Tierra, desde datos reales |
| [Procedural Tectonic Planets](https://perso.liris.cnrs.fr/eric.galin/Articles/2019-planets.pdf) (Cortial et al., 2019) | Continentes por placas a escala global | El detalle fino es ruido o datos reales: no garantiza ríos coherentes |
| [Real-time hyper-amplification of planets](https://doi.org/10.1007/s00371-020-01923-4) (Cortial et al., 2020) | Añade ríos y relieve en GPU, a todas las escalas | No hay código publicado que haya localizado |
| [WorldScape](https://iolacorp-1.gitbook.io/worldscape-plugin) | Planetas en Unreal, de pago | Terreno de ruido; sin física del mundo |
| [James et al. (2015)](https://arxiv.org/abs/1502.03808) | El trazador de *Interstellar*, con cámaras en órbita y haces de rayos | Fuera de tiempo real |
| [Schnittman (2019)](https://arxiv.org/abs/1910.00940) | Habitabilidad junto a un agujero con gas; base de §3.1 | — |
| [Bakala et al. (2020)](https://arxiv.org/abs/2001.10991), [Opatrný et al. (2017)](https://arxiv.org/abs/1601.02897) | Planetas calentados por el fondo cósmico cerca de un agujero casi extremo | Fuera del alcance numérico del trazador |
| [Wada et al. (2019)](https://arxiv.org/abs/1909.06748) y [(2021)](https://arxiv.org/abs/2007.15198) | Formación de planetas alrededor de agujeros supermasivos | A pársecs, no a 100 M |
| [Domingos et al. (2006)](https://ui.adsabs.harvard.edu/abs/2006MNRAS.373.1227D/abstract) | Límites de estabilidad en radios de Hill | — |
| [Atmósfera de Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/sky-atmosphere-component-in-unreal-engine) | Vista desde el espacio y dos luces | Límites citados en §5 |

El hueco propio no es la escala, que ya la tiene SpaceEngine, sino **un mundo cuya cadena, del agujero al río, sale de
procesos calculados y comprobados, y dice qué parte es inventada**. No he encontrado ninguno que lo haga; la búsqueda no fue exhaustiva.

## 9. Decisiones para Rodrigo

1. **Escenario**: estrella que da la luz y disco tenue (recomendado), o disco como único sol, que obliga a un pico de unos
   2000 K y un mundo en penumbra anaranjada.
2. **Motor**: Unreal con bibliotecas (recomendado) u OpenGL si pesa más conservar el aspecto actual de Procedural Terrain.
3. **Rigor o espectáculo**: si el modo por defecto enseña el disco con su brillo real o con el de cine.
4. **Procedural Terrain**: si se acepta que, más adelante, su generador reciba la gravedad como parámetro.
5. **Primer mundo**: Marte o el volcán como recorte del prototipo.
