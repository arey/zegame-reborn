# ZeGame Reborn : feuille de route

## Avancement

- [x] **S0** : import des sources, UTF-8/LF, licence, `fetch-assets.sh`, `AGENTS.md`
  - `legacy/` garde les fichiers d'interface d'origine ; `engine/` en contient une copie (`DDlib.h`, `D3DLib.h`, `DIlib.h`, `DSLib.h`...) pour que S1 retrouve ses `#include`.
  - Les 31 fiches Borland `.dfm` sont binaires et n'ont pas été converties. `StdAfx.h`, inclus par `ZeNain.h`, n'est que dans `legacy/win32_mfc/` : S1 doit le remplacer par `compat/`.
  - `legacy/` contient du code tiers (mpglib, SDK Microsoft, `httpsocket`), signalé dans `NOTICE.md` : à revoir avant de rendre le dépôt public.
- [x] **S1** : CMake, compatibilité Win32, shim `CString`, compilation sur macOS arm64
  - Tout `engine/` compile et l'exécutable est lié en entier (`WHOLE_ARCHIVE`), mais le jeu ne démarre pas : dans `platform/sdl3/`, les corps vides portent la session qui les remplira (S3 pixels, S4 fenêtre, S5 contrôles et texte, S6 son). `pDDSurf`, `pDDSBack` et `pD3DDevice` restent nuls jusqu'à S3.
  - Pour S2 : les 72 `fread` et `fscanf` non vérifiés sont signalés par GCC (`-Wunused-result`). Dans `ScnScript.cpp`, `isInvalidChar` compare avec `'0x0D'`, toujours faux : les `\r` ne sont pas ignorés, or Windows les retirait en mode texte.
  - Pour S7 : avertissements conservés exprès (variables non initialisées dans `Animall.cpp` et `MapLib.cpp`, `"texte"+ComptLine` hors limites dans `Animall.cpp` et `SpritesLib.cpp`).
- [x] **S2** : lecteurs binaires, chemins insensibles à la casse, `zgpak`, tests sur toutes les données
  - `compat/binary_reader.h` lit chaque valeur en little-endian et `compat/game_files.h` trouve les fichiers (`findDataFile`, `openDataFile`) : ne plus appeler `fopen` ni `fread` directement. `CheminApplication` est vide, tous les chemins partent du dossier des données. Les `.ini` et `.zfs` sont convertis en UTF-8 avec des fins de ligne LF dans `TINILib`.
  - Pour S3 : les tests chargent les 3 niveaux avec `InitPack_StartGame` et `InitPack_StartLevel`, sans surface. `DDReLoadAnyBitmapFromFile` rend la main quand `pDDSurf` est nul, et c'est là que les pixels doivent être copiés. 8 tuiles n'ont pas la taille de leur image (`kResizedTiles` dans `tests/test_assets.cpp`) : la copie doit être bornée aux deux tailles.
  - Pour S6 et S7, défauts des données d'origine, conservés : 2 bruitages mal nommés dans `SoundFiles.ini`, 16 sprites absents à la fin de `HeroJmpEpe1.spi`, une ligne de `VaseKiSeBrise.zfs` sans accolade fermante, 4 objets placés hors des cartes. UBSan signale encore `Singleton.h:58`.
- [x] **S3** : rendu logiciel 32 bits, assembleur et effets Direct3D réécrits en C++
  - `platform/sdl3/SoftwareSurface` porte les pixels XRGB8888 derrière `DDSurface`, et `PixelOps.h` les calculs de couleur. La clé de transparence est comparée à la précision 5:6:5 d'origine, et les ombres gardent la bizarrerie d'origine (dernière ligne visible non dessinée). Les tests écrivent des images de `New.niv` dans `build/<preset>/tests/render/`.
  - Pour S4 : présenter `DS->pDDSBack` (`FlipSurfaces` est encore vide). La taille vient toujours de `SCREEN_WIDTH`/`SCREEN_HEIGHT`, lus dans `ZeGame.ini`. La correction gamma reste à faire.
  - Pour S5 : `TextSurf` est encore vide, et `GameDebug.cpp` passe des couleurs 5:6:5 (`RGBto16`) là où un `COLORREF` est attendu.
