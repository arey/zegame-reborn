# ZeGame Reborn : guide de reprise

Portage de [ZeGame v1.75](https://github.com/arey/zegame) (1998-2001, Windows, DirectX 6) sur macOS, Windows, Linux, Android et navigateur, en **C++20 + SDL3 + CMake**. Le jeu doit rester le même : on remplace la plateforme, pas la logique de jeu. Compilation, options et touches : voir le [README](README.md).

## Où trouver quoi

| Dossier | Contenu |
|---|---|
| `engine/` | Code d'origine du jeu. Changements limités, pas de reformatage, commentaires et noms d'origine gardés. |
| `platform/sdl3/` | Nouvelle implémentation des interfaces d'origine (`DDlib.h`, `DIlib.h`, `DSLib.h`...). |
| `compat/` | Types Win32, `CString`, lecture binaire, accès aux fichiers. |
| `game/`, `web/`, `cmake/` | Programme principal, page du navigateur, compilation. |
| `cmake/Package.cmake`, `game/package/` | Paquets pour les joueurs (`.dmg`, `.zip`, AppImage), publiés avec l'APK par `.github/workflows/release.yml` quand un tag `v*` est poussé. |
| `editor/` | Éditeur de cartes (`zegame-editor`). `MapDocument`, `MapFile`, `MapChecks`, `MapExchange`, `LevelLibrary` et `TileCatalog` ne dépendent ni de la fenêtre ni des variables globales du moteur ; `MapScene` donne l'ordre d'affichage, comparé à celui du jeu par les tests ; `EditorWindow` est la fenêtre (Dear ImGui), et `WebPage` son lien avec la page `web/editeur.html` dans le navigateur. Règles de placement de `sources/MapEditor`, dans le dépôt d'origine. |
| `tests/`, `tools/zgpak/` | Tests Catch2, outil pour les archives `.zgp`. |
| `tools/video/` | Vidéo de présentation, filmée et montée par des scripts : [mode d'emploi](tools/video/README.md). |
| `legacy/` | Archive de référence du code remplacé. Lecture seule, jamais compilée. |
| `android/` | Application Android : projet Gradle autour du même code. |

## Différences avec le jeu d'origine

| Sujet | v1.75 | Reborn |
|---|---|---|
| Affichage | DirectDraw et Direct3D, 16 bits, assembleur x86 | Rendu logiciel 32 bits `XRGB8888` en C++. La couleur transparente se compare toujours en 5:6:5. |
| Image | 4:3 | 16:9 par défaut, 4:3 en option, hauteur 480 ou 540 |
| Son | DirectSound et mpglib | miniaudio ; `Muzic` et `MusicVolume` de `ZeGame.ini` sont pris en compte |
| Contrôles | DirectInput | SDL3, touches et manette modifiables. X frappe aussi ; dans le navigateur, X seul (Ctrl+W ferme l'onglet), et commandes tactiles sur téléphone et tablette (`web/touch.js` dans le navigateur, `platform/sdl3/TouchControls.cpp` sur Android, à garder semblables). |
| Échap | Quitte le jeu | Ouvre un menu (options, carte, éditeur, touches, quitter) |
| Alt gauche | Marche lente | Marche lente et change d'arme, comme l'annonçait l'aide |
| Carte | Choisie au lancement | Peut aussi être changée depuis le menu |
| Ogres | Immobiles : depuis la v1.70, rien ne déclenche leur script `OgreKiSeBallade` | Se promènent au hasard, comme dans les sources de la v1.62, sans sortir de la carte |
| Tir | Fait seulement du bruit depuis la v1.70 | Touche le personnage ou l'objet juste devant soi, comme en v1.62, avec les dégâts des autres armes |
| Attaque au contact | Bloquée tant que la touche reste enfoncée, si le héros vient de buter contre un personnage ou si un ogre le bouscule | Part normalement, avec toutes les armes |
| Corps d'un ogre mort | Barre le passage jusqu'à sa disparition, environ 17 secondes | Se traverse, et ne protège plus des coups l'ogre vivant à côté |
| Ogres sortis de certains vases | Sans script : tués, ils restent debout pour toujours | Tombent et disparaissent comme les autres, et se promènent |
| Table piégée de `Milia.niv` | 3 ogres de plus toutes les 3 secondes tant qu'on reste à côté | 3 ogres, une seule fois |
| Combat | À sens unique : rien ne lance le coup de l'ogre, déjà dessiné, et le héros ne perd jamais de vie | Un ogre frappé riposte (10 à 20 points sur 100) et suit le héros sur 6 mètres au plus, jusqu'à 5 secondes après le dernier coup (`PersoPNJ::Riposte`). Jauge de vie quand le héros est blessé, voile rouge à chaque coup, vie qui remonte après 5 secondes de répit. |
| Mort du héros | Touche K, sans indication | Aussi sous les coups des ogres. Le jeu propose de revivre : K, Utiliser, ou un bouton sur téléphone |
| Robot invincible de `New.niv` | Tue à chaque coup reçu, alors que son script annonce une fois sur 3 | Une fois sur 3 |
| Quitter le contact d'un ogre | Impossible tant qu'il marche | Toujours possible |
| Vent et second bruit d'épée | Muets : `SoundFiles.ini` les nomme mal | Joués |
| Balance des bruitages | Penche seulement à gauche : à droite du héros, le calcul échoue | Suit la position du bruit à l'écran, à gauche comme à droite |
| Cailloux et petits champignons | Le héros ne les contourne que vers la droite ou le bas de l'écran ; dans l'autre sens, il les traverse ou reste bloqué | Il glisse des deux côtés, dans les huit directions |
| Barrières, murs et menhirs | Cachent le héros placé devant leur partie haute ; un pan de mur de `maison2` n'est pas dessiné | Dessinés case par case, dans le bon ordre et en entier |
| Cadence | Boucle liée à l'affichage | Logique à pas fixe de 33 Hz, affichage au rythme de l'écran |
| Réglages | `ZeGame.ini` du jeu | Copie dans le dossier des préférences du joueur |
| Fenêtre de démarrage, multijoueur, éditeurs | Présents | Absents (`ZG_MULTIPLAYER=OFF`), sauf l'éditeur de cartes |
| Zones et scripts d'une carte | Identifiants et numéros à choisir | L'éditeur choisit les identifiants (`MapDocument`) et propose les scripts par leur effet (`editor/Scripts.cpp`, à compléter avec `World/GameScripts.id`). `MapChecks` signale ce qui ne marcherait pas |
| Zone ou script qui cite un objet absent | Plante | Sans effet |
| Cartes du joueur | Dans `Levels` | Aussi dans `Levels` du dossier des préférences, où l'éditeur les enregistre. Il ne modifie jamais les cartes du jeu. Dans le navigateur, elles ont leur propre stockage (`web/maps.js`), où seul l'éditeur écrit : le navigateur enregistre un dossier entier, et un onglet du jeu ouvert avant effacerait les cartes plus récentes. |
| Départ du héros et personnages | Écrits dans le code et dans `NewLevelScenario.zfs`, les mêmes sur toutes les cartes | Inchangés sur les cartes du jeu. Une carte du joueur a les siens, dans un `.ini` à côté du `.niv` (`compat/map_characters.h`), et aucun autre. |
| Petites cartes | Plantent : les ogres créés hors de la carte y cherchent leur chemin | Jouables |
| Liste des décors d'une carte (`.LiL`) | Remplie à la main dans l'éditeur | Tenue par l'éditeur à l'enregistrement, d'après les objets de la carte |

Corrections du code d'origine : débordements mémoire (sortie de carte, recherche de chemin, défilement, noms de sons), fuites, héros figé par Espace après une pause, sauts sans fin après une touche pressée en l'air, tremblement sans fin du héros qui revit contre un décor, sauts enchaînés qui accéléraient sans fin jusqu'au plantage, scripts de début envoyés au seul premier niveau.

Défauts d'origine gardés : le pavé numérique fait tourner sans avancer, F5 et F6 sont bloquées.

Pour comparer une fonction avec l'original, chercher le même nom de fichier dans `legacy/` ou dans `sources/ZeGame/Sources` du dépôt d'origine. Les sources ont été converties de CP1252/CRLF en UTF-8/LF.

## Règles techniques

1. **Types Win32** : `DWORD` et `LONG` font 32 bits. Jamais `unsigned long`, qui fait 64 bits sur macOS et Linux.
2. **Fichiers binaires** : lire chaque valeur avec `compat/binary_reader.h`, jamais une structure entière avec `fread`.
3. **Accès aux fichiers** : passer par `compat/game_files.h` (casse, `\`, archives `.zgp`). Ne pas appeler `fopen` directement.
4. **Textes** : sources en UTF-8, données du jeu en CP1252, converties à la lecture. Ne pas modifier les données.
5. **Données du jeu** : jamais dans Git. `scripts/fetch-assets.sh` les télécharge ; leurs droits sont dans [NOTICE.md](NOTICE.md). Seules exceptions, les images de la page d'accueil (`web/images/`), du README (`docs/images/`) et du mode d'emploi de l'éditeur (`editor/images/`).
6. **Positions** : celles du monde valent la case × 0,60 (`WorldModel.SQR_LENGTH`).
7. **Navigateur** : pas de threads, pour rester publiable sur un hébergement statique.
8. **Android** : la version de SDL3 est à la fois dans `cmake/Dependencies.cmake`, `scripts/fetch-sdl-android.sh` et `android/app/build.gradle`. Un fichier de l'APK ne s'ouvre pas avec `fopen` : `AndroidData.cpp` copie les données au premier lancement.
9. **Nouveau fichier source** : commencer par `SPDX-License-Identifier: GPL-3.0-or-later`.

## Reprendre le développement

1. `./scripts/fetch-assets.sh`, puis compiler et tester avec le preset du système (`macos`, `linux`, `windows-msvc`), par exemple `cmake --preset macos && cmake --build --preset macos && ctest --preset macos`.
2. Pour un changement de mémoire ou de chargement, relancer les tests avec `macos-asan` ou `linux-headless-asan`.
3. `tests/test_golden.cpp` compare des images de référence : si elles changent, vérifier d'abord que c'est voulu.
4. Un écart volontaire avec le jeu d'origine s'ajoute au tableau ci-dessus.

Reste à faire : essai du jeu sur un vrai Windows, essais du navigateur sur Safari (iPhone compris) et Firefox.
