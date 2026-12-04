# GenerativeArena

**[English](#english) · [Português](#português)**

![GenerativeArena](docs/hero.png)

![showreel](docs/showreel.gif)

## English

Free FFGL **source** plugin for **Resolume Arena / Avenue 7+** (Windows and macOS) that generates live backgrounds in real time — no video loops to download or convert — and **reacts to the frequencies and dynamics of the audio**.

### Features

- **39 engines** in 7 groups: Organic (Mist, Aurora, Liquid, Nebula, Lava, Silk, Ocean), Geometric (Tunnel, Hex Grid, Rings, Polygons, Triangles, Starburst, Truchet), Light & Stage (Beams, Lasers, Strobe Bars, Scanner, Spotlights, Outlines), Patterns, Gradients, 3D (Synth Grid, Orbs, Cube Field, Warp Speed) and **Audio** (Spectrum Bars, Spectrum Ring, Spectrum Waves, Pulse Line, LED VU).
- **14 palettes + Custom** (3 colours of your choice).
- **Blend** two engines (Mix, Add, Screen, Multiply, Difference, Mask).
- **Symmetry**: Mirror H/V, Quad, Kaleido (2–24 slices).
- Coordinates are relative to frame height, so engines fill ultrawide screens (Outlines follows the screen shape).
- **Surprise**: new engine, palette, blend and symmetry without repeating combinations.
- **Autopilot**: changes every 4/8/16/32 bars (Resolume BPM) or **On Drop**, when the music goes from a breakdown into a drop. Smooth transitions measured in beats.
- **Sync**: pulse on every beat (BPM, audio kick or both) + manual Pulse button; optional speed locked to BPM.

### Audio reactivity

![audio reactive](docs/audio-reactive.gif)

The plugin receives Resolume's FFT and runs its own analysis:

| Signal | How it's computed | What it drives (parameter) |
|---|---|---|
| **Bass** (< 160 Hz) | envelope with auto gain | *Bass > Zoom* + each engine's own reaction (blob size, waves, spheres…) |
| **Mid** (160 Hz – 2.5 kHz) | same | *Mid > Speed* (speeds up the animation) |
| **High** (> 2.5 kHz) | same | *High > Detail* |
| **Level** | overall RMS | *Level > Brightness* |
| **Kick / Snare / Hat** | spectral-flux onsets with adaptive threshold | *Kick > Flash*, *Kick > Color Jump*, beat pulse, Strobe/Lasers/Voronoi engines |
| **Dynamics** | loudness of the last 0.4 s vs. the last 10 s | *Dynamics > Intensity*: calmer, darker breakdowns; faster, brighter drops; Autopilot *On Drop* |
| **Tone** | spectral centroid | *Tone > Color* |
| **Spectrum** | 24 log bands, 30 Hz – 16 kHz | Audio engines, Rings, Starburst, Synth Grid |

![breakdown vs drop](docs/dynamics.png)

Global controls: **Audio Reactivity** (master), **Input Gain**, **Auto Gain**, **Smoothing**, **Beat Sensitivity**, **Engine Reaction**. Turn on **Show Audio Meter** to see the spectrum, Bass/Mid/High, Kick/Snare/Hat and Dynamics in the corner of the output while you tune it.

### All 39 engines

![engines](docs/engines.png)

### Install

Download the zip for your platform from **[Releases](../../releases)**.

- **Windows:** copy `GenerativeArena.dll` to `Documents\Resolume Arena\Extra Effects`.
- **macOS:** copy `GenerativeArena.bundle` to `~/Documents/Resolume Arena/Extra Effects`. If macOS blocks it:
  ```
  xattr -dr com.apple.quarantine ~/Documents/Resolume\ Arena/Extra\ Effects/GenerativeArena.bundle
  ```

Restart Resolume and find **GenerativeArena** under **Sources**. No Visual C++ Redistributable needed (static runtime). Build instructions and the headless test host are described in the Portuguese section below.

License: MIT. Uses the [Resolume FFGL SDK](https://github.com/resolume/ffgl).

---

## Português

Source FFGL gratuita para **Resolume Arena / Avenue 7+** (Windows e macOS) que gera fundos em tempo real, sem loops de vídeo, e **reage às frequências e à dinâmica do áudio**.

### O que tem

- **39 motores** em 7 grupos: Organic (Mist, Aurora, Liquid, Nebula, Lava, Silk, Ocean), Geometric (Tunnel, Hex Grid, Rings, Polygons, Triangles, Starburst, Truchet), Light & Stage (Beams, Lasers, Strobe Bars, Scanner, Spotlights, Outlines), Patterns, Gradients, 3D (Synth Grid, Orbs, Cube Field, Warp Speed) e **Audio** (Spectrum Bars, Spectrum Ring, Spectrum Waves, Pulse Line, LED VU).
- **14 paletas + Custom** (3 cores à escolha).
- **Blend** de dois motores (Mix, Add, Screen, Multiply, Difference, Mask).
- **Simetria**: Mirror H/V, Quad, Kaleido (2–24 fatias).
- Coordenadas relativas à altura do frame: os motores ocupam ecrãs ultrawide inteiros (Outlines segue a forma do ecrã).
- **Surprise**: muda motor, paleta, blend e simetria sem repetir combinações.
- **Autopilot**: troca a cada 4/8/16/32 compassos (BPM do Resolume) ou **On Drop**, quando o áudio sai de um breakdown para um drop. Transição suave em batidas.
- **Sync**: pulso em cada batida (BPM, kick do áudio ou ambos) + botão Pulse manual; opção de a velocidade seguir o BPM.

![funções](docs/features.png)

### Reação ao áudio

![reação ao áudio](docs/audio-reactive.gif)

O plugin recebe o FFT do Resolume e faz a sua própria análise:

| Sinal | Como é calculado | O que controla (parâmetro) |
|---|---|---|
| **Bass** (< 160 Hz) | envelope com ganho automático | *Bass > Zoom* + reação própria do motor (tamanho de bolhas, ondas, esferas…) |
| **Mid** (160 Hz – 2,5 kHz) | idem | *Mid > Speed* (acelera a animação) |
| **High** (> 2,5 kHz) | idem | *High > Detail* (mais detalhe/brilho fino) |
| **Level** | RMS total | *Level > Brightness* |
| **Kick / Snare / Hat** | onsets por fluxo espectral com limiar adaptativo | *Kick > Flash*, *Kick > Color Jump*, pulso de batida, motores Strobe/Lasers/Voronoi |
| **Dynamics** | volume dos últimos 0,4 s vs. últimos 10 s | *Dynamics > Intensity*: breakdowns mais calmos e escuros, drops mais rápidos e intensos; Autopilot *On Drop* |
| **Tone** | centróide espectral | *Tone > Color* (som grave = um lado da paleta, brilhante = outro) |
| **Espectro** | 24 bandas logarítmicas 30 Hz – 16 kHz | motores do grupo Audio, Rings, Starburst, Synth Grid |

![breakdown vs drop](docs/dynamics.png)

Ajuste geral: **Audio Reactivity** (mestre), **Input Gain**, **Auto Gain** (adapta-se ao volume da sala/mesa), **Smoothing**, **Beat Sensitivity**, **Engine Reaction**. Liga **Show Audio Meter** para ver espectro, Bass/Mid/High, Kick/Snare/Hat e Dynamics no canto do ecrã enquanto afinas.

O Resolume envia o FFT ao plugin automaticamente (a análise de áudio que estiver configurada no Resolume, normalmente a entrada de áudio/composição). Se não reagir, confirma em *Preferences → Audio* qual é a entrada usada para a análise.

### Os 39 motores

![motores](docs/engines.png)

### Instalar

Descarrega o zip da tua plataforma em **Releases** (ou em **Actions → último build → Artifacts**).

- **Windows:** copia `GenerativeArena.dll` para `Documentos\Resolume Arena\Extra Effects`.
- **macOS:** copia `GenerativeArena.bundle` para `~/Documents/Resolume Arena/Extra Effects`. Se o macOS bloquear o plugin:
  ```
  xattr -dr com.apple.quarantine ~/Documents/Resolume\ Arena/Extra\ Effects/GenerativeArena.bundle
  ```

Reinicia o Resolume. Aparece em **Sources** como **GenerativeArena**. Não precisa do Visual C++ Redistributable (runtime estático).

### Compilar

CMake ≥ 3.20. O FFGL SDK é descarregado automaticamente.

```bash
# Windows (Visual Studio 2022+)
cmake -S . -B build -A x64
cmake --build build --config Release        # → build/Release/GenerativeArena.dll

# macOS (Universal)
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release        # → build/Release/GenerativeArena.bundle
```

O GitHub Actions compila as duas versões em cada push. Uma tag `v*`, ou um push para `main` com `[release]` na mensagem do commit (usa a versão do `CMakeLists.txt`), publica uma Release com os zips.

### Testar sem Resolume (Linux)

`tests/testhost.c` é um host FFGL headless que envia FFT sintético (kick + hats a 120 BPM, breakdown, silêncio) e beat info:

```bash
sudo apt install libglew-dev libegl-dev
cmake -S . -B build && cmake --build build
# imagens e GIFs da descrição: cd tests && python3 make_media.py
cd tests && gcc testhost.c -O2 -o testhost -lGLEW -lEGL -lGL -ldl -lm
GA_DEBUG=1 EGL_PLATFORM=surfaceless ./testhost ../build/libGenerativeArena.so 320 180 21 3 /tmp/o.rgba   # mostra KICK/HAT/DROP
python3 render.py ../docs/engines.png ../docs/features.png
```

### Licença

MIT. Usa o [FFGL SDK](https://github.com/resolume/ffgl) da Resolume.
