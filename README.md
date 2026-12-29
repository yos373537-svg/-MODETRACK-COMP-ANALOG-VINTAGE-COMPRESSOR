# ModeTrack Comp 1.0
Professional Analog Compressor Emulation (VST3, C++ / JUCE 8.0.4)

## Compilar en Windows 64 bits
Necesitas: Visual Studio 2022 Community (carga "Desarrollo para el escritorio con C++"),
CMake 3.22 o superior y Git. La primera vez se descarga JUCE (requiere internet).

1. Descomprime el proyecto en una ruta corta, p. ej. `C:\dev\ModeTrackComp`.
2. Ejecuta `build_windows.bat`.
3. Resultado: `build\ModeTrackComp_artefacts\Release\VST3\ModeTrack Comp.vst3`

Sin Visual Studio: sube la carpeta (incluida `.github`) a un repositorio de GitHub, abre
Actions > Windows VST3 > Run workflow y descarga el artefacto.

## Instalar
Copia la carpeta `ModeTrack Comp.vst3` completa en `C:\Program Files\Common Files\VST3\`.

- **FL Studio:** Options > Manage plugins > Find installed plugins. Aparece en Effects;
  cargalo en un slot del Mixer.
- **Cubase:** Studio > VST Plug-in Manager > volver a escanear. Cargalo en un Insert (Dynamics).

## Controles
| Control | Funcion |
|---|---|
| Input / Output | -24 a +24 dB |
| Threshold | -50 a 0 dBFS |
| Ratio | 1:1 a 20:1 |
| Mix / Drive | Compresion paralela / saturacion |
| Model | VCA, FET, Optical, Tube (clic: siguiente; clic derecho: anterior) |
| Saturation / Mode | Activa saturacion / Compress o Limit (20:1) |
| Attack / Release | 0.1-100 ms / 20-2000 ms (cada modelo los escala segun su caracter) |
| Character | Armonicos pares (asimetria) |
| SC HPF | Filtro del detector; 20 Hz = desactivado |
| Auto gain / Peak guard | Compensacion aproximada / limite suave a -0.3 dBFS (pico de muestra, no true peak) |
| OS | Sobremuestreo Off, 2x, 4x (anade latencia, compensada por el DAW) |

Doble clic en una perilla la restablece. S / M / L o arrastra la esquina para cambiar el tamano.
Presets propios: Save / Load (`.mtpreset`).

## Los modelos
| Modelo | Comportamiento |
|---|---|
| VCA | Deteccion RMS, rodilla media, limpio |
| FET | Deteccion de pico, ataque muy rapido, saturacion mas fuerte |
| Optical | Rodilla amplia, ataque lento, liberacion en dos etapas |
| Tube | El ratio crece con el nivel, armonicos pares |

Son modelos inspirados en familias de compresores. No reproducen un equipo concreto ni se han
validado con mediciones de hardware.

## Estructura
- `Source/DSP/CompressorEngine.h`: motor, sin dependencias de JUCE.
- `Source/PluginProcessor.*`: parametros, sobremuestreo, bypass, estado, A/B.
- `Source/PluginEditor.*`: interfaz (lienzo de 900x660 escalado).
- `Source/Presets.h`: presets de fabrica.
- `Tests/`: pruebas (`-DMODETRACK_TESTS=ON`).

AU: en macOS el CMake ya anade el formato; falta compilarlo y validarlo alli.
JUCE tiene su propia licencia: revisala antes de vender el plugin.
