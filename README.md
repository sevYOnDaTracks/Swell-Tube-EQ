# Swell Tube EQ 0.1.0

Égaliseur passif à lampes « à l'ancienne », façade gris-bleu martelé, gros boutons en bakélite et sélecteurs crantés.

Fabricant : Swell-audio. JUCE 9.0.5. Formats : VST3 et Standalone (Windows), plus AU sur Mac.

![Swell Tube EQ](docs/tubeeq.png)

## Commandes

- **Low Frequency** : sélecteur 20 / 30 / 60 / 100 Hz, **Boost** (jusqu'à +13,5 dB) et **Atten** (jusqu'à -17,5 dB).
  Pousser les deux en même temps donne l'astuce bien connue : bosse dans l'extrême grave, creux juste au-dessus.
- **High Frequency** : **Boost** en cloche (jusqu'à +16 dB) sur 3 / 4 / 5 / 8 / 10 / 12 / 16 kHz, **Bandwidth** de Sharp à Broad.
- **Attenuation** : plateau aigu (jusqu'à -16 dB) sur 5 / 10 / 20 kHz.
- **Mid Frequency** : Low Peak 200 Hz à 1 kHz (+10 dB), Dip 200 Hz à 7 kHz (-10 dB), High Peak 1,5 à 5 kHz (+10 dB).
- **Output Stage** : Tube Drive (saturation de triode asymétrique, niveau compensé), Output ±12 dB, Mix, Power.
- Suréchantillonnage Off / 2x / 4x (paramètre de l'hôte).

## Moteur

Filtres en variables d'état trapézoïdales (Simper) : réglages lissés, coefficients recalculés tous les 16 échantillons,
aucun clic en tournant un bouton ou en changeant de fréquence. Boost du grave = plateau résonant, Atten = plateau du premier
ordre placé une octave plus haut. Lampe à pente unité autour de zéro (harmoniques paires), transformateur de sortie qui
arrondit l'extrême aigu, blocage du continu. Socle commun aux plugins analogiques Swell (`Source/Common`) : suréchantillonnage
demi-bande IIR à latence compensée, mix parallèle aligné, bypass progressif.

## Presets

22 presets d'usine classés Vocals / Drums / Bass / Instruments / Bus, aussi visibles comme « programmes » dans l'hôte.
Presets perso (`.swellpreset`) dans `Documents/Swell Audio/Swell Tube EQ Presets`.

## Licence Swell

Module commun `Source/Licence` (copie identique à celle des autres plugins Swell). Slug boutique : **`swell-tube-eq`**
(`Source/LicenceConfig.h`). Sans licence : silence et écran d'activation par-dessus la façade.

## Compiler

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Outils : `TestTubeEQ` (silence sans licence, courbes mesurées au sinus, neutralité à plat, drive, transparence à Mix 0 et en
bypass, 3 facteurs de suréchantillonnage, réglages extrêmes, état, presets) et `SnapshotTubeEQ <sortie.png> [échelle] [locked]`.

Licence JUCE : JUCE est sous AGPLv3 ou licence commerciale ; vendre ce plugin en code fermé demande une licence JUCE commerciale.
Nom et façade propres à Swell : aucune marque, aucun logo ni aucune sérigraphie d'un fabricant existant.
