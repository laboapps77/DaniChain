# DaniChain

Equalitzador multibanda dinàmic i compressor per a Windows i Linux, inspirat
en els processadors moderns tipus FabFilter Pro-Q i iZotope Neutron. **No està
afiliat a FabFilter ni a iZotope** i no copia la seva marca ni la seva
interfície.

## Estat

Aquesta versió inclou:

- Interfície amb pestanyes **EQ** i **COMPRESSOR**.
- 24 bandes d'equalització.
- Tipus de filtre: campana, low shelf, high shelf, low cut, high cut, notch i
  band-pass.
- Processament estèreo i mid/side per banda.
- Mode dinàmic per banda: llindar, rang, atac i release.
- Analitzador d'espectre d'entrada i sortida.
- Corba interactiva: arrossegar nodes, doble clic per afegir una banda, roda per
  canviar la Q.
- Compressor amb modes per instrument, detecció Peak/RMS i color analògic.
- Presets/estat del plugin via `AudioProcessorValueTreeState`.
- Format VST3 + aplicació Standalone per provar.
- Mode de fase mínima i mode de fase lineal (FIR amb latència compensada).
- Visualització en directe de la compressió: corba "live", zona de rang,
  indicador de reducció de guany i medidor GR per banda.
- Controls dinàmics interactius damunt de la corba: llindar, rang, atac i
  release.

## Important sobre el mode lineal

El mode de fase lineal té una latència de **512 mostres** i s'actualitza a
control rate. És adequat per a equalització, però no és el lloc ideal per
automatitzar canvis molt ràpids. El senyal dry (mix i bypass) també es retarda
perquè quedi alineat amb el senyal processat. El mode de fase mínima no té
latència afegida.

En canviar entre fase mínima i lineal, el plugin reinicia el motor de fase
lineal; el host pot fer un petit glitch mentre es reajusta la compensació de
latència. És normal en canviar de mode en reproducció.

## Requisits

### Windows

- Visual Studio 2022/2026 amb el workload **Desktop development with C++**.
- CMake 3.22 o superior.
- Git.
- Opcionalment Ninja.

### Linux (Ubuntu/Debian)

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config \
    libx11-dev libx11-xcb-dev libxext-dev libxcomposite-dev \
    libxcursor-dev libxinerama-dev libxrandr-dev libxrender-dev \
    libxcb-util-dev libxcb-cursor-dev libxcb-keysyms1-dev libxcb-xkb-dev \
    libxkbcommon-dev libxkbcommon-x11-dev libfontconfig1-dev \
    libfreetype6-dev libgl1-mesa-dev libgtk-3-dev libasound2-dev
```

## Compilar

El projecte descarrega JUCE 9.0.6 automàticament amb `FetchContent` (la primera
configuració necessita connexió a Internet i pot trigar una estona).

Amb els presets inclosos:

```bash
# Linux
cmake --preset linux-release
cmake --build --preset linux-release

# Windows (Visual Studio 2022)
cmake --preset windows-release
cmake --build --preset windows-release
```

O manualment:

```bash
# Linux
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Windows
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

El VST3 es copia automàticament gràcies a `COPY_PLUGIN_AFTER_BUILD`:

