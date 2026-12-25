# BETA Multiband VU Fader — v0.2 (ARP)

Quatre ARP VU Fader v0.2, chacun sur sa zone de fréquences.

INPUT → séparation en 4 bandes → un VU Fader par bande → somme (MIX) → GAIN de sortie

## Façade
- **INPUT** : GAIN (−24 à +24 dB) et VU Peak, mesuré après le GAIN.
- **MODULES 1 à 4** : **MUTE** coupe la bande, **SOLO** n'écoute qu'elle (plusieurs solos possibles), **RÉGLAGE** ouvre la fenêtre complète du VU Fader. La barre orange montre l'atténuation en cours. MUTE l'emporte sur SOLO.
- **OUTPUT** : MIX (0 % = direct, 100 % = traité), GAIN (−24 à +24 dB) et VU Peak.

## Fenêtre d'un module
Les 6 faders, le VU à aiguille, la courbe et le Peak de l'ARP VU Fader v0.2, avec les mêmes plages et défauts.
La barre du haut ajoute :
- **1 2 3 4** : passer d'un module à l'autre sans fermer ;
- **ON / OFF** : OFF laisse passer la bande sans traitement ;
- **MUTE / SOLO** : les mêmes que sur la façade ;
- **de / à** : fréquences de séparation (double-clic pour taper une valeur) ;
- **FERMER** : retour à la façade.

| Séparation | Plage | Défaut |
|---|---|---|
| 1-2 | 40 à 400 Hz | 120 Hz |
| 2-3 | 400 à 2500 Hz | 1 kHz |
| 3-4 | 2,5 à 12 kHz | 5 kHz |

Pente : 24 dB/octave. Le signal direct du MIX passe par les mêmes filtres et le même retard que le signal traité.
Latence : 1,5 ms, compensée par Reaper.

Compilation : `.github/workflows/build.yml` (Universal, macOS 11+).