- [x] **S4** : fenêtre SDL3, 16:9, HiDPI
  - `game/main.cpp` (main callbacks SDL3) et `platform/sdl3/Video.cpp` affichent le jeu : hauteur 480 ou 540, largeur tirée de la fenêtre (de 4:3 à 12:5), redimensionnable à chaud par `zg::resizeScreen`. Vérifié sous Linux (écran virtuel), pas encore sur un Mac (Retina, plein écran). `ZeGame.ini` `Resolution` est ignoré.
  - Pour S5 : la boucle est cadencée par `SDL_HINT_MAIN_CALLBACK_RATE` (33 Hz, sans VSync, `FlipRefresh->RefreshFixed` désactivé). `main.cpp` traite Alt+Entrée et F11 : retirer le doublon avec `SpecialKeys`, qui appelle `ToggleFullScreenMode` et recharge tout. `zegame --demo` fait bouger le héros sans clavier.
  - Pour S7 : deux débordements mémoire d'origine sont corrigés (recherche de chemin dans `FPath.cpp`, défilement vers le haut dans `MapLib.cpp`). Quelques pixels de sol qui se chevauchent dépendent du découpage en blocs, donc de la taille d'écran.
- [x] **S5** : boucle à 33 Hz, contrôles, Dear ImGui
  - `platform/sdl3/Input` lie les touches (positions physiques) et la manette à des actions, que `DIlib.cpp` traduit dans les variables d'origine. `Settings` écrit les choix du joueur dans le `ZeGame.ini` du dossier des préférences, `Overlay` affiche l'aide, les textes du moteur et le menu (Échap). La logique tourne à pas fixe (`FixedStep`), l'affichage suit l'écran.
  - Écarts avec l'original : Alt gauche change d'arme (comme l'annonçait l'aide, mais pas le clavier d'origine) en plus de ralentir la marche, X frappe aussi, Échap ouvre le menu au lieu de quitter. F5 et F6 restent bloquées comme dans la version distribuée.
  - Vérifié sous Linux par les tests seulement (événements simulés, écran virtuel). À essayer sur un Mac : clavier AZERTY, touches fn, manette et vibration, Retina, plein écran, VSync. Pour S7 : UBSan signale toujours `Singleton.h:58`.
- [x] **S6** : audio miniaudio (possible en parallèle dès la fin de S2)
  - `platform/sdl3/DSLib.cpp` remplace DirectSound et mpglib ; `compat/audio_output.h` choisit la sortie (`Output::Manual` mixe en mémoire pour les tests). Le son s'entendra quand le jeu démarrera : `InitPack_StartGame` et `MainLoop` l'appellent déjà. Pas encore écouté sur un vrai périphérique.
  - `Muzic` et `MusicVolume` de `ZeGame.ini`, ignorés par l'original, sont pris en compte. Comme dans l'original, seules les sources à gauche du héros sont déportées en stéréo, et 2 bruitages mal nommés restent muets. `Sound\Sword Clashes 1.mp3` (du MP3 dans un en-tête RIFF, jamais chargé par le jeu) n'est pas lisible.
  - Pour S7 : ASan ne signale aucune fuite dans l'audio, mais le chargement d'un niveau fuit déjà (surtout `DDSprites.cpp` et `ImDecors2.cpp`).
- [x] **S7** : ASan/UBSan, validation iso-fonctionnelle, images de référence
  - Presets `macos-asan` et `linux-headless-asan` : aucune erreur mémoire ni comportement indéfini sur les tests, dont de longues parties au hasard sur les 3 niveaux (`test_gameplay.cpp`). Corrigés : sortie de la carte (débordement), sol non redessiné quand la caméra saute (résurrection), `Singleton`, héros figé après un gigotement à l'arrêt (surtout avec Espace), scripts de début de niveau envoyés au seul premier niveau du programme.
  - `test_checklist.cpp` vérifie les actions du joueur, `test_golden.cpp` l'empreinte de 4 images. Comme dans l'original : le pavé numérique fait tourner sans avancer, Espace n'a pas d'animation, les deux ogres restent sur place (rien n'envoie le déclencheur `SCENARIO` de leur script, ni celui des vases).
  - Corrigées : une fuite à chaque image jouée (`DetectObjet_Rayon`), puis les tuiles de décor, les zones de collision des sprites et les index de sprites. Il reste environ 4 Ko à la fermeture (chaînes des planches de sprites, animations, scénario). Les presets ASan désactivent leur détection. Rien n'est validé à l'écran ni à l'oreille sur un Mac, ni comparé à la vidéo.
- [ ] **S8** : CI sur 3 systèmes, paquets et releases
- [ ] **Version navigateur** (hors phase 1)
  - Le preset `web` compile le jeu avec Emscripten, sans threads (`cmake/Web.cmake`, page `web/index.html`). Frapper y est sur X seulement, car Ctrl+W ferme l'onglet. Essayée dans Chromium, et à la main sur le Mac d'Antoine.
  - Reste à faire : bouton « Quitter le jeu » (laisse une page noire), essais sur Safari et Firefox, CI, mise en ligne, contrôles tactiles.

---

# Plan de la phase 1

**Objectif** : ZeGame v1.75 **iso-fonctionnel**, compilé nativement sur macOS (Apple Silicon et Intel), Windows et Linux, en **C++20 + SDL3 + CMake**, sans DirectX, sans MFC et sans ASM.

**Hors périmètre** : multijoueur et réseau, éditeurs (MapEditor, AnimEditor, TileEditor), 3D, Java. Le web n'est pas visé, mais les choix ci-dessous le gardent possible.

**Référence visuelle** : [vidéo YouTube du jeu tournant sous émulation](https://www.youtube.com/watch?v=GshG8zWdSPc).

---

## 1. Mon avis sur les éditeurs : oui, on les met de côté

| Pour | Contre (et parade) |
|---|---|
| Le jeu iso-fonctionnel n'a besoin que des **données existantes** : les niveaux `new.niv`, `Milia.niv`, `big.niv` et les 5 paks `.zgp`. | Pas de création de contenu en natif. **Parade** : les éditeurs d'origine tournent toujours sous émulation Windows. Si on garde la **compatibilité binaire des formats**, ce qu'ils produisent reste lisible par le nouveau moteur. |
| Leur UI (~8 500 lignes VCL Borland, 30 fiches `.dfm`) n'a aucun équivalent portable : c'est une réécriture complète. | Le moteur est dupliqué et a divergé dans chaque éditeur. **Parade** : on prend la copie **du jeu** comme référence. Le code propre aux éditeurs sera fusionné plus tard. |
| Cela divise environ par deux le périmètre de la phase 1. | |

**Je garderais tout de même deux petites choses en phase 1, car elles servent au portage :**

1. **`zgpak`**, un outil en ligne de commande (`list`, `extract`, `build`) qui reprend la logique de BuildPakFile sans son UI. Quelques centaines de lignes, indispensables pour déboguer les assets.
2. **Les overlays de debug déjà présents dans le jeu** (F4 layers, F6 collisions, panneau de debug du héros), rendus fonctionnels. Ce sont les prémices d'un futur éditeur.

> [!NOTE]
> Les éditeurs reviendront plus tard (« phase 1.5 ») avec **Dear ImGui**, sur le moteur unifié.

---

## 2. Ce que l'analyse approfondie a confirmé

- **Les sources du repo sont identiques à `ZeGame-Sources-v1.75.zip`** de la release (vérifié par diff). On part donc bien de la v1.75.
- **Boucle principale** : une seule fonction `MainLoop()` appelée à chaque frame, avec une logique **liée au framerate** (33 fps fixes par défaut, `+`/`-` pour changer). Elle se branche telle quelle sur `SDL_AppIterate`.
- **Accès pixels centralisés** : seuls 4 fichiers touchent directement `lpSurface` (`DDlib`, `DDLibAsm`, `ImageDDFile`, `ImageUtil`).
- **Texte (GDI)** : utilisé uniquement pour l'aide F1, le FPS (F2), le panneau de debug et le moniteur multijoueur. Une simple **police bitmap embarquée** suffit.
- **Direct3D** : 3 modes de blending à refaire en logiciel :
  - alpha classique `SRCALPHA/INVSRCALPHA` ;
  - additif `ONE/ONE` ;
  - alpha test (≥ 8), plus un quad plein écran teinté pour jour, nuit et brouillard.
- **Multijoueur bien isolé** : 4 références seulement hors des fichiers `MP*`, toutes dans `ZeGameMain.cpp`. Facile à désactiver.
- **Pièges identifiés** :
  - `#define DWORD unsigned long` fait **8 octets sur macOS 64 bits**, ce qui casse les lectures binaires.
  - Les iostreams pré-standard (`fstream.h`, 7 fichiers).
  - La portée des variables de boucle `for` propre à MSVC6.
  - Les fonctions non standard `itoa`, `strlwr`, `wsprintf`, `ZeroMemory`.
  - Les chemins avec `\` et la casse des noms de fichiers.
  - Les sources sont en Latin-1.

---

## 3. Architecture cible

```mermaid
flowchart TD
    subgraph app["game/ : exécutable ZeGame"]
        MAIN["main_sdl.cpp : SDL_AppInit / AppIterate / AppEvent / AppQuit"]
    end
    subgraph engine["engine/ : code ZeGame d'origine, modernisé"]
        LOGIC["Scénario, scripts .zfs, PNJ, héros, physique, A*"]
        WORLD["MapLib, ImDecors, Animall, SpritesLib, PersoLib"]
        GFX["DDlib : TDirectScreen / DDSurface (interface conservée)"]
        SND["SoundLib / SoundEffect"]
        INP["DIlib : AnalyseKeys (interface conservée)"]
        FS["FileVirtual / PakFile / INILib"]
    end
    subgraph platform["platform/ : nouvelle implémentation SDL3"]
        PV["Framebuffer logiciel 32 bits XRGB8888 → SDL_Texture"]
        PA["Audio : miniaudio"]
        PI["SDL3 scancodes + actions + gamepad + rumble"]
        PF["Fichiers : BasePath/PrefPath, chemins / insensibles à la casse"]
        UI["Overlays Dear ImGui : aide F1, FPS F2, debug, options"]
    end
    MAIN --> LOGIC --> WORLD --> GFX & SND & INP & FS
    GFX --> PV & UI
    SND --> PA
    INP --> PI
    FS --> PF
```

**Principe** : on **garde les interfaces** des classes `TDirectScreen`, `DDSurface`, `TDirectInput`, `TDirectSound`… et on **remplace leur implémentation**. Le code de jeu (environ 30 000 lignes) bouge le moins possible.

### Arborescence du nouveau repo

```
zegame-reborn/
├── AGENTS.md          # règles et contexte partagés entre sessions Antigravity
├── CMakeLists.txt, CMakePresets.json
├── engine/            # ex-sources/ZeGame/Sources (hors plateforme)
├── platform/sdl3/     # video, audio, input, fs, imgui_overlay
├── compat/            # win32_compat.h + CString shim (temporaires)
├── game/              # main_sdl.cpp + ZeGame.ini par défaut + icônes
├── tools/zgpak/       # CLI pak (list, extract)
├── tests/             # Catch2 v3 : formats binaires, frames de référence
├── legacy/            # asm d'origine, D3DLib, MFC, multijoueur, .dsp, éditeurs : non compilés
├── docs/              # ROADMAP.md, ARCHITECTURE.md, formats/*.md
├── scripts/           # fetch-assets.sh (télécharge ZeGame-v1.75.zip depuis arey/zegame)
└── .github/workflows/ # CI macOS / Windows / Linux
```

---

## 4. Jalons

```mermaid
flowchart LR
    M0["M0 Bootstrap du repo"] --> M1["M1 Compile sur Mac (headless)"]
    M1 --> M2["M2 Assets chargés + tests"]
    M2 --> M3["M3 Premier écran : rendu logiciel"]
    M3 --> M4["M4 Boucle de jeu + input : jouable"]
    M4 --> M5["M5 Audio"]
    M5 --> M6["M6 Validation iso-fonctionnelle"]
    M6 --> M7["M7 CI + releases"]
    M1 -.-> M7
```

### M0 : bootstrap du repo (`arey/zegame-reborn`)
- Cloner `arey/zegame-reborn` dans `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn` et faire un premier commit d'import propre des sources v1.75 en référençant `arey/zegame@900742b`.
- Nettoyage (`*.old`, `.opt`, `.aps`, `.plg`, `VSSVER.SCC`, `.LIB` DirectX) et rangement des éditeurs et modules obsolètes dans `legacy/`.
- Un commit dédié et purement mécanique : **Latin-1 → UTF-8** (pour le code source), CRLF → LF, `.gitattributes`, `.editorconfig`, `.clang-format` (nouveau code uniquement).
- `README.md`, `LICENSE`, `NOTICE.md` (droits d'auteur de Joël Mouclier et Guy-Roger Duvert), `scripts/fetch-assets.sh`, **`AGENTS.md`** et `docs/ROADMAP.md` pour l'orchestration multi-sessions.
- ✅ *Fini quand* : le repo est structuré, en UTF-8/LF, et `scripts/fetch-assets.sh` récupère les données v1.75 sans rien polluer dans Git.

### M1 : le moteur compile sur macOS, sans affichage
- CMake ≥ 3.25 et presets (`macos`, `windows-msvc`, `linux`), C++20, Apple Clang, MSVC 2022 et GCC.
- `compat/win32_compat.h` : `DWORD`→`uint32_t`, `BOOL`, `RECT`, `COLORREF`, `RGB()`, `HRESULT`, `ZeroMemory`, `wsprintf`, `itoa`… `MessageBoxA` → `SDL_ShowSimpleMessageBox`, `_asm int 3` → `SDL_TriggerBreakpoint()`.
- MFC retiré : `CString` est d'abord remplacé par une **petite classe shim** compatible, pour limiter les diffs, puis migré vers `std::string` au fil de l'eau. `fstream.h` → `<fstream>`.
- Exclus du build et rangés dans `legacy/` : `D3DLib`, `DDLibAsm`, `DSLib`/`DSMp3`/`DSWave`, mpglib, `DIlib` (en version DirectX), `MP*`, `httpsocket`, `ZeGame.cpp`/`ZeGameWnd`/`fBeginDlg` (MFC). Ils sont remplacés par des stubs.
- Option CMake `ZG_MULTIPLAYER=OFF`, avec `MPMonitor` en stub.
- ✅ *Fini quand* : `libzegame_engine` compile sans erreur en arm64 avec `-Wall`.

### M2 : chargement des assets, avec tests
- E/S binaires portables : lecture explicite little-endian (`int32`, `float`, `bool8`) à la place des `fread` de structs, avec `static_assert` sur les tailles. On conserve le cas Borland/MSVC de `Trapeze`.
- Résolution des chemins insensible à la casse, `\` → `/`.
- Tests **Catch2 v3** qui ouvrent les **vrais** `.zgp`, puis chargent tous les `.dec`, `.spi`, `.ina`, `.zfs`, `.id` et les 3 niveaux (avec conversion Latin-1 → UTF-8 des chaînes de données).
- Outil `zgpak list/extract`.
- ✅ *Fini quand* : les tests chargent 100 % des ressources sans erreur, sous macOS et Windows.

### M3 : premier écran, le rendu logiciel 32 bits
- `DDSurface` devient un buffer mémoire en **32 bits `XRGB8888`** (les assets 16 bits sont convertis au chargement en préservant le color key).
  - `Lock()` expose un descripteur adapté, et les quelques accès `WORD*` / `lPitch` sont migrés proprement vers 32 bits.
  - Blits `Draw`, `DrawFast`, `DrawFastCK` avec color key, plus `Fill`, `Line`, `PutPixel`.
- Les 5 routines ASM réécrites en C++20 : ombres (avec et sans clip), translucidité alpha, filtre de nuit.
- Remplacement de Direct3D en logiciel :
  - `Sprite3DTile` : alpha classique, additif et alpha test (≥ 8) ;
  - `TD3DSpecialEffect` : teinte jour/nuit/brouillard avec transition.
- Présentation : texture `SDL_PIXELFORMAT_XRGB8888` en streaming, résolution interne à hauteur fixe (480 ou 540) et largeur adaptée au ratio de la fenêtre (16:9 par défaut, 4:3 en option), `SDL_SCALEMODE_PIXELART` / échelle entière, HiDPI, plein écran borderless (`ToggleFullScreenMode`).
- ✅ *Fini quand* : le niveau `new.niv` s'affiche en 32 bits et en 16:9 (sans bug de clipping ni de HUD), avec décors, personnages, ombres et translucidité fidèles à la vidéo.

### M4 : boucle de jeu, contrôles et Dear ImGui, le jeu devient jouable
- **SDL3 main callbacks** (`SDL_AppIterate`), indispensables pour un futur port web.
- `MainLoop()` avec accumulateur à pas fixe de **33 Hz** (`REFRESH_FPS`, `+`/`-` conservés) et rendu synchronisé VSync.
- Couche d'actions logiques remappable dans `ZeGame.ini` (`SDL_GetPrefPath("arey", "ZeGame")`) :
  - scancodes positionnels SDL3 (comportement identique en AZERTY et QWERTY) ;
  - manette via `SDL_Gamepad`, et retour de force « BumpIntoWall » → `SDL_RumbleGamepad`.
- **Dear ImGui** pour l'aide F1, le compteur FPS (F2), les panneaux de debug (F4, F6, héros) et un menu d'options moderne (Échap).
- Suppression du dialogue de setup MFC au profit du `.ini`, du menu d'options et d'arguments CLI (`--windowed`, `--4-3`, `--level`).
- ✅ *Fini quand* : on peut parcourir les 3 niveaux, courir, sauter, frapper, parler, changer d'arme et configurer le jeu.

### M5 : audio
- **miniaudio** (domaine public / MIT-0) : décodage MP3 et WAV depuis la mémoire (paks), mixage, volume et panoramique. Il remplace DirectSound et mpglib (LGPL).
- Conversion des volumes en dB (DirectSound) vers une échelle linéaire. Son spatial stéréo de `SoundEffect`.
- Musiques `plaine.mp3` et `machines.mp3` en streaming, avec gestion de playlist (`MuzikManage`).
- ✅ *Fini quand* : musiques et bruitages sont identiques à l'original, et réglables via `ZeGame.ini`.

### M6 : validation iso-fonctionnelle
- Checklist issue du README et de l'aide F1 : déplacements, course (Shift), saut (W), coup (Ctrl), action (Espace), armes (Alt, 1-2-3), mort/résurrection (K), F1 à F8, `+`/`-`.
- Scripts : robot, PNJ, zones et scénario.
- Comparaison avec la vidéo YouTube, et idéalement des captures de l'original sous émulation.
- **Tests de non-régression d'images** : graine aléatoire fixée, rendu de la frame N d'un niveau à une position de caméra donnée, comparaison avec une image de référence.
- Corrections de bugs révélés par Clang et les sanitizers (ASan/UBSan) : variables non initialisées, débordements que MSVC6 tolérait.
- ✅ *Fini quand* : toute la checklist passe, sans crash ni fuite sous ASan.

### M7 : CI et releases (dès M1 pour la compilation)
- GitHub Actions en matrice :
  - macOS universal (arm64 + x86_64), qui produit un `.app` ;
  - Windows MSVC x64, qui produit un `.exe` ;
  - Linux.
- Les tests de M2 et M6 tournent en CI ; les assets sont téléchargés depuis la release `arey/zegame` v1.75.
- Release sur tag : zip ou dmg macOS (signature ad hoc ; la notarisation demande un compte Apple Developer), zip Windows.
- Option : un job Emscripten expérimental, presque gratuit grâce aux choix de M3 et M4, pour préparer le web.

---

## 5. Décisions techniques et exécution multi-sessions

- Toutes les décisions d'architecture et les concessions validées sont détaillées dans [DECISIONS.md](DECISIONS.md).
- Le découpage opérationnel en **9 sessions Antigravity (S0 à S8)** avec le choix du modèle optimal par session et les prompts prêts à l'emploi se trouve dans [SESSIONS.md](SESSIONS.md).

## 6. Risques

| Risque | Impact | Parade |
|---|---|---|
| Formats binaires, 64 bits, alignement | Élevé | Lecteurs explicites little-endian, tests Catch2 en S2 sur 100 % des vrais fichiers |
| Comportements indéfinis masqués par MSVC6 | Moyen | Warnings Clang, passe complète ASan/UBSan en S7 |
| Timing lié au framerate et à `GetTickCount` | Moyen | `SDL_GetTicks()` et accumulateur fixe 33 Hz, comparaison avec la vidéo |
| Conversion 16 bits → 32 bits (color keys, ombres ASM, blending D3D) | Moyen | Tests headless PNG dès S3 avant branchement fenêtre SDL3 |
| Perte de contexte entre sessions IA | Moyen | Fichier `AGENTS.md` auto-chargé + état d'avancement dans `docs/ROADMAP.md` + gate `ctest` à chaque fin de session |

---

## 7. Statut des décisions préalables — ✅ Tout est validé

- **Repo** : `https://github.com/arey/zegame-reborn` (visibilité **privée** pour l'instant), cloné dans `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn`.
- **Licence du code** : **GPL-3.0-or-later** (`SPDX-License-Identifier: GPL-3.0-or-later`).
- **Assets** : hors Git via `scripts/fetch-assets.sh`, propriété intellectuelle de Joël « Jojotonic » Mouclier et Guy-Roger Duvert mentionnée dans `NOTICE.md`.
- **Concessions 2026** : framebuffer 32 bits `XRGB8888`, 33 Hz fixe + VSync, 16:9 + `PIXELART` + borderless, actions/gamepad/rumble, Dear ImGui (aide/debug/options).
