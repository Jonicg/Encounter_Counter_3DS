# Encounter Counter

Contador de encuentros y gestor de cazas para **Pokémon Omega Ruby** en Nintendo 3DS (Luma3DS), en dos partes:

- **`Encounter_Plugin/`**: plugin `.3gx` con el contador en pantalla, las cazas y la detección de shinies.
- **`EncounterJCG_APP/`**: app homebrew (`.3dsx` / `.cia`) para consultar el historial de cazas.

La app lee dos archivos que guarda el plugin en la raíz de la SD: `cazas_pokemon.txt` (cazas activas) y `historial_cazas.txt` (cazas finalizadas).

> Proyecto de fans, gratuito y sin ánimo de lucro. No está afiliado a Nintendo, Creatures Inc. ni GAME FREAK inc. Diseñado y probado con Pokémon Omega Ruby.

## Compilar el plugin

Requisitos: devkitPro con devkitARM y libctru, la librería CTRPluginFramework (libctrpf) y 3gxtool, tal como explica el README del BlankTemplate.

1. Descarga [CTRPluginFramework-BlankTemplate (PabloMK7)](https://github.com/PabloMK7/CTRPluginFramework-BlankTemplate).
2. Copia `Encounter_Plugin/main.cpp` dentro de `Sources/` del BlankTemplate, sustituyendo el que trae.
3. No toques el Makefile. Ejecuta `make` y obtendrás un `.3gx`.
4. Cópialo a la SD según el sistema de plugins de Luma3DS (carpeta del juego, o `default.3gx`) y activa el cargador de plugins desde el menú Rosalina.

Controles del contador en el juego: L+Arriba +1, L+Abajo -1, L+Derecha +5, L+Izquierda mostrar/ocultar. El resto está en el menú del plugin (SELECT).

## Compilar la app

Requisitos: devkitPro con devkitARM, libctru, citro2d, citro3d y tex3ds. Para generar también el `.cia` hacen falta `bannertool` y `makerom` en el PATH.

1. Entra en `EncounterJCG_APP/`.
2. Ejecuta `make`. Se genera el `.3dsx` y después el `.cia`.
3. Si falla solo el paso del `.cia`, comprueba que están `bannertool`, `makerom`, `banner.png` (256x128), `icon.png` (48x48) y `audio.wav` (el sonido del banner, de 3 segundos como máximo).

Controles: Arriba/Abajo elegir, Izquierda/Derecha saltar de 7 en 7, L/R cambiar entre Historial y Activas, Y cambiar el orden, A cambiar de página del detalle, X borrar la ficha (solo en Historial, con confirmación), START salir.

Si al abrir la app la pantalla sale roja, no se pudieron cargar los gráficos.

## Música de la app (opcional)

Si hay un archivo `musica.wav` en la raíz de la SD (`sd:/musica.wav`), la app lo reproduce en bucle. Tiene que ser WAV PCM de 16 bits, mono o estéreo, de 8 MB como máximo. Si no existe, la app funciona igual, sin música.

La música no se incluye en el repositorio. 

## Iconos de Pokémon (opcional)

La app muestra el icono del Pokémon objetivo si existe `sdmc:/pokemon_iconos/NNNN.t3x`, donde NNNN es el número de Pokédex con 4 cifras (por ejemplo `0261.t3x`). Si falta, muestra "SIN IMAGEN".

Estos iconos **no se incluyen** en el repositorio. Para prepararlos (solo Windows):

1. Descarga los iconos shiny del proyecto [PokéSprite](https://github.com/msikma/pokesprite): una carpeta con PNG de nombre tipo `bulbasaur.png`.
2. Instala `tex3ds` y ponlo en el PATH (viene con devkitPro). Sin él, el script solo crea los PNG recortados.
3. Desde `EncounterJCG_APP/`, en PowerShell:
   ```
   powershell -ExecutionPolicy Bypass -File .\preparar_iconos.ps1 -Origen "C:\ruta\a\la\carpeta\shiny"
   ```
4. Copia la carpeta `iconos_listos\pokemon_iconos` a la raíz de la SD como `sd:/pokemon_iconos/`.

El script lee los nombres de `source/nombres.h`, recorta los bordes transparentes y avisa de los iconos que falten. El hueco para el icono mide 87x49 px; si uno es mayor, la app lo reduce.

## Créditos y licencias

Consulta `CREDITOS.txt`. El código de este proyecto se distribuye bajo **GPL-3.0** (ver `LICENSE`).
