# Tortue Génial — by Room Labs

Instrument / sample player VST3 (Windows, priorité FL Studio), puis AU/VST3 macOS.
100 % hors ligne, sans compte, léger pour un PC modeste.

- **Aperçu en ligne de l'interface** : https://claude.ai/artifact/5CiFtsYhAbsmSxkbi6P7Kx
- **Cahier des charges** : https://claude.ai/artifact/Tv7tjU37kTzbx4Hmd4SX6k

## Récupérer l'installeur Windows

Chaque envoi sur `main` lance la compilation dans le cloud (onglet **Actions**, ~15–20 min).
Ouvrir la dernière exécution verte → section *Artifacts* → `TortueGenial-Windows-x.y.z`
(contient `TortueGenial-Setup-x.y.z.exe` et le VST3 seul en zip).

Une version numérotée (tag `v0.1.0`, …) est aussi publiée dans **Releases**, avec la version macOS.

## Organisation

| Dossier | Contenu |
|---|---|
| `source/` | Code C++ (JUCE 8) : processeur, éditeur WebView, moteur, effets, presets |
| `source/engine/` | `SampleEngine` (voix, mono/legato/glide, boucle, reverse), `FxRack` (filtres, EQ, drive, chorus, flanger, stutter, delay, reverb, sortie), `FactorySounds` (sons d'usine synthétisés) |
| `ui/` | Interface HTML/JS — **le même fichier** sert à l'aperçu en ligne et au plugin |
| `presets/factory/` | Presets d'usine JSON (générés par `tools/generate_factory_presets.py`) |
| `installer/windows/` | Script Inno Setup |
| `tests/` | `RenderTest` : joue chaque preset hors DAW, vérifie le son et mesure le CPU |
| `.github/workflows/` | Compilation automatique Windows (+ macOS à la demande) |

## Identifiants de paramètres

Définis dans `source/Params.h` et repris à l'identique dans `ui/index.html`.
Ils servent à l'automation et aux presets : **ne jamais renommer un identifiant existant.**

## Compiler soi-même (facultatif)

```
cmake -B build -DTG_BUILD_TESTS=ON
cmake --build build --config Release --target TortueGenial_VST3
```

Windows : installer le paquet NuGet `Microsoft.Web.WebView2` (voir le workflow).

## État de la v0.1

Session : mode MODULATION, 8 effets de performance (Original, Phaser, Doubler, Stutter, Chop 1/4, Chop 1/8, Pitch Down, Auto Pan), Maintenir/Verrouiller, notes MIDI configurables, automation `sess.effect`.

Banques : import de dossiers de sons avec `bank.json` facultatif (voir `docs/LIVRAISON-WINDOWS.md`).

Sections : Suitcase, Piano, Strings (cordes), Brass (cuivres et saxophones), Winds (flûtes), Mallets (kalimba, marimba, vibraphone, xylophone, glockenspiel), Leads, Pads, Bass (basses à cordes pincées), Sub, 808, Drums, Synth, FX.

Fait : moteur de lecture (RAM), transposition, mapping kit, poly/mono/legato + glide,
ADSR, filtres LP/HP + LFO, 808 decay, transient (Attaque), rack d'effets complet avec
stutter et delay calés sur le tempo de l'hôte, 5 macros, 32 presets d'usine,
interface 7 fenêtres / 3 apparences, préférences mémorisées, installeur.

À venir : streaming disque des sons longs, import de banques, vrais instruments
enregistrés (Rhodes, Wurlitzer, pianos, basses), modes Slices/Perform complets,
finitions graphiques (logo Room Labs, Manga Médaillons complet).

© 2026 Room Labs
