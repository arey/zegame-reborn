# ZeGame Reborn

Renaissance multiplateforme (macOS, Windows, Linux) de **ZeGame v1.75**, un jeu de rôle en 3D isométrique développé entre 1998 et 2001 en C++ et assembleur x86. Le portage vise un jeu iso-fonctionnel en **C++20 + SDL3 + CMake**, sans DirectX, sans MFC et sans assembleur.

- Jeu d'origine : <https://github.com/arey/zegame>
- Référence visuelle : [vidéo du jeu d'origine](https://www.youtube.com/watch?v=GshG8zWdSPc)
- Avancement : [docs/ROADMAP.md](docs/ROADMAP.md)

> **État : S4 terminée.** Le jeu s'affiche en temps réel, en 16:9 ou en 4:3, mais il n'est pas encore jouable : le clavier et la manette arrivent avec S5.

## Organisation du dépôt

| Dossier | Contenu | État |
|---|---|---|
| `engine/` | Moteur et logique de jeu d'origine | Compile |
| `game/` | Exécutable ZeGame et icônes | Fenêtre et boucle de jeu |
| `legacy/` | DirectX, MFC, assembleur, multijoueur et éditeurs d'origine, jamais compilés | Archivé |
| `docs/` | Feuille de route, décisions, découpage en sessions | À jour |
| `scripts/` | Récupération des données du jeu | À jour |
| `compat/` | Compatibilité Win32 et `CString` | En place |
| `platform/sdl3/` | Vidéo, audio, contrôles et fichiers avec SDL3 | Commencé |
| `tools/zgpak/` | Outil en ligne de commande pour les archives `.zgp` | En place |
| `tests/` | Tests Catch2, dont le chargement de toutes les données | En place |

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

## Compiler

```bash
cmake --preset macos
cmake --build --preset macos
ctest --preset macos
```

## Lancer

Depuis la racine du dépôt, pour que le jeu trouve `assets/` :

```bash
./build/macos/game/zegame            # plein écran, comme le demande ZeGame.ini
./build/macos/game/zegame --windowed --demo   # dans une fenêtre, le héros se promène seul
```

`Alt+Entrée` ou `F11` bascule le plein écran. `zegame --help` liste les autres options (`--4-3`, `--height 540`, `--level big.niv`...). Dans `ZeGame.ini`, section `[Options]`, `Ratio=4:3` et `Height=540` font de même.

## Licence

Le code est sous [GPL-3.0-or-later](LICENSE). Les graphismes de Joël « Jojotonic » Mouclier et les musiques de Guy-Roger Duvert restent leur propriété : voir [NOTICE.md](NOTICE.md).
