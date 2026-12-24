# ZeGame Reborn : consignes pour les agents

Objectif de la phase 1 : porter ZeGame v1.75 à l'identique sur macOS (arm64 et x86_64), Windows et Linux, en **C++20 + SDL3 + CMake**, sans DirectX, MFC ni assembleur. Le multijoueur (`ZG_MULTIPLAYER=OFF`) et les éditeurs sont hors du build.

## Architecture

- `engine/` : code C++ d'origine. Garder les interfaces `TDirectScreen`, `DDSurface`, `TDirectInput`, `TDirectSound`, etc. et limiter les modifications de la logique de jeu. Ne pas reformater.
- `platform/sdl3/` : nouvelles implémentations SDL3 (rendu logiciel, audio miniaudio, contrôles, overlays Dear ImGui, fichiers).
- `compat/` : `win32_compat.h` et shim `CString`.
- `game/` : exécutable.
- `tools/zgpak/` : outil en ligne de commande pour les `.zgp` (`list`, `extract`).
- `tests/` : tests Catch2 v3.
- `legacy/` : **lecture seule**. Archive de référence (`DDLibAsm.cpp`, `D3DLib.cpp`, `DSLib.cpp`, `PakBuilder.cpp`...). Ne jamais la compiler ni la modifier.

Le dépôt d'origine `arey/zegame` ne doit jamais être modifié.

## Garde-fous techniques

1. **Types Win32** : `DWORD` = `uint32_t`, `LONG` = `int32_t`, `WORD` = `uint16_t`, `BYTE` = `uint8_t`. Jamais `unsigned long`, qui fait 8 octets sur macOS et Linux. Garder `static_assert(sizeof(DWORD) == 4)`.
2. **Fichiers binaires** : lecteurs explicites little-endian (`compat/binary_reader.h`), pas de `fread` de structs contenant pointeurs, `bool` ou padding. Attention à `Trapeze` : 72 octets sous Borland, 76 sous MSVC.
3. **Encodage** : code source en UTF-8 et LF. Les textes des données (`.ini`, `.zfs`, `.niv`, `.zgp`) sont en CP1252 : les convertir en UTF-8 à la lecture, sans modifier les fichiers.
4. **Fichiers et chemins** : passer par `compat/game_files.h`. `\` devient `/`, résolution insensible à la casse, sur disque et dans les `.zgp`. Données lues dans `./assets` ou `SDL_GetBasePath()`, configuration écrite dans `SDL_GetPrefPath("arey", "ZeGame")`.
5. **Rendu et boucle** : framebuffer logiciel 32 bits `XRGB8888`, color key conservé exactement, 16:9 par défaut (hauteur 480 ou 540, 4:3 en option), `SDL_SCALEMODE_PIXELART`, plein écran sans bordure. Callbacks `SDL_AppInit/Iterate/Event/Quit`, logique à pas fixe de 33 Hz et VSync.

## Travailler par session (S0 à S8)

1. Lire [docs/ROADMAP.md](docs/ROADMAP.md) en premier. Le détail est dans [docs/DECISIONS.md](docs/DECISIONS.md) et [docs/SESSIONS.md](docs/SESSIONS.md).
2. Récupérer les données si elles manquent : `./scripts/fetch-assets.sh`.
3. À partir de S1, vérifier : `cmake --preset macos && cmake --build --preset macos && ctest --preset macos --output-on-failure` (preset `linux` sous Linux, `macos-asan` pour les sanitizers).
4. Commencer chaque nouveau fichier source par `SPDX-License-Identifier: GPL-3.0-or-later`.
5. Terminer avec un build et des tests verts, cocher la session dans la feuille de route avec 2 ou 3 notes de passation, puis commiter.
