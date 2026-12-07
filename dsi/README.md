# Mindustry DSi

Port de [Mindustry](https://github.com/Anuken/Mindustry) para **Nintendo DSi / DS**, reescrito en C
con devkitARM + libnds. Este directorio contiene el port; el resto del repositorio es el código Java
original, que usamos como base y referencia.

![Las dos pantallas: el juego arriba y, abajo, el HUD: botones, oleada, minimapa y panel de bloques](docs/preview_screens.png)

![El juego en la pantalla táctil: arriba el HUD (con el botón nuevo de cambiar de pantalla), abajo el mapa con los botones de menú, pausa y devolver el juego arriba, y la vida de la nave en el recuadro de oleada](docs/preview_touch.png)

![Vista previa más amplia del mapa](docs/preview.png)

![El menú de inicio y las opciones](docs/preview_menus.png)

![La rama de tecnología: el árbol, el cuadro del nodo elegido y los materiales del núcleo](docs/preview_tech.png)

![Los materiales en el árbol: el plomo, aún sin conseguir, con su candado](docs/preview_tech_items.png)

![Bloques de distribución, energía y la fundidora de silicio](docs/preview_blocks.png)

![Los demás bloques de Serpulo: muros de titanio, plastanio, torio, fase y aleación, puertas, almacenes unidos al núcleo, descargador, cinta de titanio, horno, fundidora de aleación, crisol, paneles solares, baterías, RTG, reparadores y proyectores](docs/preview_serpulo.png)

![Líquidos: lagos y brea en el mapa, bombas, tuberías, tanques, puentes de líquidos, extractores, separador, generadores de vapor, reactor de torio, Wave y Tsunami](docs/preview_liquids.png)

![Unidades: fábrica terrestre, aérea y reconstructores, todas las unidades nuestras (naranja) y del enemigo (rojo), y los rayos de sap, láser curativo y relámpago curativo](docs/preview_units.png)

![El sistema de construcción: planes en la cola (claros), obras a medias que se llenan de abajo arriba, la nave y un poly construyendo con su rayo, un muro desmontándose y otro marcado en rojo para desmontar](docs/preview_construct.png)

![Más bloques de Serpulo: distribuidor, cintas blindada y de fase, taladro explosivo sobre torio, reactor de impacto caliente, multiprensa, cúpula de sobrecarga, diodos entre baterías y el punto y la torreta de reparación curando a dos daggers](docs/preview_serpulo2.png)

![Las mejoras del núcleo: el shard pasó a Fundación y luego a Núcleo (5x5), con un almacén unido a su izquierda; la gamma que sale de él mina carbón](docs/preview_core.png)

![El generador térmico: dos sobre roca de magma y roca caliente (con basalto alrededor) cargando una batería, y los cuatro muros de chatarra con sus variantes](docs/preview_thermal.png)

![El nivel 4: un scepter con su escudo, un arkyid, una antumbra y un quad enemigos, y una vela disparando su láser continuo](docs/preview_tier4.png)

![El nivel 5: el reconstructor tetrativo, un oct con su campo de fuerza, un reign, un corvus disparando su láser y un toxopid y un eclipse enemigos](docs/preview_tier5.png)

![La lógica: un microprocesador dibuja un hexágono que gira en la pantalla lógica y un triángulo con un cuadrado en la grande; alrededor, el interruptor, el mensaje, la celda y el banco de memoria, el iluminador, el procesador lógico, el hiperprocesador y la pantalla de tile](docs/preview_logic.png)

![La campaña: el planeta Serpulo arriba, girado hacia Frozen Forest (anillo amarillo, con su icono y su nombre), y la lista de sectores abajo, con Ground Zero capturado; a la derecha, los cuatro mapas convertidos (Ground Zero, Frozen Forest, The Craters y Biomass Facility) como los muestra el minimapa](docs/preview_campaign.png)

![El planeta con tres zooms: de lejos, con las nubes y las luces rojas de las bases enemigas en el lado de noche; más cerca, girado hacia Biomass Facility; y de cerca, hacia The Craters, con los iconos de los sectores y el resto en sombra](docs/preview_planet.png)

![La cinta de plastanio (un muelle de carga, pilas de 10 items en camino y la descarga en una cinta) y dos impulsores de masa: el de la izquierda acaba de disparar su carga al de la derecha, que la reparte](docs/preview_driver.png)

![Las torretas 4x4: Spectre (balas de torio), Meltdown (láser continuo, enfriado con agua) y Foreshadow (raíl) contra unidades grandes](docs/preview_turrets4.png)

![Las torretas nuevas en combate: rayos de Arc y Lancer, Salvo, Ripple, Fuse, Swarmer y Cyclone, y los taladros neumático y láser](docs/preview_turrets.png)

*Vista previa generada en PC con el mismo código del mundo y de gráficos que usa la ROM (`make -C tests preview`).*

## Estado: pre-alfa

Lo que ya funciona:

- Mapa de 256x256 casillas (el tamaño de los mapas del original) generado por semilla: piedra, arena, arena oscura, rocas, vetas de cobre, plomo,
  carbón, titanio y torio (estas dos, lejos del núcleo), y zonas calientes (roca de magma, roca caliente
  y basalto alrededor) lejos del núcleo.
- Núcleo (core shard) de 3x3 que recibe los recursos.
- Bloques, con los costos del original:
  - **Cinta transportadora**, con las piezas curvas y en T del original (autotiling de `Autotiler.java`).
    Como `Conveyor.java`: hasta 3 items por casilla, a 0,4 casillas uno del otro, que avanzan 0,03
    casillas por tick (0,08 la de titanio y la blindada): unos 4,2 items/s (11 la de titanio). Entran
    por detrás en el borde, y por un lado en el medio cuando todos los de la casilla pasaron de 0,7.
  - **Cruce** (`junction`): los items lo atraviesan en línea recta, en los dos ejes.
  - **Enrutador**.
  - **Clasificador** (`sorter`): el item elegido sigue recto, los demás salen por los lados alternando.
    En el centro se ve el color del item configurado, como en el original.
  - **Taladro mecánico** (2x2, nivel 2), **taladro neumático** (2x2, nivel 3: también titanio) y
    **taladro láser** (3x3, nivel 4: también torio; usa 1,1 de energía por tick). En el centro se ve el
    color del mineral que extraen.
  - **Prensa de grafito** (2x2): 2 de carbón → 1 de grafito cada 90 ticks.
  - **Puente de cintas**: salta hasta 4 casillas por encima de lo que haya en medio. Se enlaza solo al
    colocar el segundo puente en la dirección elegida. Cada item tarda 74 ticks en cruzar, como el original.
  - **Compuerta de desborde**: manda los items de frente y, si el frente está lleno, a los lados.
    La **compuerta inversa** (`underflow-gate`) hace lo contrario.
  - **Fundidora de silicio** (2x2): 1 carbón + 2 arena → 1 silicio cada 40 ticks, con 0,5 de energía por tick.
  - **Mezcladora de pirotita** (2x2): 1 carbón + 2 plomo + 2 arena → 1 pirotita cada 80 ticks (0,2 de energía).
  - **Compresor de plastanio** (2x2): 2 titanio → 1 plastanio cada 60 ticks (3 de energía).
  - **Tejedor de fase** (2x2): 4 torio + 10 arena → 1 tejido de fase cada 120 ticks (5 de energía).
  - **Generador de combustión**: quema carbón (1 cada 120 ticks) y da 1 de energía por tick, suficiente
    para dos fundidoras.
  - **Nodo de energía**: une todo lo que esté a 6 casillas o menos (hasta 10 enlaces). Los edificios
    eléctricos que se tocan también quedan conectados, como en el original. Si la red pide más de lo que
    produce, todo va más lento en proporción.
  - **Muro de cobre** (320 de vida) y **muro de cobre grande** (2x2, 1280).
  - **Torreta Duo**: se carga con cobre, grafito o silicio por cinta y dispara a los enemigos.
  - **Scatter** (2x2, antiaérea): dispara flak de plomo solo a unidades aéreas; la bala explota al pasar
    cerca de una (`FlakBulletType`) y hace daño de área en el aire.
  - **Hail** (artillería): dispara proyectiles de grafito o silicio solo a unidades de tierra; caen donde
    apuntó (`scaleLife`) y hacen daño de área al tocar el suelo.
- **Diez torretas más**, con los valores de `Blocks.java` (alcance, recarga, ráfagas, munición, daño):
  - **Scorch**: lanzallamas de carbón o pirotita, corto alcance, atraviesa a los enemigos de tierra.
  - **Arc**: rayo eléctrico (`LightningBulletType`) que salta entre enemigos; usa energía.
  - **Lancer**: carga y dispara un láser que atraviesa hasta 4 enemigos; usa energía.
  - **Parallax**: rayo tractor que atrae y daña a las unidades aéreas.
  - **Segment**: defensa puntual que derriba las balas enemigas.
  - **Salvo**: ráfagas de 4 (cobre, grafito, pirotita, silicio teledirigido, torio).
  - **Ripple** (3x3): artillería de 4 proyectiles; el plastanio se parte en fragmentos.
  - **Fuse** (3x3): escopeta de metralla, 3 líneas de daño instantáneo (titanio, torio).
  - **Swarmer**: misiles de pirotita teledirigidos con daño de área.
  - **Cyclone** (3x3): flak de plastanio contra aire y tierra, con fragmentos.
  Las de energía van más lentas si la red no da abasto. Los rayos se dibujan con sprites rotados.
- **Más bloques de Serpulo** (fase 1 de «todo Serpulo»), con los valores de `Blocks.java`:
  - **Muros** de titanio, plastanio, torio, fase (desvía balas) y aleación (lanza rayos al recibir
    golpes), cada uno en tamaño 1x1 y 2x2. **Puertas** (1x1 y 2x2): A sobre una la abre o la cierra;
    abierta deja pasar a las unidades.
  - **Contenedor** y **almacén** (`vault`): si tocan el núcleo, suman su capacidad a la de él; si no,
    guardan sus propios items. **Descargador** (`unloader`): saca items (todos o el del filtro) de un
    almacén o del núcleo. **Clasificador invertido** y **cinta de titanio** (más rápida).
  - **Horno** (plomo + arena → metavidrio), **pulverizador** (chatarra → arena), **fundidora de
    aleación** (cobre, plomo, titanio y silicio → aleación sobrecargada), **mezcladora explosiva**
    (pirotita + esporas → compuesto explosivo), **crisol de silicio** e **incinerador**.
  - **Panel solar** y **panel solar grande**, **batería** y **batería grande** (guardan lo que sobra y
    lo dan cuando falta), **nodo de energía grande**, **torre de aleación** y **generador RTG** (torio
    o tejido de fase).
  - **Reparador** y **proyector reparador** (curan los edificios cercanos; el silicio o el tejido de
    fase los potencia), **proyector de sobrecarga** (acelera lo que hay alrededor), **proyector de
    fuerza** (escudo circular que absorbe balas hasta romperse) y **mina eléctrica**.
  - **Líquidos** (fase 2): agua, escoria, petróleo y criofluido. El mapa trae lagos (agua honda,
    poco profunda y orillas) y pozos de brea. Bombas mecánica, rotatoria y de impulso, extractor de
    agua y de petróleo, tuberías (normal, pulsante, chapada), enrutador, unión y puente de líquidos,
    conducto de fase, tanque y contenedor de líquidos, separador, desensamblador, mezclador de
    criofluido, prensa de esporas, generadores de vapor y diferencial, y el **reactor de torio**
    (se enfría con criofluido; si se calienta, explota). Las torretas usan agua o criofluido para
    disparar más rápido; **Wave** y **Tsunami** apagan y empujan a los enemigos. El agua honda no se
    puede cruzar y la poco profunda frena a las unidades de tierra.
  - **Unidades** (fase 3): **fábrica terrestre** (dagger, crawler, nova), **fábrica aérea** (flare,
    mono) y los **reconstructores aditivo** (3x3: dagger→mace, nova→pulsar, crawler→atrax,
    flare→horizon, mono→poly) y **multiplicativo** (5x5: mace→fortress, pulsar→quasar,
    atrax→spiroct, horizon→zenith, poly→mega), con los costes, tiempos y energía de `Blocks.java`.
    La unidad sale por el frente (la flecha del bloque); si delante hay un reconstructor que la
    mejora, entra en él. Como en el original, hay un límite de 8 unidades de cada tipo.
  - **Torretas 4x4** (fase 4), con los valores de `Blocks.java`:
    - **Spectre**: ametralladora de dos cañones (grafito, torio o pirotita); el torio y la pirotita
      atraviesan a dos enemigos y todas las balas empujan.
    - **Meltdown**: láser continuo de 230 ticks (78 de daño cada 5 ticks a todo lo que toca) que gira
      a media velocidad mientras dispara. Usa 17 de energía por tick y, como en el original, **solo
      se recarga con refrigerante** (agua o criofluido): sin él no vuelve a disparar.
    - **Foreshadow**: cañón de raíl con aleación sobrecargada (5 por disparo) y 10 de energía por tick.
      Apunta a la unidad con más vida y su disparo atraviesa todo lo que hay en la línea: cada unidad
      que cruza le resta su vida al daño que queda (1350 al salir).
  - **Más bloques de Serpulo** (fase 5), con los valores de `Blocks.java`:
    - **Distribuidor** (enrutador 2x2) y **cinta blindada** (velocidad de la de titanio; por los
      lados solo acepta items de otras cintas).
    - **Cinta de fase**: puente de 12 casillas que usa energía (0,3 por tick) y lleva un item cada 2 ticks.
    - **Multiprensa**: 3 carbón + agua + 1,8 de energía → 2 grafito cada 30 ticks.
    - **Taladro explosivo** (4x4, nivel 5, guarda hasta 20 items).
    - **Reactor de impacto** (4x4): con compuesto explosivo, criofluido y 25 de energía por tick se va
      calentando y llega a dar 130 por tick. Si lo destruyen caliente, explota en 23 casillas.
    - **Cúpula de sobrecarga**: +150 % de velocidad en 25 casillas con tejido de fase, silicio y energía.
    - **Punto y torreta de reparación**: curan a nuestras unidades dañadas cercanas con un láser.
      La torreta va más rápida con refrigerante.
    - **Diodo**: pasa energía de las baterías de atrás a las de delante, nunca al revés.
  - **Cinta de plastanio e impulsor de masa** (fase 7), con la lógica de `StackConveyor` y
    `MassDriver`:
    - **Cinta de plastanio**: la primera de una línea es el muelle de carga (acepta un solo tipo de
      item, hasta 10); con la pila llena la pasa entera a la siguiente, que tarda 15 ticks en
      recogerla, y la última la reparte como un enrutador. Las de en medio no aceptan items por los
      lados. Los bordes se dibujan según el estado, como en el original.
    - **Impulsor de masa** (3x3, alcance 55 casillas, 1,75 de energía por tick): con A se elige uno y
      con A sobre otro se enlazan. Solo acepta items con un enlace; con 10 o más gira hacia su destino,
      espera a que el otro gire hacia él y dispara hasta 120 items en un proyectil (recarga de 200
      ticks). El que recibe los reparte a los bloques de alrededor. El proyectil daña a los enemigos
      que encuentra (75) y entonces la carga se pierde.
  - **Mejoras del núcleo** (`CoreBlock`): **Fundación** (4x4, 3500 de vida, 9000 de capacidad; cobre 3000,
    plomo 3000, silicio 2000) y **Núcleo** (5x5, 6000 de vida, 13000 de capacidad; además 4000 de torio).
    Se colocan encima del núcleo actual, que tiene que quedar cubierto entero, y lo sustituyen al
    momento, sin obra (`canReplace` + `placeBegan`): se cobra el costo y los almacenes que ahora lo tocan
    se le unen. El núcleo nuevo da otra nave (la actual sigue volando hasta que la destruyan) y sube el
    límite de unidades por tipo (8 → 16 → 24).
    - **Beta** (170 de vida, minería de nivel 1, carga 50) y **gamma** (220 de vida, nivel 2, así que
      también mina carbón y arena; carga 70), con dos cañones alternos y la misma bala que la alpha.
  - **Generador térmico** (2x2): solo sobre suelo caliente; da 1,8 de energía por tick por cada unidad
    de calor de sus casillas (roca caliente 0,5, roca de magma 0,75), hasta 5,4 sobre magma. Al
    tocarlo muestra el calor y la energía por segundo.
  - **Muros de chatarra** (1x1, 2x2, 3x3 y 4x4; 240 de vida por casilla, 6 de chatarra por casilla),
    con el dibujo elegido por posición entre las variantes del original; se construyen más deprisa
    que los demás muros (`buildCostMultiplier` 4).
  - **Reconstructor exponencial** (7x7; fase 10): mejora unidades de nivel 3 al 4 en 90 s con
    silicio 850, titanio 750 y plastanio 650, 13 de energía por tick y 1 de criofluido por tick (sin
    criofluido se para). Zenith → antumbra, spiroct → arkyid, fortress → scepter, mega → quad y
    quasar → vela. Su investigación cuesta más de 65535 de algunos items, así que se cobra de cien en cien.
    - **Scepter** (9000 de vida, blindaje 20): cañón principal con relámpagos y dos ametralladoras;
      cada segundo da escudo (25, hasta 250) a las unidades aliadas cercanas.
    - **Vela** (8200): láser continuo (unas 22 casillas de alcance) que daña enemigos y cura edificios propios.
    - **Arkyid** (8000, patas): cuatro rayos de sap que le devuelven vida y un mortero.
    - **Antumbra** (7200, aérea): misiles y balas; prefiere atacar generadores.
    - **Quad** (6000, aérea): sobrevuela en círculos soltando bombas que dañan enemigos y curan
      edificios propios; prefiere baterías y fábricas.
    - En las oleadas aparecen scepter (desde la 41), vela (100) y antumbra (120), como en `Waves.java`.
  - **Reconstructor tetrativo** (9x9; fase 11): mejora unidades de nivel 4 al 5 en 4 minutos con
    silicio 1000, plastanio 600, aleación sobrecargada 500 y tejido de fase 350, 25 de energía por tick y
    3 de criofluido por tick. Antumbra → eclipse, arkyid → toxopid, scepter → reign, quad → oct y
    vela → corvus. Su investigación pide, por ejemplo, 199000 de plomo (cobrado de cien en cien).
    - **Reign** (24000 de vida, blindaje 30): dos cañones alternos cuyas balas atraviesan hasta 10
      enemigos, con daño de área y 3 fragmentos en cada impacto.
    - **Corvus** (18000, patas): carga 80 ticks sin moverse y dispara un láser de 460 (57 casillas)
      que hace 560 de daño, suelta relámpagos cada 35 unidades a lo largo y cura un 25 % a los
      edificios propios que toca.
    - **Toxopid** (22000, patas): dos escopetas de metralla (2 líneas de 110 abiertas 17°) y un cañón
      de artillería con relámpagos que se parte en 9 fragmentos explosivos.
    - **Eclipse** (22000, aérea): dos láseres de 115 y cuatro cañones de flak; prefiere atacar
      reactores y baterías.
    - **Oct** (24000, aérea, sin armas; `DefenderAI`): sigue a la unidad aliada con más vida (si no,
      se queda junto al núcleo), con un **campo de fuerza** de 140 de radio que absorbe las balas
      enemigas (hasta 7000, se recarga 4 por tick y, si se rompe, tarda 8 s más) y un **campo de
      reparación** que da 130 de vida cada 2 s a las unidades aliadas cercanas.
    - En las oleadas aparecen reign (desde la 81), corvus (145, con 100 de escudo) y toxopid (210,
      con 1000), como en `Waves.java`.
  - **Fábrica naval** (3x3, fase 12): flota (se construye sobre agua, también profunda) y fabrica
    **risso** (45 s, silicio 20 y metavidrio 35) y **retusa** (35 s, silicio 15 y titanio 20) con
    1,2 de energía. Las unidades navales (`UnitWaterMove`) solo se mueven sobre suelos líquidos
    (agua, agua con arena, alquitrán) siguiendo su propio campo de caminos (`Pathfinder.costNaval`:
    lejos de la orilla), y la fábrica espera a tener agua delante para sacarlas.
    - **Risso** (280, blindaje 2): ametralladoras giratorias y un lanzamisiles teledirigido.
    - **Retusa** (270, blindaje 3): láseres que curan edificios propios y minas submarinas
      teledirigidas que solo dañan unidades de tierra y agua (40 de área).
  - **Cargas y lanzamientos** (fase 13):
    - **Cinta de carga** y **enrutador de carga** (3x3): llevan unidades (de hasta 3 bloques de
      tamaño, `payloadLimit`) de bloque en bloque, un bloque cada 45 ticks. Las fábricas y los
      reconstructores sueltan su unidad en la cinta que tienen delante (alineada y que no los mire),
      y una cinta lleva la unidad al reconstructor que tenga delante. Al final de la cinta, si no
      hay nada construido, la unidad baja al suelo. El enrutador la manda al siguiente lado que la
      acepte, girando como `PayloadRouter.pickNext`.
    - **Lanzadera** (`advanced-launch-pad`, 4x4): guarda hasta 100 items de un tipo y, con 8 de
      energía y petróleo, los lanza cada 30 s al sector elegido (A sobre la lanzadera: el siguiente
      sector capturado). Los items llegan al sector al guardar la partida.
    - **Plataforma de aterrizaje** (4x4): se configura con un item como el clasificador; con 1500 de
      agua recibe hasta 100 de ese item de los lanzados a este sector y los reparte alrededor.
    - **Acelerador interplanetario** (7x7): recoge los materiales de un núcleo (cobre y plomo 8000,
      silicio 5000, torio 4000) y se carga con 10 de energía. Como este port solo tiene Serpulo,
      al terminar muestra «Listo: sin planetas».
  - **Lógica** (fase 14), como `LogicBlock`, `LExecutor`, `MemoryBlock`, `MessageBlock`, `SwitchBlock`,
    `LogicDisplay` y `LightBlock`:
    - **Microprocesador**, **procesador lógico** y **hiperprocesador** (2, 8 y 25 instrucciones por
      tick; el hiper gasta criofluido). Ejecutan mlog con las instrucciones `set`, `op` (38
      operaciones), `jump`, `end`, `stop`, `wait`, `read`, `write`, `print`, `printflush`, `draw`,
      `drawflush`, `getlink`, `control` (enabled, config, color), `sensor` y `packcolor`, y las
      variables `@counter`, `@time`, `@tick`, `@ipt`, `@links`, `@this`, `@thisx`, `@thisy`, `@pi`…
    - **Celda de memoria** (64 valores) y **banco de memoria** (512), **mensaje**, **interruptor**
      (A lo enciende o apaga), **pantalla lógica**, **pantalla lógica grande**, **pantalla de tile** y
      **iluminador** (con 5 de energía da luz en la oscuridad).
    - A sobre un procesador o un mensaje abre su **editor táctil** en la pantalla de abajo (el juego
      espera): la lista de instrucciones (tocar una la elige, tocarla otra vez la edita; Nueva,
      Borrar, Sube y Baja, o X, Y, L y R), la instrucción y su tipo se eligen de una lista y cada
      argumento se escribe con el teclado en pantalla (o tocando una de las sugerencias: las
      variables y enlaces del procesador). Los saltos siguen a su instrucción al insertar, borrar o
      mover. START acepta, B vuelve.
- Items: cobre, plomo, arena, carbón, grafito, silicio, titanio, torio, plastanio, tejido de fase,
  pirotita, metavidrio, chatarra (vetas nuevas), esporas, compuesto explosivo y aleación sobrecargada.
  Cadenas de producción: carbón → prensa → grafito, carbón + arena + energía → silicio,
  titanio → plastanio, torio + arena → tejido de fase y carbón + plomo + arena → pirotita.
- **Construcción** (fase 6), como `BuilderComp`, `ConstructBlock`, `Build` e `InputHandler` del original:
  - Con A pones un **plan** (`BuildPlan`) en la cola de tu nave: se ve el bloque en claro, como un
    fantasma, todavía no es un edificio (los enemigos no lo atacan) y no cuesta nada. B sobre un plan lo
    quita de la cola; sobre un bloque, lo marca en rojo para desmontarlo (sigue funcionando hasta entonces).
    Un plan en el mismo sitio sustituye al anterior, y uno sobre el mismo bloque girado solo lo gira.
  - La nave trabaja el primer plan de la cola que tiene a su alcance (220 unidades, `buildingRange`) y
    merece la pena (`shouldSkip`: salta los que esperan materiales que el núcleo no tiene); los anteriores
    pasan al final de la cola. Al llegar a él lo **empieza** (`beginPlace`): si el núcleo tiene al menos
    uno de cada material, el plan se convierte en una **obra** («Construyendo», 10 de vida); si no, se
    queda como plan atascado (`stuck`).
  - La obra avanza a la velocidad de la nave (`buildSpeed` 0,5), con un rayo amarillo, durante el
    `buildTime` del bloque: la suma de `Item.cost` × cantidad de sus materiales (los muros ×6, el enrutador
    ×4, el cruce, los clasificadores, las compuertas y el distribuidor ×3). Una Duo tarda 35 ticks; un
    reactor de torio, 25 segundos. Los materiales **se pagan poco a poco**; si se acaba alguno, espera.
  - **Desmontar** (`beginBreak`): el bloque se vuelve una obra que va hacia atrás con el mismo tiempo y
    devuelve la mitad (`deconstructRefundMultiplier`); en una obra a medias, deshace el trabajo y devuelve
    la mitad de lo pagado. La obra conserva la fracción de vida del bloque, y al revés al terminar.
  - Una obra sin plan se queda como está; poner el mismo bloque encima la retoma. Si el enemigo destruye
    una obra, el plan sigue en la cola y la nave la empieza otra vez.
  - Las obras se dibujan con la parte hecha normal y el resto en color de plano, llenándose **de abajo
    arriba** fila a fila (el original lo hace píxel a píxel con un shader).
  - Los **poly** ayudan con el plan de la nave (`BuilderAI`) y, si la nave no construye, levantan de
    nuevo lo que destruyó el enemigo (`RebuildAI`).
  - Hasta 250 planes en la cola.
- **Combate**:
  - Oleadas cada 2 minutos (la primera a los 4). Qué sale, cuántos y con cuánto escudo sigue los grupos
    de `Waves.java` del original para las unidades que hay:
    - **Dagger** (desde la oleada 1): camina y dispara con dos cañones.
    - **Crawler** (oleadas 5 a 14): corre hacia lo más cercano y explota (80 de daño en 5,5 casillas,
      ×0,68 contra edificios). Explota también si lo matas. La explosión se calcula con los rayos de
      `Damage.tileDamage`: cada edificio absorbe daño según su vida, así que un muro protege lo que hay detrás.
    - **Flare** (desde la oleada 13): avión rápido que llega desde el borde del mapa, sobrevuela las rocas y
      ataca dando pasadas en círculo (`circleAttack`), con ráfagas de 3 disparos.
    - Después llegan **mace** (lanzallamas, blindaje 4), **fortress** (artillería), **nova**, **pulsar**
      (relámpagos) y **quasar** (láser), **atrax** y **spiroct** (con patas: pasan por encima de los
      edificios y del agua honda; el spiroct roba vida con sus rayos), **horizon** (bombardea fábricas)
      y **zenith** (misiles; va a por almacenes y baterías). Con el **blindaje** (`armor`) cada impacto
      pierde ese daño, pero siempre pasa al menos una décima parte.
  - **Tus unidades** (de las fábricas): las de tierra y las aéreas de combate van hacia el punto de
    aparición enemigo y esperan fuera de la zona de caída (la oleada mata lo que haya dentro), luchando
    con lo que se acerque. El **mono** mina cobre o plomo (lo que menos tenga el núcleo) y lo lleva al
    núcleo; el **poly** construye contigo y reconstruye lo que el enemigo te destruye y el **mega**
    repara edificios dañados. Las balas de nova, poly y mega curan nuestros edificios al tocarlos.
  - **Tu nave alpha** (`UnitTypes.alpha`, 150 de vida; beta o gamma con un núcleo mejorado): sale del núcleo y vuela hacia el cursor.
    - Dispara sola al enemigo más cercano, como con los controles de móvil del original.
    - Si dejas el cursor sobre cobre o plomo sin construir encima, lo **mina** (la nave es de nivel 1, así
      que no puede con el carbón). Cerca del núcleo el mineral va directo a él; lejos, la nave carga hasta 30.
    - Si la destruyen, el núcleo construye otra en 2 segundos.
  - Torretas, daggers y la alpha **apuntan por delante** del objetivo (`Predict.intercept`), así que la Duo
    acierta a los flares aunque sean más rápidos que sus balas.
  - Los enemigos caminan hacia el núcleo con un campo de rutas (`Pathfinder`): rodean las rocas, prefieren
    no atravesar edificios, y si uno les cierra el paso lo destruyen. Disparan al edificio más cercano a su
    alcance (también a las cintas, como en el original).
  - **Efectos**: explosiones animadas (`Fx.explosion`) al morir unidades, explotar crawlers o caer
    edificios (el núcleo encadena varias), chispas en cada impacto de bala, la unidad dañada parpadea en
    blanco, y los edificios destruidos dejan escombros (`rubble`) en el suelo durante un minuto, en una
    capa de fondo entre el suelo y los bloques.
  - **Sonido** con maxmod, usando los sonidos originales del juego: disparos de la Duo, de los enemigos y
    de la alpha, explosiones de unidades, crawlers, muros, edificios y núcleo, aviso de oleada, y los
    sonidos de colocar, quitar y pulsar botones. Suenan más bajo lejos de la cámara y a la izquierda o
    derecha según su posición. Cada uno está subido hasta casi el máximo (los originales son bajos) y
    entero hasta donde se queda en silencio, a 22 kHz. Para que no chisporroteen ni se corten entre sí,
    suenan como mucho 8 a la vez y 2 del mismo; si no caben, un disparo cede su sitio a una explosión, y
    cuantos más suenan juntos, más bajo va cada uno (la DS recorta la suma).
  - **Música** del original (`core/assets/music`): la del menú en el inicio, las opciones y la campaña, y
    en la partida, de vez en cuando, una de las nueve del juego al azar con silencios de medio minuto a un
    minuto entre ellas, como `SoundControl`. Va en la NitroFS de la ROM, en IMA ADPCM mono de 16 kHz
    (`tools/convert_music.py`, unos 11 MB), y `source/nds/music.c` la decodifica mientras suena. Se decodifica
    desde la interrupción del temporizador de maxmod, con 4 segundos de la pista leídos por adelantado en
    memoria, así que no se traba aunque un frame tarde (el autoguardado, un momento de mucha acción). Su volumen
    es una opción aparte («Volumen musica»). Si el cargador no deja leer la NitroFS, el juego sigue sin música.
  - La **Duo** usa los valores del original: alcance 160, recarga 20, dos cañones alternos, 2 disparos
    por cobre (daño 9) o 4 por grafito (daño 18, más alcance). Gira la cabeza hacia el objetivo.
  - **Scatter**: alcance 220, recarga 18, ráfagas de 2 disparos (5 ticks entre ellos), imprecisión 17°,
    4 disparos por plomo, 40 de daño de área en radio 15. **Hail**: alcance 235, recarga 60, 2 disparos
    por grafito, 3 por silicio (recarga ×1,2, teledirigido) o 4 por pirotita, 33 de daño de área en radio
    18,75.
  - Cada bloque tiene la vida del original (cinta 45, cruce 30, taladro 160, Duo 250, núcleo 1100...).
    Si destruyen el núcleo, se acaba la partida.
  - Las unidades, las cabezas de las torretas y las balas giran con la **rotación por hardware** de la DS
    (32 matrices afines compartidas), sin sprites extra por cada ángulo.
- Simulación a 60 ticks/s: los taladros extraen, las cintas mueven los items y el enrutador los reparte.
  El taladro usa la fórmula de `Drill.java`: extrae el mineral mayoritario bajo él a
  `(600 + 50 × dureza)` ticks por item, divididos entre las casillas de mineral que cubre.
- **Sprites originales de Mindustry** convertidos a la DS: suelos con 3 variantes, menas, rocas,
  cintas animadas, taladro con el rotor girando y el color del mineral, núcleo con el color del equipo e iconos de items.
  Como ya no caben todos en la VRAM, los bloques poco comunes se copian a ranuras libres cuando
  aparecen en pantalla (una caché que reutiliza la ranura menos usada).
- **Guardar y cargar** en la tarjeta SD (o la flashcard), en `mindustry-dsi.sav` junto a la ROM:
  - Menú de pausa con START: continuar, rama de tecnología, llamar oleada, guardar, cargar, opciones y
    guardar y salir al menú.
  - Guardado automático al llegar cada oleada, como el autoguardado del original.
  - Al encender, se carga la última partida guardada.
  - El archivo se escribe primero en uno temporal, así un apagón no deja un guardado a medias. Un
    archivo dañado o de otra versión se rechaza sin tocar la partida en curso. Las partidas del mundo
    de 64x64 (versiones del guardado anteriores a la 11) ya no se cargan; la investigación de la
    campaña, que va aparte, se conserva.
- **Pantalla de carga** al encender, antes del menú, como la del original (`LoadRenderer`,
  `source/nds/loadview.c`): fondo negro con el brillo naranja y la cuadrícula de rombos, los dos rombos
  del centro, los cuatro paneles de las esquinas (los archivos cargados, unas barras del sistema, lo
  que tardó cada frame y el planeta en alambre de `PlanetGrid`) y la banda del medio, cuyos chevrones
  se encienden de fuera hacia dentro según avanza la carga, con la etapa encima (`[[ system ]]`,
  `sound`, `content`, `map`) y la versión. Se dibuja como el original en una pantalla 4:3, a escala de
  la DS y sin el bloom; al terminar se funde a negro y aparece el menú. Al entrar en una partida
  (continuar, nueva, un sector o reiniciarlo) la pantalla se funde a negro, la música se calla, el mapa
  se crea o se carga a oscuras y la vista nueva (con el minimapa entero) se dibuja antes de aparecer, en
  vez de verse a medio montar.
- **Menú de inicio**, como el del original: el logo de Mindustry sobre el mapa, que la cámara recorre
  despacio, y los botones con los iconos del juego: continuar la última partida, partida libre (un mapa
  generado), campaña, opciones, acerca de y salir.
- **Campaña de Serpulo** (fase 12): los cuatro primeros sectores del original, **Ground Zero**,
  **Frozen Forest**, **The Craters** y **Biomass Facility** (`SectorPresets.java`):
  - Los mapas son los `.msav` originales **a tamaño completo** (de 200x200 a 256x256 casillas), casilla
    por casilla, convertidos por `tools/convert_maps.py`: cada suelo, muro y mena pasa al más parecido
    del port (nieve, hielo, musgo, basalto, muros de nieve, hielo, esporas y dunas, con sus sprites),
    con el núcleo y todas las apariciones enemigas (hasta 4) en su sitio. Van comprimidos (RLE) en la
    ROM: los cuatro ocupan unos 44 KB.
  - Con sus **edificios abandonados** (`Team.derelict`): los muros de chatarra, cintas, enrutadores,
    taladros, Duos, Hails, hornos, cultivadores, contenedores, la fábrica aérea... que el mapa original
    tiene en ruinas (de 20 a 59 por sector), un tono más oscuros. Como en el original no hacen nada (no
    mueven, aceptan ni producen nada), ninguna unidad les dispara y los enemigos los rodean si son
    sólidos (`Pathfinder.costGround`); se pueden desmontar, y lo que se construye en su lugar es
    nuestro. Los pocos edificios nuestros que trae algún mapa (Duos, cintas y un taladro en The
    Craters) también están.
  - Cada sector trae sus reglas: sus grupos de oleadas (`rules.spawns`), que salen por **todas** sus
    apariciones, el tiempo entre oleadas, el retraso de la primera y los materiales iniciales.
  - Se **captura** al llegar a su oleada final (10, 15, 20 y 20) sin enemigos vivos, como
    `Logic.checkGameState()`; entonces paran las oleadas y el HUD dice «Sector capturado».
  - Un sector se abre al capturar el anterior y tener investigado lo que pide `SerpuloTechTree`
    (Frozen Forest: cruce y enrutador; The Craters: reparador y generador de combustión; Biomass
    Facility: nodo de energía, generador de vapor, Scatter y prensa de grafito). La lista de sectores
    dice qué falta.
  - **La investigación es común** a todos los sectores y se guarda aparte, en `mindustry-dsi.cam`.
    En el árbol, los bloques que piden un sector (taladro neumático y fundidora de silicio: Frozen
    Forest; cinta de titanio, mezcladora de pirotita, generador de vapor y Hail: The Craters;
    contenedor: Biomass Facility) muestran «> Capturar …» hasta capturarlo. En la partida libre no se
    piden sectores.
  - Cada sector se guarda en su archivo (`mindustry-dsi-s1.sav`…): al volver a elegirlo, sigue donde
    estaba. Si cae el núcleo, A lo reinicia sin perder lo investigado.
  - **El planeta en la pantalla de arriba**, a pantalla completa, como el `PlanetDialog` del original,
    con la lista abajo:
    - Serpulo como esfera de hexágonos con los colores de `SerpuloPlanetGenerator`: el mismo ruido
      Simplex de Arc, la tabla de biomas por altura y temperatura, la arena oscura, el agua, la nieve y
      el hielo de los polos, el musgo y las esporas, y el `mapColor` de cada suelo.
    - El relieve de la malla (`HexMesh`: la altura de cada esquina, intensidad 0.2).
    - La luz del sol, que da una vuelta cada 24 minutos (`rotateTime`), como `planet.vert`: luz difusa,
      el brillo del agua y del hielo (`albedo`) y, en el lado de noche, las luces de las bases.
    - Las bases enemigas: sus zonas de metal (`metal-floor` y `dark-panel-6` alrededor de la megabase) y
      sus luces rojas, de los `attackSectors` de `planets/serpulo.json`, `SectorPresets` y
      `SectorSubmissions`. Al capturar un sector, se encienden alrededor las luces del equipo.
    - Las dos capas de nubes de `HexSkyMesh`, cada una a su velocidad, el halo de la atmósfera y las
      estrellas.
    - Lo de `renderSectors`, con la rejilla de los 272 sectores (`PlanetGrid` de tamaño 3, con los
      números de `planets/serpulo.json`), que se ve alrededor del sector elegido:
      - en sombra, los sectores que no se pueden elegir;
      - un anillo para el sector elegido, que pulsa, y otro para los capturados, los que se pueden
        jugar (parpadea), los bloqueados y las bases enemigas vecinas;
      - encima, los iconos de los sectores (`sprites/ui/sectors`) o un candado, y el nombre del elegido.
    - Zoom con X/Y: de lejos se ven las nubes y se esconden los anillos y los iconos, como en el
      original. El planeta gira hasta poner en el centro el sector elegido, y L/R lo giran a mano.
    - `tools/convert_planet.py` lo genera a partir del código del original, con una paleta propia de
      256 colores. La DS lo dibuja por software, porque no hay sitio para mallas 3D ni sombreadores.
      Para que vaya fluido, solo recorre las filas y columnas que ocupa la esfera (el fondo de
      estrellas se copia tal cual). La geometría se calcula para media esfera y se refleja en la otra
      mitad. Los bordes del sector elegido solo se buscan cerca de él. El giro va a la misma velocidad
      aunque un frame tarde más en dibujarse.
- **Opciones** (se guardan en `mindustry-dsi.cfg` en la tarjeta): volumen de los efectos y de la música, autoguardado,
  jugar con el juego en la pantalla táctil (activado de serie; también con un botón del HUD), mostrar los FPS y la
  velocidad del cursor. Se abren desde el inicio o la pausa.
- **Pantalla superior**: el juego, con scroll suave, y abajo una franja con los materiales que tiene el
  núcleo (los que caben).
- **Información** de un bloque (`ContentInfoDialog` del original, `source/nds/infoview.c`), con el botón «i»
  del HUD (o el de encima del mapa con el juego en la táctil): en la pantalla táctil, su icono y nombre,
  **Objetivo** (la descripción), **General** (vida, tamaño, tiempo de construcción y coste con los iconos de
  los materiales), objetos, líquidos y energía que guarda o usa, y **Función**: velocidad y minerales de los
  taladros, entrada, salida y tiempo de las fábricas, y en las torretas alcance, imprecisión, cadencia,
  si apuntan al aire o a tierra, refrigerante y cada munición con su daño, daño en área, multiplicador…
  Se desplaza arrastrando o con la cruceta; mientras está abierta el juego espera.
- **Descripciones** (las `*.description` del original en español, sin tildes porque la fuente solo tiene
  ASCII; `tools/convert_descriptions.py`): salen en la **información** del bloque (el botón «i» o tocar el
  recuadro del bloque elegido), no solas al elegir un bloque ni un nodo de la rama de tecnología (tapaban
  el mapa, y el original solo las muestra en su ventana de información).
- **Juego en la pantalla táctil** (de serie; se cambia con el botón del HUD o la opción): el juego baja a la pantalla táctil y el HUD
  sube. El lápiz **solo mueve la nave**: va adonde se toca o se arrastra, y mina el mineral que haya ahí.
  La cruceta mueve el cursor de construcción y A/B ponen o quitan bloques, como siempre. Encima del
  mapa, arriba a la izquierda, hay tres botones: menú (pausa), pausar/continuar y devolver el juego a la
  pantalla de arriba.
- **Pantalla inferior (táctil)**, ordenada como el HUD del original en el móvil (`HudFragment` y
  `PlacementFragment`), sobre fondo negro con los marcos del juego:
  - **Botones arriba a la izquierda** con los iconos del original: menú (abre la pausa), pausa/continuar
    (detiene la partida sin abrir el menú), la **rama de tecnología**, el de pasar el juego a la pantalla
    táctil, deshacer el último plan, cancelar todos los planes e **información** del bloque elegido.
  - **Recuadro de oleada** debajo, como el del original: a la izquierda el **icono de tu nave** entre
    dos **barras laterales de vida** en `Pal.health` (las `SideBar` de `HudFragment`, que se vacían de
    arriba abajo), y al lado «Oleada N», el tiempo hasta la próxima (o «En pausa»), los enemigos
    que quedan y la vida del núcleo, con el botón ▶ para llamar la siguiente oleada ya.
  - **Minimapa** de todo el mapa (un píxel por cada 2x2 casillas; si hay un edificio, su color), con
    las unidades y el recuadro de lo que se ve arriba. Tocarlo o arrastrar sobre él lleva el cursor y
    la cámara ahí.
  - **Panel de bloques** (derecha), como el menú de construcción del original: arriba el bloque elegido
    (icono, nombre, costo con los iconos de los materiales, en rojo si el núcleo no tiene bastante, y
    la rotación o «Bloqueado», con el **botón de rotar** abajo a la derecha, bajo los materiales, si el
    bloque se puede rotar; los costos de 10000 o más se escriben «16k»); debajo los bloques de la categoría en filas de 4 (los bloqueados,
    oscuros) y, a su derecha, las 9 categorías del original en dos columnas (líquidos y unidades
    aún vacías).
  - Debajo del panel, lo que hay bajo el cursor (contenido, vida, energía), los mensajes y la nave (o lo
    que lleva, o los FPS).
- **Rama de tecnología** (`SerpuloTechTree` del original, con los bloques de este port), dibujada como el
  `ResearchDialog` del original en la pantalla inferior:
  - Fondo negro y un árbol de nodos con el núcleo en el medio: la mitad de sus ramas hacia arriba y el
    resto hacia abajo, colocadas con el mismo algoritmo (`BranchTreeLayout`). Las líneas van en ángulo
    recto, amarillas entre bloques investigados y grises si no.
  - El árbol entero ocupa unas 125x84 casillas, más que el fondo más grande de la DS (64x64, que se
    repite al pasar el borde), así que solo se dibujan las 64x64 alrededor de la vista y se vuelven a
    dibujar al llegar a su borde: con todo investigado, las ramas de los extremos ya no se montan
    sobre las del otro lado.
  - Los nodos y cuadros usan las texturas de botón del original (`button`, `button-over`, `button-red`,
    `button-down`) a media escala, como el resto de sprites. El borde es amarillo si ya está
    investigado, gris si se puede pagar algo y rojo si el núcleo no tiene nada de lo que falta; el
    elegido, blanco. Los bloques sin investigar salen en gris, y solo se ven los hijos de lo ya
    investigado.
  - Se arrastra con el lápiz para moverlo. Al tocar un nodo aparece a su derecha el cuadro con el
    nombre, el porcentaje pagado, lo que falta de cada material (en rojo si no hay) y el botón
    **✓ Investigar**; si el cuadro no cabe, la vista se desplaza, como en el original.
  - Arriba a la izquierda, **Recursos totales** (`ItemsDisplay`): cantidad, icono y nombre de cada
    material; se pliega tocando el título. Abajo, el botón **← Atrás**. Los iconos salen de la fuente
    de iconos del juego (`icon.ttf`).
  - Se paga **por partes**, como en el original: cada vez se usa lo que haya y el resto queda
    pendiente. El costo es el del original (`Block.researchRequirements()`).
  - **Los materiales también son nodos** (`nodeProduce` del original): cobre → plomo, y arena → carbón →
    grafito → silicio. Se desbloquean solos al llegar al núcleo por primera vez; hasta entonces se ven con
    un candado, «???» y el requisito «> Producir …». El generador de combustión pide antes «Investigar
    Carbón», como en el original.
  - Al empezar solo están la cinta, el taladro y la Duo. Mientras está abierta, el juego espera.
  - Falta el botón «Base de datos del núcleo» (no hay base de datos todavía) y el zoom.

## Controles

| Botón | Acción |
|---|---|
| Tocar una categoría del panel | Ver sus bloques (se recuerda el último elegido en cada una) |
| Tocar un bloque del panel | Elegirlo; el botón de la flecha circular rota |
| Tocar o arrastrar en el minimapa | Llevar el cursor (y la cámara) ahí |
| Tocar los botones de arriba a la izquierda | Menú de pausa, pausar/continuar la partida, rama de tecnología |
| Tocar ▶ en el recuadro de oleada | Llamar la siguiente oleada ya |
| Tocar el botón del árbol | Abrir el árbol: arrástralo, toca un nodo para ver qué pide y «Investigar» para pagarlo; la cruceta y A también sirven; B o «Atrás» vuelve |
| Cruceta | Mover el cursor (tu nave lo sigue y mina el mineral que haya debajo; con el juego en la pantalla táctil, la nave va adonde la manda el lápiz) |
| A | Poner un plan del bloque elegido; tu nave lo construye al llegar (el taladro 2x2 se coloca desde la esquina superior izquierda) |
| Mantener A + cruceta | Tender cintas siguiendo el cursor |
| B (o mantener B + cruceta) | Quitar planes, o marcar bloques y obras para desmontar (devuelve el 50 %) |
| L / R, o el botón de rotar | Rotar: una flecha sobre el cursor muestra hacia dónde apuntará el bloque, y el bloque se ve bajo el cursor como un plan (en rojo si no se puede poner ahí) |
| Botón de deshacer (flecha hacia atrás) | Quitar de la cola el último plan puesto (o el último desmontaje marcado) que aún no se haya hecho |
| Botón de cancelar (X) | Quitar todos los planes de la cola (las obras empezadas se quedan) |
| Botón de información (i) | Ver la información del bloque elegido: arrastra o usa arriba/abajo (L/R por páginas); B o «Atrás» vuelve |
| X / Y | Bloque siguiente / anterior (pasa de una categoría a otra) |
| SELECT | Cambiar el item del clasificador |
| A sobre un clasificador o descargador | Configurarlo con el filtro elegido |
| A sobre una puerta | Abrirla o cerrarla |
| A sobre un impulsor de masa (con el impulsor elegido) | Elegirlo; A sobre otro los enlaza (sobre el mismo enlace, lo quita) |
| A sobre una fábrica de unidades | Cambiar la unidad que fabrica (el panel muestra cuál y cuánto le falta) |
| A sobre un interruptor | Encenderlo o apagarlo |
| A sobre un procesador o un mensaje | Abrir el editor (tocar o cruceta + A; X nueva, Y borrar, L/R mover; en el teclado Y borra, X mayúsculas, START acepta; B vuelve) |
| A (tras perder) | Nueva partida en otro mapa (en la campaña, reintentar el sector) |
| Campaña (menú de inicio) | Cruceta + A, o tocar un sector: jugarlo o seguirlo; L/R giran el planeta; X/Y acercan y alejan; B vuelve |
| START | Pausa: rama de tecnología, llamar la oleada ahora, guardar, cargar, opciones, salir al menú |
| Menús | Cruceta + A, o tocar; B vuelve. En las opciones, izquierda/derecha cambia el valor |
| Botón del mapa (HUD) | Pasar el juego a la pantalla táctil, o devolverlo arriba |
| Tocar el mapa (juego en la pantalla táctil) | Mover la nave ahí (y minar el mineral que haya); arrastrar la sigue llevando |
| Botones sobre el mapa (juego en la pantalla táctil) | Menú, pausar/continuar, rotar, deshacer, cancelar los planes, devolver el juego arriba |

## Compilar

Necesitas [devkitPro](https://devkitpro.org/wiki/Getting_Started) con el grupo `nds-dev`:

```bash
dkp-pacman -S nds-dev
make -C dsi
```

Esto genera `dsi/mindustry-dsi.nds`. Debería funcionar en DSi (con un cargador como TWiLight Menu++),
en DS con flashcart y en emuladores modernos como melonDS, aunque todavía no se ha probado en hardware ni en emulador.
DeSmuME 0.9.11 (2016) no ejecuta la libnds actual: se queda en blanco incluso con el "Hello World" oficial.

Pruebas del núcleo en PC (solo hace falta gcc):

```bash
make -C dsi/tests
```

## Estructura

```
dsi/
  Makefile              compilación para DS (plantilla arm9 de devkitPro)
  source/core/          lógica del juego en C puro, sin dependencias de la DS
    content.[ch]        items, bloques, balas, oleadas   <- content/Items.java, Blocks.java, Waves.java
    world.[ch]          mapa, construcción y simulación  <- core/World.java, Conveyor, Router, Drill, CoreBlock
    combat.[ch]         oleadas, unidades, balas, torretas <- Pathfinder, GroundAI, SuicideAI, FlyingAI,
                                                            MinerAI, BuilderAI, RepairAI, UnitTypes,
                                                            MinerComp, Damage, Predict, ItemTurret
    save.[ch]           guardar y cargar la partida      <- io/SaveIO.java
    sector.[ch]         campaña: sectores, captura, investigación común <- SectorPresets, SerpuloTechTree
    sector_maps.c       GENERADO: los mapas y reglas de los sectores
    techtree.[ch]       posición de cada nodo del árbol  <- ResearchDialog.treeLayout, BranchTreeLayout
    logic.[ch]          procesadores (mlog), memoria, mensajes y pantallas <- LExecutor, LogicBlock, LogicDisplay
    trig.[ch]           seno/coseno/atan2 con enteros (la DSi no tiene FPU)
  source/nds/           capa específica de la DS
    gfx.[ch]            organización de los tiles en VRAM, animaciones y qué sprite va en cada casilla
    sprites.[ch]        GENERADO: paleta y píxeles de los sprites originales convertidos
    font.[ch]           GENERADO: la tipografía del juego en celdas de 8x8
    descriptions.[ch]   GENERADO: las descripciones del original (bloques, materiales, líquidos)
    techview.[ch]       pantalla de la rama de tecnología: líneas, nodos, cuadro de información
    infoview.[ch]       la información de un bloque (sus estadísticas) <- ContentInfoDialog, Stats
    logicview.[ch]      editor táctil de procesadores y mensajes <- LogicDialog, MessageBlock
    planetview.[ch]     el planeta Serpulo de la pantalla de sectores <- PlanetDialog, PlanetRenderer
    planet_data.c       GENERADO: paleta, colores, relieve, luces, sectores, iconos y textura del planeta
    loadview.[ch]       la pantalla de carga del inicio <- LoadRenderer
    loadview_mesh.inc   GENERADO: el planeta en alambre de la pantalla de carga
    fx.[ch]             explosiones, chispas, destellos, escombros y sonidos a partir de los eventos del mundo
    music.[ch]          la música: la lee de la NitroFS, la decodifica (IMA ADPCM) y la pasa a maxmod
    hud.h               posiciones del HUD de la pantalla inferior (las comparte la vista previa)
    main.c              vídeo de las dos pantallas, entrada, cámara, minimapa, panel y rama de tecnología
  tools/
    convert_sprites.py  convierte core/assets-raw/sprites a sprites.c
    convert_sounds.sh   convierte core/assets/sounds a WAV mono de 22 kHz en audio/ (con ffmpeg)
    convert_font.py     convierte core/assets/fonts/font.woff a la fuente de 8x8 de font.c
    convert_descriptions.py  saca las descripciones de bundle_es.properties a descriptions.c
    convert_music.py    convierte la música (core/assets/music) a IMA ADPCM en nitrofiles/music
    compose_preview.py  junta las dos pantallas de la vista previa en docs/preview_screens.png
    make_icon.py        hace icon.bmp (el icono del menú de la DS, 32x32 en 16 colores) de icon_source.png
    convert_maps.py     reduce los mapas de sector (core/assets/maps/serpulo/*.msav) a sector_maps.c
    msav.py             lee el formato .msav del original (regiones, suelos, bloques, edificios)
    convert_planet.py   genera el planeta (PlanetGrid, Simplex de Arc, SerpuloPlanetGenerator)
    make_load_mesh.py   genera el planeta en alambre de la pantalla de carga (PlanetGrid de tamaño 2)
  audio/                sonidos convertidos; mmutil los empaqueta en el soundbank al compilar
  nitrofiles/music/     la música convertida, en la NitroFS de la ROM
  tests/                pruebas y vista previa que se compilan en PC
```

La lógica (`source/core`) no incluye `nds.h`, así que se prueba en PC y se puede reutilizar en otras plataformas.

## Sprites

Los gráficos salen de los sprites originales en `core/assets-raw/sprites`. `tools/convert_sprites.py`:

1. Combina las capas igual que el juego: taladro = base + rotor girado + tapa + `drill-item-2/3` en un
   color marcador; núcleo = `core-shard` + `core-shard-team` con el color del equipo
   (`ffd37f`); suelo + mena.
2. Reduce de 32 a 16 píxeles por casilla. El arte de Mindustry está dibujado a escala 2x,
   así que casi no se pierde detalle.
3. Crea una paleta común de 256 colores (el original tiene 570 distintos en estos sprites) y la
   escribe en `source/nds/sprites.c` como tiles de 8x8 a 8 bits.

`sprites.c` se incluye en el repositorio para compilar sin Python. Para regenerarlo (necesita Pillow):

```bash
python3 dsi/tools/convert_sprites.py
```

Las animaciones (cintas y rotor del taladro) se hacen cambiando los tiles en VRAM, así que no
cuestan nada por cada bloque en pantalla.

Para que todo quepa, la pantalla superior usa dos juegos de tiles (bloques, hasta 1024; suelo, escombros
y franja de materiales, hasta 512) y la inferior el suyo para la interfaz. Las **paletas extendidas** de la
DS hacen el resto sin tiles extra: el color marcador del taladro se convierte en el del mineral que extrae
(una paleta por item), y cada icono del panel tiene una sola copia que se ve normal, oscura (bloqueado) o
iluminada (elegido) según su paleta.

## Diferencias con el original (por las limitaciones de la DSi)

- **Rendimiento**: como el `Pathfinder` del original (que va en su propio hilo), el campo de rutas de
  los enemigos se rehace por partes, un poco en cada tick, cuando se construye o se destruye algo; las
  unidades siguen el anterior mientras tanto (antes se rehacía entero de golpe y el juego se paraba
  unos frames cada vez que se construía en un mapa de 256x256). Las unidades sin objetivo lo buscan
  cada 20 ticks como `AIController.retarget`, no en cada tick. El suelo de la vista solo se redibuja
  cuando la cámara cambia de casilla, cambia un bloque o cambia la luz; la luz se calcula 15 veces
  por segundo y el minimapa se refresca entero cada segundo (las unidades y la vista son sprites: van al día).
  Al construir o destruir algo, la lista de edificios se arregla solo en esas casillas (antes se volvía
  a leer el mapa entero, 1,5 MB). Las redes de energía se rehacen recorriendo solo los edificios, y una
  tabla dice qué bloques usan energía. La oscuridad de las rocas solo se recalcula cuando cambia el
  terreno. Los campos de rutas de unidades con patas, navales o propias también se hacen por partes la
  primera vez: mientras tanto los enemigos siguen el campo de tierra y las propias esperan. El
  autoguardado de cada oleada comprime de palabra en palabra y escribe en bloques de 8 KB.
- **Bases enormes**: las torretas que esperan enemigos miran una lista de los enemigos hecha una vez
  por tick (antes cada torreta recorría todas las unidades en cada tick). Las redes de energía ya no
  se acaban en 255: caben 4095, porque en una base grande cada máquina suelta es una red, y pasado ese
  número las máquinas se quedaban sin energía (y las prensas de grafito, paradas). Valen hasta 1024
  baterías, 64 proyectores de fuerza y 256 diodos. Caben 512 puentes, 256 contenedores/cámaras y 1000
  planes de construcción (antes 64, 32 y 250); al llegar al límite el juego dice «Limite alcanzado».
  Las partidas de antes (versiones 11 y 12) se pasan solas al cargar.
- **Sin cortes al construir**: como el campo de rutas, las redes de energía se rehacen por partes
  (5000 casillas por tick) cuando se pone o quita un bloque de energía; mientras tanto siguen las
  redes de antes (en una base de 7800 edificios, rehacerlas de golpe costaba lo que cuatro ticks
  normales). Los nodos solo miran el borde de cada anillo de su alcance. Con muchos planes, la nave
  elige el siguiente de una pasada (antes los movía de uno en uno, cientos de veces por tick).
- **Autoguardado en segundo plano**: se copia el mundo y se comprime y escribe 128 KB por frame, así
  que el juego no se para en cada oleada; la suma de control va por palabras. Guardar a mano, cargar o
  salir terminan antes el autoguardado pendiente, y el archivo viejo no se toca hasta el final.
- **Código caliente en la ITCM**: el bucle de edificios, el paso de objetos, las torretas y la búsqueda
  del campo de rutas van en la ITCM de la DS (32 KB sin esperas) en vez de la RAM principal, donde un
  bucle de 14 KB no cabía en la caché de instrucciones de 8 KB (`MDSI_HOT` en `world.h`). Las torretas
  sin munición o cargadas y sin objetivo salen al momento; el campo de rutas guarda el núcleo como
  intransitable al calcular costes (sin leer las casillas en la búsqueda) y copia el resultado por
  partes; los planes fuera de la pantalla no se recorren al dibujar.
- **Máquinas cada dos ticks en bases grandes**: desde 1500 edificios, taladros, fábricas (prensas,
  fundidoras, hornos y demás) y reparadores trabajan cada dos ticks, dos ticks de golpe, en damero (la
  mitad cada tick). Producen lo mismo (hay una prueba que lo compara) y siguen pidiendo su energía
  cada tick, así que las redes ven la misma demanda. Las cintas, torretas, unidades y balas siguen tick
  a tick. Como en el original (`dumpTime`), taladros y fábricas sacan su producto cada 5 ticks (antes
  lo intentaban en cada tick aunque estuvieran atascados). En una base de prueba de 7800 edificios
  produciendo, cada tick cuesta un 18 % menos.
- **Torretas en reposo casi gratis**: una torreta cargada y sin blanco busca enemigos cada 20 ticks
  (como `targetInterval` del original) y, mientras, no hace nada más; una vacía ni mira la munición.
  Los muros, nodos y paneles ya no se consultan como posibles torretas ni como posibles receptores de
  objetos en cada tick (una tabla lo dice de una vez). Las baterías llenas o vacías y el reparto de
  líquidos evitan divisiones de 64 bits, que en el ARM9 son una llamada lenta. En la base de prueba de
  7800 edificios, cada tick cuesta otro 13 % menos.
- **Si el juego se traba** (10 segundos sin un frame en partida) o se cuelga, la pantalla dice qué
  estaba haciendo (dibujo, combate, energía, autoguardado...) y la versión: con una foto se puede
  saber dónde arreglarlo. Lo mismo si se queda sin memoria o se cierra solo (en vez de volver al menú
  de la consola sin decir nada). Cada aviso se apunta también en `mindustry-dsi-error.txt` en la
  tarjeta. Y si la consola se reinicia en mitad de una partida sin aviso, al volver a abrir el juego
  el inicio dice «La partida se corto (oleada N)» (lo sabe por `mindustry-dsi.run`, que existe
  mientras se juega).

- **Iluminación**: como en el original, los sectores (menos Ground Zero, que no la tiene) siguen el
  día del planeta: 24 minutos, empezando por la mañana, y de noche quedan a un 20 % de luz. Dan luz el
  núcleo, las unidades, los generadores y fundidoras mientras trabajan, los proyectores y la roca
  caliente o de magma. La luz va por casilla y en 4 niveles (paletas oscurecidas), sin color.
- **Paredes de roca**: como en el original (`World.getWallDarkness`), la oscuridad va por la distancia
  en cruz (4 vecinos) al suelo libre: la primera fila y las esquinas de los escalones se ven con toda
  su luz, y cada casilla más adentro deja (d + 0,5) / 4 de oscuridad. El dibujo de pared sigue hasta 4
  casillas dentro de la roca y se funde en negro
  con un degradado suave por pixel (la oscuridad de cada casilla, mezclada entre las esquinas, con
  tramado), como la oscuridad difuminada de las paredes del original. Esas rocas se dibujan al vuelo en
  los huecos de VRAM de los bloques; si se acaban, se ven oscurecidas por casilla.
- **Sombras**: las unidades voladoras (como la nave) proyectan su sombra abajo a la izquierda
  (`UnitType.drawShadow`), como sprites semitransparentes que dejan un 75 % de luz (el original, 78 %).
  Como la DS tiene una sola mezcla de transparencia, los escombros pasan a ser opacos.
- **Sombra de los bloques en el suelo** (`BlockRenderer.drawShadows`): las paredes y los edificios
  oscurecen el suelo de al lado, negro al 71 % que se difumina en media casilla, lo que da la sensación
  de profundidad del original. En la DS se hace en los cuartos de casilla de suelo compuestos al vuelo
  (la misma caché que los bordes entre suelos); si se llena, esos cuartos se ven sin sombra.
- **Rocas sueltas** (`boulder`, `snow-boulder`, `sand-boulder`, `basalt-boulder`): el original las
  reparte al cargar el mapa con sus filtros (`genfilters`, un 1,5 % de las casillas libres de cada
  suelo) al azar en cada partida; aquí se reparten una vez en `convert_maps.py`, con una semilla por
  mapa, así que salen siempre en el mismo sitio. Se dibujan como sprites a la mitad de tamaño, el tipo
  según el suelo, y construir encima las quita. Ocultan la sombra de las naves que pasan sobre ellas.
- **Minerales**: llevan la sombra que el original les añade al cargar (`OreBlock.createIcons`) y se
  dibujan sobre el suelo del mapa (nieve, hielo, musgo...) como en el original: sobre piedra y arena
  van ya pintados en el suelo; sobre los demás se componen al vuelo en la misma caché que los bordes.
- **Bordes entre suelos** (`Floor.drawEdges`): el suelo de mayor prioridad se mete en el vecino con el
  borde irregular de `edge-stencil.png` (reducido a 16 px por casilla); solo se mezclan suelos de la
  misma capa (agua con agua, tierra con tierra). Los cuartos de casilla con borde se crean al vuelo
  en una caché de 144 tiles de VRAM; si se llena, el resto se ve sin borde.

La DSi tiene un ARM9 a 133 MHz, 16 MB de RAM y no tiene FPU ni máquina virtual de Java, así que:

- Todo es aritmética entera, sin `float`.
- El mundo es una estructura fija de unos 1,6 MB (256x256 casillas), que se reserva al arrancar junto a
  las tablas de rutas y energía: **hace falta una DSi** (o un emulador en modo DSi); en una DS, con
  4 MB, no cabe y el juego lo avisa al arrancar.
- La simulación recorre una lista de los edificios en vez de todas las casillas, así que un mapa grande
  no cuesta más por tick; las rutas de los enemigos se recalculan como mucho cada medio segundo.
- El guardado copia esa estructura (comprimida con RLE, con cabecera y suma de comprobación), en vez
  del formato por bloques de `SaveIO`; sirve solo para la misma versión del juego, no para mapas del
  original. Las partidas del mundo de 64x64 (antes de la versión 11 del guardado) ya no se cargan.
- Cada casilla de cinta lleva un solo item, no una cola de hasta 4.
- La nave alpha no tiene el autoguiado (`homingPower`) de sus balas.
- Alpha, beta y gamma comparten un hueco de la memoria de sprites (está llena): solo se dibuja la nave
  del jugador, que es la única de esos tipos.
- Las unidades no tienen animación de piernas; las de patas (atrax, spiroct) usan otro campo de rutas
  en vez de patas de verdad. No se ve la unidad dentro de la fábrica, solo el porcentaje en el panel.
- No hay unidades navales; de `Waves.java` faltan los grupos de esas unidades y los efectos de
  estado (`overdrive`, `boss`).
- Las unidades de 128 px se dibujan como 4 sprites de 64x64 que giran juntos, guardados en una caché
  de 6 huecos: si hay más de 6 tipos grandes distintos en pantalla a la vez, el resto no se dibuja.
- Nivel 4: el scepter no dispara relámpagos durante el vuelo de la bala (`intervalBullet`) ni
  escalona sus disparos; la vela no se eleva sobre los bloques ni frena al disparar, y no tiene el
  rayo de reparación; las patas del arkyid no hacen daño al pisar; el quad no carga bloques
  (`payload`). El exponencial no da unidades navales (sei, aegires).
- Nivel 5: el eclipse y el oct miden más de 128 px a media resolución, así que se dibujan más
  pequeños (al 75 % y al 62 %). El corvus recarga en 255 ticks en vez de 350 (el contador es de 8
  bits); el toxopid no hace daño al pisar ni aplica `sapped`; el oct no carga bloques ni construye.
  El tetrativo no da unidades navales (omura, navanax).
- Naval: solo están la risso y la retusa; los reconstructores no las mejoran (minke, oxynoe…). La
  retusa no tiene el rayo de reparación (`RepairBeamWeapon`) y sus minas van a velocidad constante
  (en el original aceleran) y salen a la vez en vez de una cada 7 ticks. No hay estela en el agua.
  La fábrica naval se investiga sin completar Ruinous Shores, que este port no tiene.
- El láser del quasar y el relámpago del pulsar solo dañan enemigos (no curan edificios), y las
  unidades no tienen órdenes: siempre hacen lo de su IA por defecto.
- El cruce guarda un item por dirección (el original, hasta 6) y tarda lo mismo que una casilla de cinta.
- El taladro no tiene calentamiento (`warmup`): trabaja a velocidad completa desde el principio.
- Los nodos de energía se enlazan solos con lo que tienen al alcance (no se eligen los enlaces a mano)
  y no se dibujan los láseres; el panel de la pantalla inferior muestra la energía (E%)
  del bloque bajo el cursor.
- Puentes: como mucho 64 en el mapa, y el buffer guarda 14 items en total (en el original, 14 en tránsito
  más 10 esperando).
- Los líquidos van en unidades de 1/32 y no se mezclan en el mismo depósito (como en el original, se
  rechaza otro líquido mientras quede uno). No hay charcos ni fuego al derramarse.
- Las balas incendiarias (pirotita) no prenden fuego, y no hay efectos de estado (tampoco el
  `melting` del Meltdown).
- El logo del título usa la misma memoria de sprites que las explosiones. Los sprites de la pantalla
  de arriba usan los bancos A y B (256 KB) y el fondo el banco D; aun así no cabe todo de una vez.
- El planeta se dibuja por software desde una textura de 512x128, así que de cerca se ven los píxeles.
  El relieve solo cambia la luz de cada hexágono, no la silueta. Las nubes son una capa plana por
  encima, no una malla. La luz se calcula una vez por hexágono. Los anillos y la rejilla se dibujan
  en píxeles. No hay arcos de lanzamiento ni ataques a sectores. Las luces del equipo solo salen en
  los cuatro sectores del port, y los 59 sectores con base enemiga no se pueden jugar. Mientras está
  abierto, la pantalla de arriba no muestra el mundo, y el planeta ocupa la memoria de algunos
  bloques y de una paleta de los taladros, que se reponen al salir.
- Cargas: solo unidades (no bloques), sin la configuración de unidad del enrutador (`sorted`), y la
  unidad pierde la vida que le faltaba al bajar de la cinta. Las cintas no muestran los bordes de
  los lados sin entrada. Si se quita una cinta con una unidad encima, la unidad se pierde.
- Lanzamientos: el destino es el mismo para todas las lanzaderas del sector; no hay animación del
  cohete subiendo ni bajando (solo desaparece de la lanzadera). La plataforma de aterrizaje guarda
  2000 de agua (en el original, 3000). Se investigan sin completar Extraction Outpost ni Planetary
  Terminal, que este port no tiene.
- Campaña: solo los cuatro primeros sectores, sin producción en segundo plano de los sectores capturados ni ataques a ellos. Se
  pierden los bloques del mapa (los edificios enemigos y las ruinas). Los objetivos del árbol que no son de
  sector (`Produce`, `Research`) sí están. En la partida libre, la investigación sigue siendo de la
  partida. La cinta, el taladro y la Duo empiezan investigados.
- «Continuar» en el menú de inicio, al encender, sigue la partida libre; los sectores se siguen desde
  la lista de la campaña.
- Los sonidos son mono a 22 kHz para que quepan en la memoria (unos 560 KB en total). La música es mono a
  16 kHz y comprimida (IMA ADPCM), así que suena algo peor que la original; no hay la de los jefes ni la del lanzamiento.
- Los efectos son solo explosión, chispa de impacto y escombros; no hay humo, fuego ni partículas
  de disparo.
- El taladro explosivo no se
  acelera con agua (en esta versión ningún taladro lo hace) y la cinta blindada no se anima, para no
  gastar ranuras fijas de la VRAM.
- Cinta de plastanio: la pila no gira al tomar una curva y no se ven las entradas que asoman a los
  bloques vecinos. Impulsor de masa: el cabezal se dibuja en 16 orientaciones (no gira suavemente),
  no retrocede al disparar, guarda en cola a 2 impulsores que esperan para dispararle (los demás
  esperan su turno) y, si el proyectil choca con una unidad, no hay explosión según su carga.
- Los sprites se ven a la mitad de resolución (16 px por casilla) y con una paleta de 256 colores.
- Lógica: los enlaces son automáticos (todos los bloques lógicos al alcance, el más cercano primero,
  con los nombres `message1`, `display1`, `switch1`…), no se eligen tocando. Hasta 24 procesadores
  por mapa con 64 instrucciones y 48 nombres (de 19 letras como mucho) cada uno, 16 mensajes y 32
  celdas (un banco ocupa 8). No hay instrucciones de unidades ni de mundo (`ubind`, `ucontrol`,
  `radar`, `lookup`…). Las pantallas se ven a 16 px por casilla en 256 colores, no se guardan
  (como en el original) y se dibujan hasta 16 a la vez; la pantalla de tile no se une con sus
  vecinas. El iluminador da luz blanca. El juego se para mientras el editor está abierto.

## Próximos pasos

1. Probar la ROM en hardware real (DSi con TWiLight Menu++) y en melonDS.
2. Probar en hardware las paletas extendidas de sprites (colores de equipo y parpadeo).
3. Más sectores de la campaña (Ruinous Shores, Windswept Islands, Stained Mountains…).
4. El resto de unidades navales (reconstructores).
5. Instrucciones de unidades para los procesadores.
6. La música de los jefes y del lanzamiento.

## Licencia y créditos

Mindustry DSi es una obra derivada de **Mindustry**, de Anuken y sus colaboradores:
https://github.com/Anuken/Mindustry. Se distribuye bajo la **GNU GPL v3.0**, como el original
(ver `LICENSE` en la raíz del repositorio).

Los sprites (`source/nds/sprites.c`) son el arte original de Mindustry (de Anuken y los artistas del
proyecto), convertido por `tools/convert_sprites.py`. Están en el mismo repositorio GPLv3 y se
redistribuyen bajo esa licencia.

La tipografía (`source/nds/font.c`) es la fuente principal de Mindustry (`core/assets/fonts/font.woff`),
rasterizada a 8x8 píxeles con suavizado y la sombra oscura del original por `tools/convert_font.py`. Se
usa en todo el texto de la pantalla inferior y en los números de la franja de materiales.

Los sonidos (`audio/`) son los efectos de sonido originales de Mindustry (`core/assets/sounds`),
convertidos por `tools/convert_sounds.sh`, y se redistribuyen igualmente bajo la GPLv3. La música
(`nitrofiles/music`) es la banda sonora original de Mindustry (`core/assets/music`), convertida por
`tools/convert_music.py`, bajo la misma licencia.
