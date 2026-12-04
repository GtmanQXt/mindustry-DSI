# Mindustry DSi

Port de [Mindustry](https://github.com/Anuken/Mindustry) para **Nintendo DSi / DS**, reescrito en C
con devkitARM + libnds. Este directorio contiene el port; el resto del repositorio es el código Java
original, que usamos como base y referencia.

![Vista previa de la pantalla superior](docs/preview.png)

*Vista previa generada en PC con el mismo código del mundo y de gráficos que usa la ROM (`make -C tests preview`).*

## Estado: pre-alfa

Lo que ya funciona:

- Mapa de 64x64 casillas generado por semilla: piedra, arena, arena oscura, rocas, vetas de cobre y plomo.
- Núcleo (core shard) de 3x3 que recibe los recursos.
- Bloques: **cinta transportadora**, **taladro mecánico**, **enrutador** y **muro de cobre**, con los costos del original.
- Simulación a 60 ticks/s: los taladros extraen, las cintas mueven los items y el enrutador los reparte.
- Pantalla superior: mundo con scroll suave (dos fondos de tiles + sprites para los items).
- Pantalla inferior: recursos, menú de construcción táctil y ayuda.

## Controles

| Botón | Acción |
|---|---|
| Cruceta | Mover el cursor |
| A | Construir el bloque elegido |
| Mantener A + cruceta | Tender cintas siguiendo el cursor |
| B (o mantener B + cruceta) | Quitar bloques (devuelve el 50 %) |
| L / R | Rotar |
| X / Y | Cambiar de bloque |
| Pantalla táctil | Elegir bloque / rotar |
| START | Salir |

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
    content.[ch]        items, suelos, menas y bloques   <- content/Items.java, content/Blocks.java
    world.[ch]          mapa, construcción y simulación  <- core/World.java, Conveyor, Router, Drill, CoreBlock
  source/nds/           capa específica de la DS
    gfx.[ch]            gráficos generados por código (provisionales)
    main.c              vídeo, entrada, cámara, interfaz de la pantalla inferior
  tests/                pruebas y vista previa que se compilan en PC
```

La lógica (`source/core`) no incluye `nds.h`, así que se prueba en PC y se puede reutilizar en otras plataformas.

## Diferencias con el original (por las limitaciones de la DSi)

La DSi tiene un ARM9 a 133 MHz, 16 MB de RAM y no tiene FPU ni máquina virtual de Java, así que:

- Todo es aritmética entera, sin `float`.
- Sin memoria dinámica: el mundo es una estructura fija de unos 32 KB.
- Cada casilla de cinta lleva un solo item, no una cola de hasta 4.
- El taladro mecánico ocupa 1x1, no 2x2, y tarda 150 ticks por item (600 / 4 casillas).
- Los gráficos se generan por código; más adelante se convertirán los sprites originales con `grit`.

## Próximos pasos

1. Convertir los sprites originales de `core/assets-raw/sprites` con grit y meterlos en NitroFS.
2. Añadir más bloques: unión, clasificador, puente, horno de grafito y silicio.
3. Oleadas de enemigos, unidades y torretas (dúo).
4. Guardado en la SD / NitroFS.
5. Sonido con maxmod.

## Licencia y créditos

Mindustry DSi es una obra derivada de **Mindustry**, de Anuken y sus colaboradores:
https://github.com/Anuken/Mindustry. Se distribuye bajo la **GNU GPL v3.0**, como el original
(ver `LICENSE` en la raíz del repositorio).
