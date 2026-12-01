# Tortue Génial {{VERSION}} — livraison Windows

by Room Labs © 2026 · Windows 10 et 11, 64 bits

## Contenu du dossier

| Élément | Rôle |
|---|---|
| `TortueGenial.vst3` | Le plugin VST3 64 bits (instrument) |
| `TortueGenial.exe` | L'application autonome 64 bits (sans logiciel de musique) |
| `Presets/Usine/` | Les presets d'usine (JSON), par catégorie |
| `RAPPORT-TESTS.md` | Le rapport des tests automatiques de cette version |
| `A-FAIRE.md` | Les fonctions encore incomplètes |
| `LISEZ-MOI.txt` | Mode d'emploi rapide |

Les symboles de débogage (`.pdb`) sont livrés à part dans `TortueGenial-Symboles-Windows-{{VERSION}}.zip`.

## Installation

Le plus simple : lancer `TortueGenial-Setup-{{VERSION}}.exe`, qui place tout au bon endroit.

Installation à la main :

| Quoi | Où |
|---|---|
| `TortueGenial.vst3` | `C:\Program Files\Common Files\VST3\` |
| `Presets\Usine\` | `C:\Program Files\TortueGenial\Presets\Usine\` |
| Sons des banques d'usine à venir | `C:\Program Files\TortueGenial\Samples\` |
| Application autonome | `C:\Program Files\TortueGenial\TortueGenial.exe` |
| Vos presets | `Documents\Room Labs\Tortue Genial\Presets\` |
| Liste de vos banques importées | `Documents\Room Labs\Tortue Genial\banks.json` |
| Préférences d'interface | `%APPDATA%\Room Labs\Tortue Genial\Tortue Genial.settings` |

Dans FL Studio : Options > Manage plugins > Find installed plugins, puis Ajouter > Tortue Genial (Generators).

## Banques importées

Paramètres > Banques de sons > Importer une banque : choisir un dossier de WAV, AIFF ou FLAC.
Un fichier `bank.json` facultatif dans ce dossier décrit la banque :

```json
{
  "name": "Ma banque",
  "category": "pad",
  "sounds": [
    { "file": "Lead_A3.wav", "name": "Lead brillant", "category": "lead", "rootNote": 57, "tags": ["trap"] }
  ]
}
```

Catégories reconnues : `suitcase`, `piano`, `organ`, `chords`, `strings`, `brass`, `winds`, `mallets`, `lead`, `pad`, `bass`, `sub`, `808`,
`drums`, `synth`, `fx`. Une catégorie inconnue (ancienne banque) reste utilisable dans « Divers ».
Sans `rootNote`, la note est lue dans le nom du fichier (C4 = 60) ; sinon do4 (basses : do2).
Retirer une banque l'enlève de la liste : les fichiers restent sur le disque.

## Familles de sons (V2)

16 familles : Suitcase, Piano, Organ (orgues), Chords (harpe, banjo, clavecin, ukulélés), Strings, Brass (cuivres),
Winds (vents et bois : flûtes, bois à anche, anches libres, autres vents), Mallets (percussions mélodiques), Leads, Pads,
Bass, Sub, 808, Drums, Synth, FX. La recherche comprend le français et l'anglais (orgue / organ, cuivres / brass,
percussions mélodiques / mallets, rhombe / rhombus…).
Effets ajoutés en V2 : cabine rotative (bloc Rotary, Hammond) et « Strum » (Physique) pour égrener les accords.

## Session — MODULATION

| Touche | Effet | Clavier | Note MIDI (par défaut) |
|---|---|---|---|
| 1 | Original | A (Q en QWERTY) | C-1 (0) |
| 2 | Phaser | Z (W) | C#-1 (1) |
| 3 | Doubler | E | D-1 (2) |
| 4 | Stutter | R | D#-1 (3) |
| 5 | Chop 1/4 | Q (A) | E-1 (4) |
| 6 | Chop 1/8 | S | F-1 (5) |
| 7 | Pitch Down | D | F#-1 (6) |
| 8 | Auto Pan | F | G-1 (7) |

« Maintenir » (par défaut) : l'effet dure le temps de l'appui. « Verrouiller » : il reste actif jusqu'à une autre touche.
Réglage dans Session > Avancé, avec la première note MIDI (les 8 notes ne jouent pas de son).
L'effet actif est aussi un paramètre automatisable : `sess.effect`.

## Reconstruire la version Release (commandes exactes)

Avec Visual Studio 2022 (C++), CMake 3.22+, Git et Inno Setup 6 :

```powershell
git clone https://github.com/Donmojaego/Nom-tortue-genial.git
cd Nom-tortue-genial
nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory nuget
cmake -B build -A x64 -DTG_BUILD_TESTS=ON -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD/nuget"
cmake --build build --config Release --target TortueGenial_VST3 TortueGenial_Standalone TortueGenialRenderTest --parallel
build\TortueGenialRenderTest_artefacts\Release\TortueGenialRenderTest.exe rendus RAPPORT-TESTS.md
cd installer\windows
iscc /DAppVersion={{VERSION}} "/DBuildDir=..\..\build\TortueGenial_artefacts\Release" TortueGenial.iss
```

Les mêmes étapes tournent automatiquement sur GitHub à chaque envoi (`.github/workflows/build.yml`).


## Échantillons (v0.5.0)
Le dossier `Samples` (Ogg Vorbis) doit rester à côté de `TortueGenial.vst3` / `TortueGenial.exe` dans cette version portable. Avec l'installeur, il est copié dans `C:\Program Files\TortueGenial\Samples`. Le zip « VST3 seul » ne contient pas les échantillons : utiliser l'installeur.