- **Windows:** a `%LOCALAPPDATA%\Programs\Common\VST3` (no calen permisos
  d'administrador). Si el teu DAW busca en una altra carpeta, passa
  `-DDANICHAIN_VST3_COPY_DIR="D:/la/teva/carpeta/VST3"` en configurar.
- **Linux:** a `~/.vst3`.

També trobaràs el plugin dins de `build/` (o `build-vs/`) a
`DaniChain_artefacts/Release/VST3/DaniChain.vst3`.

## Provar

1. Obre el DAW i escaneja la carpeta VST3.
2. Carrega **DaniChain** en una pista.
3. Fes doble clic a la corba per afegir bandes.
4. Activa **DYNAMIC** a la banda seleccionada i ajusta llindar/rang.

### Controls dinàmics damunt de la corba

Quan una banda és dinàmica, la corba mostra informació en directe:

- **Corba LIVE (taronja):** la resposta real instantània, que es mou amb la
  reducció de guany. L'àrea entre la corba objectiu i la corba live s'omple
  per veure quanta compressió s'està aplicant.
- **Zona de rang:** una càpsula vertical amb fletxes entre el guany estàtic i el
  màxim dinàmic. El punt de dalt/baix és el màxim de rang.
- **Punt live:** el cercle taronja sobre la banda indica la reducció de guany
  actual.
- **Línia de llindar:** línia discontínua horitzontal amb l'etiqueta `THR`.
- **Mini-panell DYNAMIC:** apareix al costat de la banda seleccionada amb
  `THR`, `RNG`, `ATK` i `REL`.

Com interactuar-hi:

- Arrossega el **node** per moure freqüència i guany.
- Arrossega el **punt de rang** (a sobre/baix del node) per canviar el rang
  dinàmic.
- Arrossega la **línia de llindar** (o la cel·la `THR` del mini-panell) per
  ajustar el llindar.
- Arrossega verticalment les cel·les `RNG`, `ATK` o `REL` per ajustar cada
  paràmetre; la roda sobre el node continua canviant la Q.
- El medidor **GR** del panell de banda mostra la reducció actual amb signe:
  taronja per a atenuació, verd per a reforç.

El mode dinàmic només s'aplica a filtres de guany (bell, low shelf i high
shelf), igual que als EQ dinàmics habituals.

## Pestanya COMPRESSOR

El compressor processa la sortida de l'EQ i té el seu propi mix, de manera que
pots combinar equalització i compressió en sèrie dins del mateix plugin.

### Modes per instrument

Cada mode ajusta el caràcter del compressor (filtre HPF del detector,
velocitat d'atac/release, knee i release program-dependent):

- **Vocal:** detector a 100 Hz, atac i release mitjans, knee suau.
- **Drums:** atac i release ràpids, més èmfasi en els transitoris.
- **Percussion:** atac molt ràpid i release curt.
- **Bass:** atac i release més lents, knee ampli, cos a greus.
- **Guitar:** equilibri de mitjans amb knee suau.
- **Keys:** release llarg i compressor suau.
- **Bus:** ratio baix i balística lenta per "enganxar" el bus.
- **Master:** el mode més suau i lent, pensat per masterització.

En canviar de mode es carreguen uns valors inicials recomanats de llindar,
ratio, atac, release i knee. Després pots ajustar-los lliurement.

### Color analògic

- **Tape:** saturació suau amb suavitzat d'aguts.
- **Tube:** saturació asimètrica amb harmònics parells i eliminació de DC.
- **Transformer:** saturació i èmfasi de baixos-mitjans.

La quantitat és ajustable de 0 a 100 %. A 0 % el color és transparent. El color
funciona encara que el compressor estigui apagat, perquè és un mòdul
independent.

### Visualització

- **Corba de transferència:** mostra la relació entrada/sortida segons el
  llindar, el ratio i el knee.
- **Punt live:** indica el nivell d'entrada i la sortida actual.
- **Medidor GR:** barra vertical amb la reducció de guany instantània.
- El header mostra `COMP GR` quan ets a la pestanya del compressor.

També pots executar l'aplicació Standalone que genera el build.

## Tests

Hi ha un test offline del nucli DSP (sense DAW ni dispositiu d'àudio). Verifica
el guany del filtre, el processament M/S, el mode dinàmic, el compressor (per
sobre i per sota del llindar, i els modes), el color analògic i la latència i el
guany del mode de fase lineal:

```bash
cmake -S . -B build -DDANICHAIN_BUILD_TESTS=ON
cmake --build build --config Release --target DaniChainSelfTest
./build/DaniChain_artefacts/Release/DaniChainSelfTest      # Windows: ...\Release\DaniChainSelfTest.exe
```

El test retorna codi 0 si tot passa.

## Llicència

Aquest projecte es distribueix sota **AGPL-3.0-or-later**, d'acord amb la
llicència open source de JUCE. El text complet és a [`LICENSE.txt`](LICENSE.txt).
Si vols distribuir una versió tancada/comercial, cal una llicència comercial de
JUCE o substituir JUCE per una altra base.
