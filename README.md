# ZeGame Reborn

Renaissance multiplateforme (macOS, Windows, Linux) de **ZeGame v1.75**, un jeu de rôle en 3D isométrique développé entre 1998 et 2001 en C++ et assembleur x86. Le portage vise un jeu iso-fonctionnel en **C++20 + SDL3 + CMake**, sans DirectX, sans MFC et sans assembleur.

- Jeu d'origine : <https://github.com/arey/zegame>
- Référence visuelle : [vidéo du jeu d'origine](https://www.youtube.com/watch?v=GshG8zWdSPc)
- Avancement : [docs/ROADMAP.md](docs/ROADMAP.md)

> **État : S5 terminée.** Le jeu est jouable au clavier et à la manette, avec le son. Reste à le valider face à l'original (S7) et à préparer les paquets (S8).

## Organisation du dépôt

| Dossier | Contenu | État |
|---|---|---|
| `engine/` | Moteur et logique de jeu d'origine | Compile |
| `game/` | Exécutable ZeGame et icônes | Jouable |
| `legacy/` | DirectX, MFC, assembleur, multijoueur et éditeurs d'origine, jamais compilés | Archivé |
| `docs/` | Feuille de route, décisions, découpage en sessions | À jour |
| `scripts/` | Récupération des données du jeu | À jour |
| `compat/` | Compatibilité Win32 et `CString` | En place |
| `platform/sdl3/` | Vidéo, audio, contrôles, menus et fichiers avec SDL3 | En place |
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

`zegame --help` liste les autres options (`--4-3`, `--height 540`, `--level big.niv`...).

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

Sur Mac, les touches F1 à F12 demandent `fn`, et `Ctrl` + flèches change de bureau (Mission Control) : frappez avec X, ou changez la touche dans le menu.

Les réglages sont écrits dans un `ZeGame.ini` du dossier des préférences (`~/Library/Application Support/arey/ZeGame/` sur Mac), sections `[Options]`, `[Audio]`, `[Keys]` et `[Gamepad]`. Le supprimer rétablit les réglages d'origine.

## Licence

Le code est sous [GPL-3.0-or-later](LICENSE). Les graphismes de Joël « Jojotonic » Mouclier et les musiques de Guy-Roger Duvert restent leur propriété : voir [NOTICE.md](NOTICE.md).
