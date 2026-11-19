# Rapport de tests Kaméhaméha 0.1.0

## Son des presets (32 presets générés par l'analyse de l'interface)

| Preset | Module | Type | RMS do2 / do4 / do6 | Crête | CPU | Résultat |
|---|---|---|---|---|---|---|
| basse_m1_sample_1 | M1 | sample | 0.098 / 0.110 / 0.083 | 0.33 | 0.80 % | OK |
| basse_m1_sample_2 | M1 | sample | 0.056 / 0.044 / 0.012 | 0.17 | 0.81 % | OK |
| basse_m1_synth_1 | M1 | synth | 0.106 / 0.140 / 0.089 | 0.32 | 1.42 % | OK |
| basse_m1_synth_2 | M1 | synth | 0.072 / 0.071 / 0.039 | 0.20 | 1.12 % | OK |
| basse_m2_sample_1 | M2 modal | sample | 0.234 / 0.240 / 0.171 | 0.53 | 0.56 % | OK |
| basse_m2_sample_2 | M2 modal | sample | 0.204 / 0.199 / 0.106 | 0.42 | 0.56 % | OK |
| basse_m2_synth_1 | M2 fm | synth | 0.195 / 0.199 / 0.186 | 0.43 | 0.63 % | OK |
| basse_m2_synth_2 | M2 fm | synth | 0.097 / 0.096 / 0.082 | 0.27 | 0.65 % | OK |
| pluie_m1_sample_1 | M1 | sample | 0.055 / 0.057 / 0.051 | 0.26 | 0.76 % | OK |
| pluie_m1_sample_2 | M1 | sample | 0.104 / 0.099 / 0.092 | 0.44 | 0.75 % | OK |
| pluie_m1_synth_1 | M1 | synth | 0.015 / 0.017 / 0.017 | 0.24 | 1.22 % | OK |
| pluie_m1_synth_2 | M1 | synth | 0.071 / 0.072 / 0.073 | 0.41 | 0.71 % | OK |
| pluie_m2_sample_1 | M2 modal | sample | 0.043 / 0.042 / 0.031 | 0.38 | 0.56 % | OK |
| pluie_m2_sample_2 | M2 modal | sample | 0.058 / 0.036 / 0.059 | 0.42 | 0.55 % | OK |
| pluie_m2_synth_1 | M2 fm | synth | 0.027 / 0.025 / 0.021 | 0.22 | 0.53 % | OK |
| pluie_m2_synth_2 | M2 fm | synth | 0.052 / 0.052 / 0.055 | 0.32 | 0.54 % | OK |
| silence_m1_sample_1 | M1 | synth | 0.193 / 0.147 / 0.210 | 0.39 | 2.02 % | OK |
| silence_m1_sample_2 | M1 | synth | 0.177 / 0.173 / 0.194 | 0.38 | 1.52 % | OK |
| silence_m1_synth_1 | M1 | synth | 0.130 / 0.156 / 0.168 | 0.37 | 1.42 % | OK |
| silence_m1_synth_2 | M1 | synth | 0.204 / 0.222 / 0.222 | 0.41 | 1.51 % | OK |
| silence_m2_sample_1 | M2 modal | synth | 0.115 / 0.142 / 0.067 | 0.36 | 0.64 % | OK |
| silence_m2_sample_2 | M2 fm | synth | 0.124 / 0.115 / 0.124 | 0.28 | 1.04 % | OK |
| silence_m2_synth_1 | M2 fm | synth | 0.109 / 0.118 / 0.088 | 0.27 | 0.80 % | OK |
| silence_m2_synth_2 | M2 modal | synth | 0.155 / 0.183 / 0.123 | 0.44 | 0.78 % | OK |
| sonnette_m1_sample_1 | M1 | sample | 0.075 / 0.081 / 0.036 | 0.36 | 1.15 % | OK |
| sonnette_m1_sample_2 | M1 | sample | 0.100 / 0.085 / 0.044 | 0.37 | 1.25 % | OK |
| sonnette_m1_synth_1 | M1 | synth | 0.063 / 0.060 / 0.037 | 0.25 | 1.06 % | OK |
| sonnette_m1_synth_2 | M1 | synth | 0.121 / 0.118 / 0.091 | 0.37 | 1.33 % | OK |
| sonnette_m2_sample_1 | M2 modal | sample | 0.151 / 0.148 / 0.101 | 0.47 | 0.84 % | OK |
| sonnette_m2_sample_2 | M2 modal | sample | 0.141 / 0.119 / 0.078 | 0.45 | 0.91 % | OK |
| sonnette_m2_synth_1 | M2 fm | synth | 0.061 / 0.055 / 0.030 | 0.21 | 0.88 % | OK |
| sonnette_m2_synth_2 | M2 modal | synth | 0.116 / 0.120 / 0.047 | 0.45 | 0.86 % | OK |

Pire charge processeur (un cœur, 3 notes successives + effets) : 2.02 %

## Polyphonie
- [OK] accord de 10 notes : 8 voix actives (max 8), crête 0.56
- [OK] deux instances : ID différents (compteur protégé)
- [OK] même nom : suffixe _b, jamais d'écrasement
- [OK] preset verrouillé : jamais archivé
- [OK] archivage dans _archive/ (récupérable)
- [OK] compteur d'utilisation
- [OK] sample disparu : preset marqué orphelin
- [OK] projet sauvegardé puis rechargé : même preset
- [OK] index.json unique

**Tous les tests sont OK.**

## Hôte VST3 (pluginval, niveau 5)

- [OK] chargement, état sauvegardé/rechargé, plusieurs fréquences et tailles de bloc, ouverture de l'interface
