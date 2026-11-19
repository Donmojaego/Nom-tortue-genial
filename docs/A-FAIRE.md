# Fonctions encore incomplètes

## Échantillons à fournir pour passer de la synthèse aux vrais instruments (V2)

Tous les presets de la V2 sont jouables : ils utilisent une synthèse réelle (cordes pincées, souffle, anches, tirettes d'orgue…), pas de faux fichiers.
Pour obtenir le grain d'un vrai instrument, voici les enregistrements à fournir, prêts à être mappés :
format WAV 24 bits, 48 kHz, une note toutes les 3 demi-tons, 3 nuances (p, mf, f), avec la note dans le nom du fichier (ex. `Harpe_C4_mf.wav`).

| Famille | Instrument | Tessiture à couvrir | Particularités |
|---|---|---|---|
| Chords | Harpe | C2 à C6 | notes laissées sonner (4 s), si possible 1 glissando montant et 1 descendant |
| Chords | Banjo 5 cordes | C3 à C5 | cordes pincées + 2 accords grattés (Sol, Do) |
| Chords | Clavecin | F1 à F6 | registre 8' seul et 8'+4' |
| Chords | Ukulélé soprano / ténor | C4 à A5 / G3 à C5 | notes pincées + accords grattés de haut en bas |
| Vents | Flûte à bec, traversière, de Pan | C4 à C7 (Pan : G4 à G6) | tenues de 4 s, sans vibrato puis avec vibrato |
| Vents | Basson, clarinette | Bb1 à Eb5 / D3 à Bb6 | tenues de 4 s |
| Vents | Saxophones alto, ténor, baryton | tessiture de chaque sax | tenues + attaques courtes « stab » |
| Vents | Accordéon, harmonica | C3 à C6 / C4 à C7 | accordéon : registre musette ; harmonica : tenues et « bends » |
| Vents | Rhombe (bullroarer) | une prise de 20 s | prise en mouvement, loin et près du micro |
| Cuivres | Trompette ouverte et avec sourdine harmon, cornet, bugle, cor, trombone, euphonium, tuba | tessiture de chaque instrument | tenues + stabs |
| Orgues | Hammond B3 avec cabine Leslie | C2 à C6 | registrations 888000000, 888800000, 838000000 + percussion ; Leslie lent et rapide |
| Orgues | Orgue à tuyaux | C1 à C6 | plein-jeu et bourdon 8' |
| Orgues | Orgue transistor (Farfisa / Vox) | C2 à C6 | avec et sans vibrato |
| Mallets | Xylophone, vibraphone | F3 à C7 / F3 à F6 | vibraphone : moteur arrêté et en marche, pédale levée |

## Fonctions

- **Instruments réels** : pianos, Rhodes, Wurlitzer, cordes, cuivres, saxophones, flûtes et basses sont recréés par synthèse. Les vrais enregistrements (studio Seventh Room ou banques sous licence) restent à faire.
- **Streaming disque** : les sons sont chargés entièrement en mémoire. La lecture depuis le disque des sons longs reste à faire. Elle ne compte que pour de grosses banques.
- **Détection automatique de la note** des sons importés : pour l'instant, la note vient du manifeste ou du nom du fichier, sinon do4 (do2 pour les basses).
- **Banques** : on peut importer, consulter (ouverture dans le navigateur) et retirer. Il manque l'édition du manifeste depuis le plugin et la recherche automatique des fichiers déplacés (le bouton « Rechercher les fichiers manquants » est inactif).
- **Assignation MIDI** : les 8 notes de Session se règlent ensemble, avec la première note. Il n'y a pas encore d'apprentissage MIDI touche par touche, ni d'apprentissage pour les potards.
- **Stutter de Session** : il démarre au moment de l'appui. Il ne se cale pas encore sur le temps suivant (quantification).
- **Préférences audio** : « Qualité de transposition » et « Tampon de lecture disque » sont affichés mais pas encore reliés au moteur.
- **Apparence Manga** : l'approche est faite, mais pas la reprise complète de la planche Médaillons (coque ovale sculptée).
- **Logo Room Labs** : il est provisoire, en attente du fichier définitif.
- **Signature** : l'installeur Windows n'est pas signé (avertissement SmartScreen possible) et le Mac n'est pas notarisé.
