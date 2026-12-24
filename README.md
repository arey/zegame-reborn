# ZeGame Reborn

Renaissance multiplateforme (macOS, Windows, Linux) de **ZeGame v1.75**, un jeu de rôle en 3D isométrique développé entre 1998 et 2001 en C++ et assembleur x86. Le portage vise un jeu iso-fonctionnel en **C++20 + SDL3 + CMake**, sans DirectX, sans MFC et sans assembleur.

- Jeu d'origine : <https://github.com/arey/zegame>
- Référence visuelle : [vidéo du jeu d'origine](https://www.youtube.com/watch?v=GshG8zWdSPc)
- Avancement : [docs/ROADMAP.md](docs/ROADMAP.md)

> **État : S0 terminée.** Les sources sont importées, mais rien ne compile encore. Le build CMake arrive avec S1.

## Organisation du dépôt

| Dossier | Contenu | État |
|---|---|---|
| `engine/` | Moteur et logique de jeu d'origine | Importé |
| `game/` | Exécutable ZeGame et icônes | Icônes seulement |
| `legacy/` | DirectX, MFC, assembleur, multijoueur et éditeurs d'origine, jamais compilés | Archivé |
| `docs/` | Feuille de route, décisions, découpage en sessions | À jour |
| `scripts/` | Récupération des données du jeu | À jour |
| `compat/` | Compatibilité Win32 et `CString` | Prévu en S1 |
| `platform/sdl3/` | Vidéo, audio, contrôles et fichiers avec SDL3 | Prévu à partir de S1 |
| `tools/zgpak/` | Outil en ligne de commande pour les archives `.zgp` | Prévu en S2 |
| `tests/` | Tests Catch2 | Prévu à partir de S1 |

## Données du jeu

```bash
./scripts/fetch-assets.sh
```

Le script télécharge les données de la v1.75 dans `assets/`, qui n'est pas versionné.

## Compiler (à partir de S1)

```bash
cmake --preset macos
cmake --build --preset macos
ctest --preset macos
```

## Licence

Le code est sous [GPL-3.0-or-later](LICENSE). Les graphismes de Joël « Jojotonic » Mouclier et les musiques de Guy-Roger Duvert restent leur propriété : voir [NOTICE.md](NOTICE.md).
