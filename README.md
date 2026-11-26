# Vampire — sonde universelle sur RP2350-GEEK

Analyseur logique 4 voies + 1 voie analogique, piloté depuis Ubuntu par `sigrok-cli` / PulseView.
**État : squelette non compilé et non testé.** À valider sur ta carte.

## Câblage

| Voie | GPIO | Repère sur le boîtier | JTAG |
|------|------|-----------------------|------|
| D0 | GP2 | DEBUG | TCK |
| D1 | GP3 | DEBUG | TMS |
| D2 | GP4 | UART | TDI |
| D3 | GP5 | UART | TDO |
| A0 | GP28 | I2C/ADC | — (via diviseur) |
| GND | — | GND | masse commune |

Schéma : `frontend.svg`. GP29 (ADC) reste libre ; sur certaines cartes RP2 cette broche mesure VSYS, à vérifier pour le GEEK.

## Nomenclature V1 (tout dans ton stock)

- 4 × 1 kΩ (série sur chaque voie logique)
- 2 × 4,7 kΩ (diviseur par 2 de la voie analogique, 0 – 6,6 V)
- 1 × 220 Ω (série avant l'ADC)
- Prises sur le circuit : pinces SOIC, crochets de test, fils Dupont (à prévoir)

## Compiler et flasher

```bash
sudo apt install cmake gcc-arm-none-eabi build-essential libnewlib-arm-none-eabi git python3
git clone https://github.com/raspberrypi/pico-sdk --recurse-submodules ~/pico-sdk
export PICO_SDK_PATH=~/pico-sdk
cp $PICO_SDK_PATH/external/pico_sdk_import.cmake .
cmake -B build && make -C build -j4
```

Maintiens **BOOT**, branche le GEEK, copie `build/vampire.uf2` sur le lecteur `RP2350`.
Ajoute-toi au groupe `dialout` (`sudo usermod -aG dialout $USER`, puis reconnexion).

## Utiliser avec sigrok

```bash
# Lister les voies exposées par le driver
sigrok-cli -d ols:conn=/dev/ttyACM0 --show

# Sniffer un JTAG (adapte les noms de voies à ce que --show affiche)
sigrok-cli -d ols:conn=/dev/ttyACM0 --config samplerate=10m --samples 200k \
  -P jtag:tck=0:tms=1:tdi=2:tdo=3
```

PulseView : même driver (OpenBench Logic Sniffer), même port série.

Fréquences d'échantillonnage : le SUMP calcule `100 MHz / (diviseur + 1)`. Le firmware tourne à 200 MHz pour que tous les diviseurs donnent un diviseur PIO entier (pas de gigue). Si 200 MHz est instable sur ta carte, baisse `SYSCLK_KHZ` à 150000 et privilégie 50, 25, 10, 5, 1 MHz.

## Limites connues / à faire

- **Pas de déclenchement** : la capture démarre immédiatement. À ajouter (attente de front côté PIO, ou recherche logicielle dans un tampon circulaire).
- **Mémoire** : 524 288 échantillons max (4 bits chacun en RAM) ; le transfert USB full-speed prend de l'ordre de la seconde.
- **Ordre d'envoi** : `SUMP_REVERSE` envoie le plus récent d'abord, comme le SUMP d'origine. Si le chronogramme est inversé dans sigrok, passe-le à 0.
- **Écran** : `display.c` est un stub. Brancher le pilote LCD de la démo Waveshare (broches à vérifier dans leur doc).
- **Niveaux** : 3,3 V et 5 V seulement. Pour du 1,8 V : comparateur avec seuil réglable (V2).
- **Voie analogique** : pas encore exposée dans le protocole (le diviseur est prévu côté matériel).
- Vérifier l'erratum du RP2350 concernant les entrées flottantes avant de fiabiliser le montage.

## Sécurité

Masse commune toujours, ne jamais sonder le secteur, ne pas alimenter la cible depuis le 3V3 du GEEK.
