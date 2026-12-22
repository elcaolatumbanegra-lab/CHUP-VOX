# CHUP VOZ 1.0

Plugin de stutter vocal (JUCE 8, C++17). VST3 (Windows/macOS), AU (macOS) y app Standalone.

## Estado de las pruebas
| Qué | Estado |
|---|---|
| Compilación VST3 y Standalone en Linux | hecha |
| 852 comprobaciones automáticas (DSP, captura, sincronía, estado, WAV) | pasan |
| pluginval, nivel 10, sobre el VST3 de Linux | pasa |
| Compilación para Windows y macOS | **pendiente** |
| FL Studio, Cubase, Ableton, Logic, Reaper | **pendiente** |
| Instalador de Windows | script incluido, **sin ejecutar** |

## Compilar en Windows
Necesitas Visual Studio 2022 (carga "Desarrollo para escritorio con C++", que trae CMake) y Git.
Abre "x64 Native Tools Command Prompt", entra en la carpeta y ejecuta:

    cmake -S . -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

La primera vez se descarga JUCE. Copia la carpeta `build\ChupVoz_artefacts\Release\VST3\CHUP VOZ.vst3`
a `C:\Program Files\Common Files\VST3\` (pide permisos de administrador) y reescanea plugins en tu DAW.
Instalador opcional: abre `installer\CHUPVOZ.iss` con Inno Setup 6 y pulsa Compile.

## Sin instalar nada: compilar en GitHub
Sube el contenido de esta carpeta a un repositorio (incluida `.github`). En la pestaña **Actions**,
al terminar, descarga `CHUPVOZ-Windows` (instalador + VST3) o `CHUPVOZ-macOS`.

## macOS
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
Copia el `.vst3` a `~/Library/Audio/Plug-Ins/VST3` y el `.component` a `~/Library/Audio/Plug-Ins/Components`.
Para distribuirlo a otros hace falta firmar y notarizar con una cuenta de Apple Developer.

## Uso
1. Inserta CHUP VOZ en la pista de voz.
2. Pulsa **CAPTURE**, reproduce la pista y pulsa **STOP** (máximo 30 s).
3. Clic en una palabra, o arrastra sobre la onda. Los bordes blancos se ajustan con el ratón.
   Rueda = zoom, Shift+rueda = desplazar, doble clic = ver todo.
4. **PLAY WORD** suena el original; **PREVIEW**, el efecto.
5. **DRAG TO DAW**: arrastra para soltar el WAV en una pista; clic simple para "Guardar como".

**Tocarlo dentro de la canción:** envía una nota MIDI al plugin, o automatiza el parámetro `Trigger`
(de 0 a 1). La primera repetición cae en la siguiente línea de la cuadrícula elegida en el engranaje.
En FL Studio las notas se envían con un canal MIDI Out al puerto del plugin.

BPM: clic en el número para escribirlo; vacío = volver al del DAW.

## Cómo se comporta
- La detección de "palabras" separa por silencios; no reconoce lenguaje. Si la voz va ligada, selecciona a mano.
- Cada repetición es el inicio de la selección, recortado a la duración de RATE.
- Los cambios de REPEATS, RATE, FADE IN y efectos se aplican en el siguiente disparo, para evitar clics.
  PAN y OUTPUT cambian en directo. Un cambio de tempo también se aplica en el siguiente disparo.
- BACKVERB suena antes de la primera repetición. Con disparo cuantizado el plugin adelanta la subida
  para que la repetición caiga en la cuadrícula.
- WAV: estéreo, 24 bits, a la frecuencia del proyecto. Con BACKVERB, el archivo empieza con tiempos
  completos de entrada: la primera repetición queda en un tiempo exacto.
- Los WAV se guardan en `Documentos/CHUP VOZ`. No los borres si el proyecto del DAW los usa.
- La toma capturada se guarda dentro del proyecto del DAW.

## Antes de venderlo
- JUCE tiene licencia doble (AGPLv3 o comercial). Para vender sin publicar el código, revisa juce.com.
- Firma el instalador y prueba en cada DAW que anuncies.
- "Gil Audio" y los códigos `Gila`/`Chvz` están en `CMakeLists.txt`; cámbialos antes de publicar, no después.
