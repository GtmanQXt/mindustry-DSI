# Mindustry DSi — port para Nintendo DSi

Este proyecto es un port/reestructuración de **Mindustry** para la Nintendo DSi.

## Proyecto base

Usamos como base el proyecto original **Mindustry**, creado por Anuken y sus colaboradores:

- Repositorio original: https://github.com/Anuken/Mindustry
- Licencia: GNU General Public License v3.0 (ver `LICENSE`)

Todo el historial de commits original se conserva en este repositorio para mantener la autoría de cada contribución.

## Licencia

Al ser una obra derivada de un proyecto GPLv3, este port también se distribuye bajo la **GPLv3**.
Cualquier persona que reciba binarios de este port tiene derecho a obtener el código fuente correspondiente.
Los cambios respecto al original se indican en el historial de git a partir de la rama `dsi-port`.

## Objetivo

Mindustry está escrito en Java sobre Arc/libGDX. La DSi (ARM9 a 133 MHz, 16 MB de RAM, sin JVM)
no puede ejecutar ese código directamente, así que el plan es reescribir el núcleo en C/C++
con devkitARM + libnds, adaptando la lógica, el renderizado y los controles (dos pantallas y táctil).

## Dónde está el port

El código del port está en [`dsi/`](dsi/README.md): núcleo del juego en C, capa de DS con libnds, pruebas y cómo compilar.

## Nota sobre recursos

El código es GPLv3, pero revisa la licencia de los recursos (sprites, música, sonidos)
antes de redistribuirlos en el port.
