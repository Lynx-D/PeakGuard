# PeakGuard

Free open-source Windows VST3 brickwall limiter for Elgato Wave Link.

PeakGuard is a free and open-source lookahead brickwall limiter, shipped as a native VST3 plugin for Windows x64. It is built to load inside Elgato Wave Link 3 and in any other VST3 host. The sidechain measures true peak with 4× oversampling. The audio path itself is only a delay and a gain that never goes above 1, so a signal that stays under the ceiling is sample-identical to the delayed input. There is no input gain, no output gain, no makeup gain, and no loudness normalization.

The output ceiling runs from −40 dBFS to 0 dBFS, in 0.01 dB steps, and defaults to −23 dBFS. Lookahead, attack, and release are chosen together from four presets: Transparent, Smooth, Voice, and Fast. Stereo channels are linked. The plugin reports its latency to the host.

License: [GNU AGPL-3.0](LICENSE). PeakGuard links [JUCE 9](https://github.com/juce-framework/JUCE) under that license. Redistributing a build means redistributing the matching source under the AGPL-3.0.

## Download

Windows x64 VST3 builds are attached to the [GitHub Releases](https://github.com/Lynx-D/PeakGuard/releases/latest). The plugin needs the Visual C++ 2015–2022 redistributable (`VCRUNTIME140.dll`, `MSVCP140.dll`), which is already present on a machine with a current Windows desktop runtime.

Copy the `PeakGuard.vst3` bundle to either folder, then fully quit and reopen the host:

- `%LOCALAPPDATA%\Programs\Common\VST3\`
- `C:\Program Files\Common Files\VST3\` (administrator rights)

## Français

Limiteur brickwall VST3 gratuit et open source pour Windows, prévu pour Elgato Wave Link 3. Il se charge aussi dans les autres hôtes VST3. Le format publié est VST3, Windows x64.

Le plafond de sortie se règle de -40 dBFS à 0 dBFS. La valeur par défaut est -23 dBFS. Un signal dont le niveau reste sous ce plafond n’est pas modifié, à part le retard annoncé à l’hôte. Un signal qui le dépasse est atténué. Le plugin n’ajoute ni gain d’entrée, ni gain de sortie, ni normalisation.

## Comportement

| Réglage | Valeur |
| --- | --- |
| Plafond | -40 à 0 dBFS, défaut -23 dBFS, pas de 0,01 dB |
| Preset | Transparent, Smooth, Voice ou Fast |
| Détection | crête réelle par interpolation linéaire 4x |
| Coude | dur |
| Canaux | mono ou stéréo, limitation liée |
| Marge en limitation | 0,2 dB sous le plafond demandé |

Le plafond reste indépendant. L’anticipation, l’attaque et le retour changent ensemble selon le preset :

| Preset | Anticipation | Attaque | Retour |
| --- | --- | --- | --- |
| Transparent | 5 ms | 0,8 ms | 200 ms |
| Smooth | 8 ms | 1,2 ms | 350 ms |
| Voice | 4 ms | 0,6 ms | 120 ms |
| Fast | 2 ms | 0,3 ms | 50 ms |

Transparent est le preset par défaut. Le retour est exponentiel en décibels. L’attaque est lissée en décibels, assez rapide pour que la crête soit déjà ramenée quand elle sort du retard.

Le chemin audio est un retard entier suivi d’une multiplication par un gain inférieur ou égal à 1. Tant que le détecteur reste sous le plafond, ce gain vaut exactement 1 : les échantillons de sortie sont ceux de l’entrée, décalés du retard. La détection 4x sert à voir les crêtes entre échantillons. Elle ne colore pas le signal tant qu’elle ne demande pas de réduction.

Le retard annoncé à l’hôte est l’anticipation du preset plus 16 échantillons de délai du filtre de détection. À 48 kHz, Transparent fait 256 échantillons, soit 5,33 ms. Changer de preset met à jour ce retard. Le retour se fait en décibels, pas en gain linéaire, pour éviter qu’une crête fasse remonter le volume d’un coup.

Quand le limiteur agit, il vise 0,2 dB sous le plafond. Cette marge couvre le reste d’erreur du filtre 4x et de l’attaque. Ce n’est pas un mesureur certifié ITU-R BS.1770. Les tests comparent la sortie à un interpolateur 16x indépendant.

## Interface

L’éditeur JUCE natif fait 400×300 pixels. Wave Link doit l’afficher dans sa fenêtre d’effet. Il contient le titre, les quatre presets, le curseur de plafond, la valeur en dBFS, le crête d’entrée, la réduction de gain et son bargraphe. Un double-clic sur le curseur rappelle -23 dBFS.

Le plafond et le preset sont enregistrés avec `AudioProcessorValueTreeState` et restaurés au rechargement de l’hôte.

## Compilation

Prérequis, testés sur cette machine :

- Windows 10 ou 11, x64
- CMake 3.22 ou plus récent
- Ninja
- Git
- Visual Studio 2022 Build Tools, workload « Desktop development with C++ », et un Windows SDK

Depuis la racine du projet :

```powershell
.\build.ps1
```

Le script charge `vcvars64.bat`, configure un build Release Ninja, compile, puis lance les tests. Ninja n’hérite pas de l’environnement MSVC tout seul : sans `vcvars64.bat`, la bibliothèque standard est introuvable.

Commandes équivalentes :

```bat
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\PeakGuardTests.exe --reporter compact
```

Le binaire est produit ici :

`build\PeakGuard_artefacts\Release\VST3\PeakGuard.vst3`

Formats générés : VST3 uniquement. Le chargeur de manifeste VST3 doit pouvoir charger le plugin juste après l’édition des liens. C’est ce qui écrit `Contents\Resources\moduleinfo.json`.

Le plugin dépend du redistribuable Visual C++ 2015-2022 (`VCRUNTIME140.dll`, `MSVCP140.dll`). Il est installé avec les Build Tools.

## Installation

Wave Link 3 charge le dossier VST3 de l’utilisateur, sans droits administrateur :

`%LOCALAPPDATA%\Programs\Common\VST3\PeakGuard.vst3`

Le dossier commun fonctionne aussi, depuis un terminal élevé :

```powershell
Copy-Item -LiteralPath ".\build\PeakGuard_artefacts\Release\VST3\PeakGuard.vst3" -Destination "C:\Program Files\Common Files\VST3\PeakGuard.vst3" -Recurse -Force
```

Quitter Wave Link complètement, puis le rouvrir, pour qu’il relise le bundle. Un changement de preset modifie le retard annoncé à l’hôte.

## Vérification dans Wave Link 3

PeakGuard a été chargé dans Elgato Wave Link 3 sur Windows x64, depuis le dossier VST3 utilisateur. L’éditeur natif s’ouvre dans la fenêtre d’effet de Wave Link.

Pour le vérifier sur une autre machine :

1. Copier `PeakGuard.vst3` dans `%LOCALAPPDATA%\Programs\Common\VST3\`, ou dans `C:\Program Files\Common Files\VST3\`.
2. Redémarrer Wave Link 3.
3. Ajouter PeakGuard sur un canal.
4. Ouvrir l’interface depuis Wave Link.
5. Baisser le plafond et vérifier que la réduction de gain réagit au signal.
6. Vérifier qu’un signal déjà sous le plafond ne baisse pas de niveau.
7. Fermer Wave Link, le rouvrir, et vérifier que le plafond et le preset sont restaurés.

## Tests automatiques

Catch2 couvre :

- signal sous le plafond, identique à l’entrée retardée
- signal exactement au plafond
- signal au-dessus du plafond
- pleine échelle
- stéréo liée et mono
- 44,1 kHz, 48 kHz, 96 kHz et 192 kHz
- tailles de bloc 1, 32, 64, 127, 513 et 2048
- transitoire bref, attaque et retour
- retard d’anticipation
- sauvegarde, rappel et rejet d’un état invalide
- crête réelle, mesurée par un interpolateur 16x distinct du détecteur 4x

Dernière exécution : 30 scénarios, 144401 assertions, tous passés.

## Limites connues

- La détection 4x avec 0,2 dB de marge n’est pas une conformité true-peak absolue.
- Un front numérique très raide, même si les échantillons suivants sont au plafond, peut dépasser entre les échantillons. Le limiteur l’atténue, puis le gain revient selon le retour du preset, de 50 ms à 350 ms.
- Le chemin audio n’est pas suréchantillonné. Le gain varie assez lentement pour limiter les produits de modulation, mais un limiteur 4x pleine bande serait un autre compromis, et il ne garderait pas les échantillons strictement identiques sous le plafond.
