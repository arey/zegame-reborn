# ZeGame Reborn

Renaissance multiplateforme (macOS, Windows, Linux, Android) de **ZeGame v1.75**, un jeu de rôle en 3D isométrique développé entre 1998 et 2001 en C++ et assembleur x86. Le portage vise un jeu iso-fonctionnel en **C++20 + SDL3 + CMake**, sans DirectX, sans MFC et sans assembleur.

![Le héros au départ de l'aventure, entre la locomotive, les nains et le moine](docs/images/depart.webp)

<table>
  <tr>
    <td width="52.6%"><img src="docs/images/combat.webp" alt="Le héros frappe un ogre dans la mine"></td>
    <td width="47.4%"><img src="editor/images/editeur.webp" alt="Une carte ouverte dans l'éditeur, avec le choix des personnages"></td>
  </tr>
  <tr>
    <td align="center">Un combat contre les ogres</td>
    <td align="center"><a href="editor/README.md">L'éditeur de cartes</a></td>
  </tr>
</table>

- Vidéo de présentation : [en français](https://www.youtube.com/watch?v=w2GoGBSNrMU), [en anglais](https://www.youtube.com/watch?v=sCzX8ktiyTU)
- Jeu d'origine : <https://github.com/arey/zegame>
- Référence visuelle : [vidéo du jeu d'origine](https://www.youtube.com/watch?v=GshG8zWdSPc)

## Télécharger le jeu

La [dernière release](https://github.com/arey/zegame-reborn/releases/latest) contient le jeu prêt à lancer, avec ses données : `.dmg` pour macOS, `.zip` pour Windows, AppImage pour Linux, `.apk` pour Android. Il se joue aussi [dans le navigateur](https://arey.github.io/zegame-reborn/). La suite de ce document concerne la compilation.

## Organisation du dépôt

| Dossier | Contenu | État |
|---|---|---|
| `engine/` | Moteur et logique de jeu d'origine | Compile |
| `game/` | Exécutable ZeGame et icônes | Jouable |
| `legacy/` | DirectX, MFC, assembleur, multijoueur et éditeurs d'origine, jamais compilés | Archivé |
| `scripts/` | Récupération des données du jeu et de SDL3 pour Android | À jour |
| `android/` | Application Android (Gradle) | Jouable |
| `compat/` | Compatibilité Win32 et `CString` | En place |
| `platform/sdl3/` | Vidéo, audio, contrôles, menus et fichiers avec SDL3 | En place |
| `editor/` | Éditeur de cartes, `zegame-editor` | En place |
| `tools/zgpak/` | Outil en ligne de commande pour les archives `.zgp` | En place |
| `tests/` | Tests Catch2, dont le chargement de toutes les données | En place |
| `docs/images/` | Captures du jeu affichées dans ce README | À jour |

## Données du jeu

```bash
./scripts/fetch-assets.sh
```

Le script télécharge les données de la v1.75 dans `assets/`, qui n'est pas versionné. Les tests sur ces données sont ignorés tant qu'elles manquent.

L'outil `zgpak`, compilé avec le jeu, liste ou extrait le contenu des archives :

```bash
build/macos/tools/zgpak/zgpak list assets/PakWorld.zgp
build/macos/tools/zgpak/zgpak extract assets/PakWorld.zgp /tmp/PakWorld
```

## Prérequis

- **CMake 3.25** ou plus récent.
- Un compilateur **C++20** :
  - macOS : les outils en ligne de commande d'Xcode (`xcode-select --install`), puis CMake avec `brew install cmake` ;
  - Linux : GCC (voir les paquets ci-dessous) ;
  - Windows : Visual Studio 2022 avec « Développement Desktop en C++ », et [Git pour Windows](https://gitforwindows.org/) pour lancer le script des données dans Git Bash.
- `curl`, utilisé par `scripts/fetch-assets.sh`.
- Une connexion Internet à la première configuration : CMake télécharge miniaudio, Dear ImGui, ainsi que SDL3 et Catch2 s'ils ne sont pas installés.

Sur Debian ou Ubuntu, les paquets nécessaires pour compiler SDL3 avec la fenêtre et le son :

```bash
sudo apt-get install build-essential cmake pkg-config curl \
  libasound2-dev libpulse-dev libpipewire-0.3-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
  libxkbcommon-dev libwayland-dev libdecor-0-dev libdrm-dev libgbm-dev \
  libgl1-mesa-dev libegl1-mesa-dev libdbus-1-dev libudev-dev
```

## Compiler

Depuis la racine du dépôt, récupérer les données du jeu (une seule fois), puis configurer et compiler :

```bash
./scripts/fetch-assets.sh

# macOS
cmake --preset macos
cmake --build --preset macos

# Linux
cmake --preset linux
cmake --build --preset linux

# Windows (les deux commandes cmake fonctionnent dans PowerShell)
cmake --preset windows-msvc
cmake --build --preset windows-msvc
```

La première compilation est la plus longue, car elle construit aussi les bibliothèques téléchargées. Pour lancer les tests : `ctest --preset macos` (ou `linux`, `windows-msvc`).

À chaque pull request, `.github/workflows/build.yml` compile et teste le jeu sur les trois systèmes.

### Paquets et releases

Chaque paquet se fabrique sur son propre système, après `./scripts/fetch-assets.sh`, et arrive dans `build/package-*/packages/` :

```bash
cmake --workflow --preset package-macos     # .dmg, Apple Silicon et Intel
cmake --workflow --preset package-windows   # .zip, à extraire puis lancer
cmake --workflow --preset package-linux     # AppImage x86-64
```

Pour publier une version :

1. Mettre à jour `VERSION` dans `CMakeLists.txt`, et au besoin `.github/release-notes.md`.
2. Pousser le tag correspondant : `git tag v2.0.0 && git push origin v2.0.0`.

`.github/workflows/release.yml` fabrique alors les trois paquets, démarre le jeu et l'éditeur de cartes depuis chacun, ajoute l'APK Android, puis publie la release. Un tag comme `v2.0.0-rc1` publie une préversion, que la page web ne propose pas. Lancé à la main (« Run workflow ») ou par une pull request, il fabrique les paquets sans rien publier.

Les paquets n'ont pas de signature payante (Apple, Microsoft) : `.github/release-notes.md` explique au joueur comment les ouvrir.

### Version Android

Il faut un JDK 17 ou plus récent et le SDK Android (`ANDROID_HOME`), avec `platforms;android-36`, `build-tools;35.0.0` et `ndk;28.2.13676358`. [Android Studio](https://developer.android.com/studio) installe le tout en ouvrant le dossier `android/`.

```bash
./scripts/fetch-assets.sh
./scripts/fetch-sdl-android.sh     # SDL3 compilé pour Android
cd android && ./gradlew assembleRelease
adb install app/build/outputs/apk/release/app-release.apk
```

L'APK contient les données du jeu, copiées dans le stockage privé de l'application au premier lancement de chaque version. Il fonctionne à partir d'Android 5, sur processeur ARM 64 bits ou x86-64. Le jeu dessine lui-même son joystick et ses boutons (`platform/sdl3/TouchControls.cpp`) ; `zegame --touch` les montre aussi sur un ordinateur.

`.github/workflows/android.yml` fabrique l'APK à chaque pull request qui touche le code, et le garde parmi les fichiers de l'exécution. Il est signé avec une clé de test.

Les APK publiés se signent avec une clé à garder précieusement : Android refuse de mettre à jour une application signée par une autre. La créer une seule fois, puis la confier aux secrets du dépôt :

```bash
keytool -genkeypair -v -keystore ~/zegame.keystore -alias zegame -keyalg RSA -keysize 4096 -validity 10000
base64 < ~/zegame.keystore | gh secret set ZG_KEYSTORE_BASE64 -R arey/zegame-reborn
gh secret set ZG_KEYSTORE_PASSWORD -R arey/zegame-reborn   # demande le mot de passe
```

En local, les variables `ZG_KEYSTORE` (chemin du fichier) et `ZG_KEYSTORE_PASSWORD` font de même.

### Version navigateur

Il faut aussi [Ninja](https://ninja-build.org/) et [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) (essayé avec la 7.0.5), dont `emsdk_env.sh` définit la variable `EMSDK` :

```bash
source /chemin/vers/emsdk/emsdk_env.sh
cmake --preset web
cmake --build --preset web
python3 -m http.server -d build/web/game   # puis ouvrir http://localhost:8000, ou /editeur.html pour l'éditeur de cartes
```

Avec `cmake --preset web -DZG_WEB_SINGLE_FILE=ON`, `build/web/game/index.html` contient tout le jeu et s'ouvre par un double-clic (garder à côté `style.css`, `touch.js`, `images/` et `fonts/`). Seul Chromium a été essayé de façon automatique.

À chaque changement de `main`, `.github/workflows/web.yml` publie cette version sur <https://arey.github.io/zegame-reborn/>, une fois le dépôt public et GitHub Pages réglé sur « GitHub Actions ».

La page d'accueil est dans `web/`. Sur un téléphone ou une tablette, elle s'allège, ne télécharge le jeu qu'à la demande et ajoute un joystick et des boutons tactiles (`web/touch.js`), à utiliser à l'horizontale et en plein écran. Safari sur iPhone n'a pas de plein écran : la page conseille de l'ajouter à l'écran d'accueil. Elle propose les téléchargements de la dernière release GitHub quand il y en a une : le nom de chaque fichier doit contenir `mac`, `win`, `linux` ou `android`.

Dans le navigateur, frapper est sur X seulement : `Ctrl` avec W (sauter) fermerait l'onglet.

## Lancer

Depuis la racine du dépôt, pour que le jeu trouve `assets/` (sinon, indiquer le dossier avec `--data`) :

```bash
./build/macos/game/zegame                            # macOS
./build/linux/game/zegame                            # Linux
./build/windows-msvc/game/RelWithDebInfo/zegame.exe  # Windows
```

Le jeu démarre en plein écran, comme le demande `ZeGame.ini`. Les options utiles :

| Option | Effet |
|---|---|
| `--windowed`, `--fullscreen` | dans une fenêtre ou en plein écran |
| `--level NOM` | niveau à charger (voir ci-dessous) |
| `--start U,V` | case où placer le héros |
| `--demo` | le héros se promène seul |
| `--touch` | joystick et boutons tactiles à l'écran |
| `--4-3` | image 4:3 d'origine |
| `--height 480\|540` | hauteur de l'image du jeu |
| `--data DOSSIER` | dossier des données |
| `--editor [CARTE]` | ouvre l'éditeur de cartes au lieu du jeu |

`zegame --help` affiche la liste complète.

## Changer de carte

Trois cartes sont livrées dans `assets/Levels/` : `New.niv` (celle par défaut), `Milia.niv` et `big.niv`. Pour en changer en cours de partie, ouvrir le menu (Échap, ou Start à la manette) et choisir sous « Carte ». La partie recommence sur la nouvelle carte. Les cartes que vous avez créées sont à la ligne « Vos cartes ». Ce choix n'est pas retenu au lancement suivant.

Pour démarrer directement sur une carte :

```bash
./build/macos/game/zegame --level Milia.niv
./build/macos/game/zegame --level big.niv
```

Pour changer la carte par défaut, modifier cette ligne de `ZeGame.ini` :

```ini
[Game]
DefaultLevel = big.niv
```

Le fichier à modifier est celui du dossier des préférences s'il existe (voir [Réglages](#réglages)), sinon `assets/ZeGame.ini`.

Écrire `New.niv` avec sa majuscule : le jeu s'en sert pour placer le héros à son point de départ sur cette carte.

## Créer une carte

L'éditeur de cartes s'ouvre depuis le menu du jeu (Échap), dans les paquets comme après une compilation, ou directement :

```bash
./build/macos/game/zegame-editor
```

Il existe aussi dans le navigateur, à la page `editeur.html`. Le [mode d'emploi](editor/README.md) explique comment créer une carte, la tester et la donner à quelqu'un.

## Jouer

| Action | Clavier | Manette |
|---|---|---|
| Se déplacer | flèches, pavé numérique | croix, stick gauche |
| Courir | Maj gauche | RB, gâchette droite |
| Marcher lentement | Alt gauche | LB |
| Sauter | W (la touche à droite de Maj gauche) | A |
| Frapper | Ctrl gauche, X | X |
| Utiliser, fouiller | Espace | B |
| Changer d'arme | Alt gauche, ou 1, 2, 3 | Y |
| Aide | F1 | |
| Menu (options, touches, quitter) | Échap | Start |

Les positions des touches sont les mêmes en AZERTY et en QWERTY. `Alt+Entrée` ou `F11` bascule le plein écran.

Sur Android, un joystick et des boutons s'affichent à l'écran, et le bouton Retour ouvre ou ferme le menu.

Sur Mac, les touches F1 à F12 demandent `fn`, et `Ctrl` + flèches change de bureau (Mission Control) : frappez avec X, ou changez la touche dans le menu.

## Réglages

Les réglages faits dans le menu sont écrits dans une copie de `ZeGame.ini`, dans le dossier des préférences :

- macOS : `~/Library/Application Support/arey/ZeGame/`
- Linux : `~/.local/share/arey/ZeGame/`
- Windows : `%APPDATA%\arey\ZeGame\`

Dès qu'elle existe, cette copie remplace `assets/ZeGame.ini`. La supprimer rétablit les réglages d'origine.

## Licence

Le code est sous [GPL-3.0-or-later](LICENSE). Les graphismes de Joël « Jojotonic » Mouclier et les musiques de Guy-Roger Duvert restent leur propriété : voir [NOTICE.md](NOTICE.md).
