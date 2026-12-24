# ZeGame Reborn : découpage multi-sessions Antigravity (Phase 1)

Ce guide découpe la phase 1 en **9 sessions courtes et autonomes (`S0` à `S8`)**, calibrées pour tenir chacune dans une seule fenêtre de contexte (sans `/compact`) et **sans dépendre de Claude Opus**, tout en exploitant au mieux le quota Gemini partagé d'Antigravity.

---

## 1. Benchmark des profils de modèles Antigravity

Dans Antigravity (forfaits Google AI Pro / Ultra), **Gemini Helium**, **Gemini Carbon** et **Gemini Neon** partagent le quota Gemini principal (rafraîchi toutes les 5 h), tandis que **Claude Opus 5.5** et **Claude Sonnet 5.5** consomment le quota de modèles partenaires tiers.

| Profil de modèle | Forces pour ZeGame | Coût quota / Vitesse | Quand l'utiliser (★ Reco) |
|---|---|---|---|
| 🟢 **Gemini Helium (`High`)** | Exécution rapide, scripts, Git, scaffolding CMake/CI, code isolé et bien spécifié | Très économe / Très rapide | **`S0`** (bootstrap Git/UTF-8), **`S6`** (audio `miniaudio`), **`S8`** (CI GitHub Actions & packaging) |
| 🔵 **Orchestrator** (`Planner` : **Gemini Carbon `High`** ou **Neon `High`** → `Executor` : **Gemini Helium**) | Le *planner* conçoit l'architecture et vérifie ; *Helium* absorbe les boucles `edit → compile → test` sans brûler le modèle lourd | Économe / Rapide | **`S1`** (compilation headless, 20+ itérations compilo), **`S4`** (fenêtre SDL3 & ratio 16:9), **`S5`** (boucle 33 Hz, inputs, ImGui) |
| 🟣 **Gemini Carbon (`High`)** ou **Gemini Neon (`High` / `Extra`)** | Raisonnement profond à chaque étape sur la mémoire 32/64 bits, l'arithmétique pixel/ASM x86 et les traces ASan | Quota Gemini partagé / Moyen | **`S2`** (formats binaires 64 bits + tests 100 % assets), **`S3`** (ASM x86 → C++ 32 bits + blending D3D), **`S7`** (audit ASan/UBSan & parité gameplay) |
| 🟠 **Claude Opus 5.5** *(ou Sonnet 5.5)* | Second regard indépendant (« regard neuf » d'une autre famille de modèles) | Quota tiers précieux / Plus lent | **Aucune session par défaut.** À garder uniquement en **joker** si un bug visuel (`S3`) ou mémoire/gameplay (`S7`) résiste après 2 tentatives |

> [!TIP]
> Pour activer **Orchestrator** avec Carbon : clique sur le sélecteur de modèle sous la zone de prompt → survole **Orchestrator** → choisis **Gemini Carbon (High)** (ou **Gemini Neon (High)**) comme *Planner* et garde **Gemini Helium** comme *Executor*.

---

## 2. Le « ciment » entre sessions : zéro perte de contexte

Pour éviter d'avoir à réexpliquer le projet à chaque nouvelle conversation, la session **`S0`** pose trois garde-fous directement dans le dépôt `zegame-reborn` :

1. **`AGENTS.md` à la racine du repo** *(chargé automatiquement par Antigravity à chaque nouvelle session ouverte sur le dossier `zegame-reborn`)* :
   - Résume en ~70 lignes l'architecture (`engine/`, `platform/sdl3/`, `compat/`, `legacy/`), les pièges interdits (`DWORD` = `uint32_t`, code en UTF-8 mais chaînes des assets `.ini`/`.zfs` converties depuis Latin-1, ne jamais modifier `legacy/`), et les commandes `cmake --preset macos` / `ctest --preset macos`.
2. **`docs/ROADMAP.md` comme journal de passation** :
   - Contient la checklist `S0` → `S8`. À la fin de chaque session, l'agent coche sa session, note en 3 puces ses choix d'implémentation ou points de vigilance pour la suite, et commit.
3. **Un « gate » automatique à chaque fin de session** :
   - Aucune session à partir de `S1` ne se termine sans un build propre, et aucune à partir de `S2` sans `ctest` à 100 % vert.

---

## 3. Graphe de dépendances et parallélisation

Le jalon M3 (rendu) est volontairement coupé en **deux sessions** (`S3` : cœur pixel/ASM testable hors-écran en PNG ; `S4` : fenêtre SDL3/16:9/HUD) pour garder des sessions courtes et faciles à déboguer.

```mermaid
flowchart LR
    S0["S0 Bootstrap & AGENTS.md\n🟢 Helium"] --> S1["S1 CMake & Compile arm64\n🔵 Orchestrator (Carbon+Helium)"]
    S1 --> S2["S2 Formats binaires & zgpak\n🟣 Carbon / Neon"]
    S2 --> S3["S3 Pixels 32 bits, ASM & D3D\n🟣 Neon / Carbon"]
    S3 --> S4["S4 Fenêtre SDL3 & 16:9\n🔵 Orchestrator (Carbon+Helium)"]
    S4 --> S5["S5 Boucle 33 Hz, Inputs & ImGui\n🔵 Orchestrator (Carbon+Helium)"]
    S2 --> S6["S6 Audio miniaudio\n🟢 Helium"]
    S5 & S6 --> S7["S7 ASan/UBSan & Parité vidéo\n🟣 Neon / Carbon"]
    S2 -. "CI build + tests (option)" .-> S8["S8 CI 3 OS & Releases\n🟢 Helium"]
    S7 --> S8
```

> [!NOTE]
> **Sessions parallélisables** : dès que **`S2`** est mergée sur `main`, tu peux lancer **`S6` (Audio)** dans un `git worktree` séparé (`git worktree add ../zegame-audio feat/audio`) en parallèle de **`S3` → `S5`**, car `SoundLib`/`DSLib` ne touche aucun fichier de `DDlib`/`DIlib`.

---

## 4. Fiches des 9 sessions (avec prompts prêts à coller)

> [!IMPORTANT]
> À partir de **`S1`**, ouvre directement `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn` comme workspace dans Antigravity : `AGENTS.md` sera injecté automatiquement dès le premier tour.

### Session `S0` — Bootstrap du repo, UTF-8/LF, `fetch-assets` & `AGENTS.md` *(Jalon M0)*
- **Modèle** : ★ `Gemini Helium (High)` *(alt : session actuelle `Gemini Carbon`)*
- **Périmètre** :
  1. Cloner `git@github.com:arey/zegame-reborn.git` dans `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn`.
  2. **Commit 1 (import brut)** depuis `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-legacy` (`v1.75` @ `900742b` / `HEAD` @ `76d2f84`) :
     - Sources moteur du jeu → `engine/` ; sources `BuildPakFile` utiles → référence pour `tools/zgpak/` ;
     - Éditeurs (`AnimEditor`, `MapEditor`, `TileEditor`, VCL `BuildPakFile`), `DDLibAsm.*`, `D3DLib.*`, `DSLib.*`/`DSMp3.*`/`DSWave.*`, `MPGLIB/`, `MP*`, `httpsocket*`, `zghttpsocket*`, `ZeGame.cpp`/`ZeGameWnd.*`/`fBeginDlg.*`/`ZeGame.rc` → `legacy/` ;
     - Exclure les scories (`*.old*`, `*.opt`, `*.aps`, `*.plg`, `*.ncb`, `VSSVER.SCC`, `.LIB` binaires).
  3. **Commit 2 (100 % mécanique)** : conversion Latin-1 → UTF-8 et CRLF → LF sur tous les fichiers texte de `engine/`, ajout de `.gitattributes`, `.editorconfig`, `.gitignore` (`build/`, `assets/`) et `.clang-format` (appliqué uniquement au nouveau code hors `engine/`).
  4. **Commit 3 (outillage & doc)** : `LICENSE` (**GPL-3.0-or-later**), `NOTICE.md` (crédits et propriété intellectuelle de Joël « Jojotonic » Mouclier et Guy-Roger Duvert), `README.md`, `scripts/fetch-assets.sh` (télécharge `ZeGame-v1.75.zip` depuis `arey/zegame` v1.75 et extrait dans `assets/`), **`AGENTS.md`** et **`docs/ROADMAP.md`** (reprenant les jalons `S0`..`S8`).
- **Critère de fin (DoD)** : `git log --oneline` affiche les 3 commits propres, `file engine/*.cpp` confirme UTF-8 sans CRLF, et `./scripts/fetch-assets.sh` peuple `assets/` avec les `.zgp`, `Levels/` et `Muzik/`.
- **Prompt à coller** :
  ```text
  Exécute la session S0 décrite dans le plan ZeGame Reborn :
  1. Clone git@github.com:arey/zegame-reborn.git dans /Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn.
  2. Commit 1 : importe les sources v1.75 depuis /Users/arey/Dev/GitHub/perso/zegame-home/zegame-legacy (référence commit 900742b) en répartissant le moteur dans engine/ et les modules Windows/DirectX/ASM/MFC/MP/éditeurs dans legacy/, sans les fichiers *.old*, binaires .LIB ni scories VC++6.
  3. Commit 2 (purement mécanique) : convertis engine/ de ISO-8859-1 CRLF vers UTF-8 LF, et ajoute .gitattributes, .editorconfig, .gitignore et .clang-format.
  4. Commit 3 : crée LICENSE (GPL-3.0-or-later), NOTICE.md (droits d'auteur conservés par Joël "Jojotonic" Mouclier pour les graphismes et Guy-Roger Duvert pour les musiques), README.md, scripts/fetch-assets.sh (télécharge et extrait ZeGame-v1.75.zip de la release v1.75 de arey/zegame dans assets/), AGENTS.md (règles d'architecture et garde-fous 64 bits/UTF-8/SDL3 pour les prochaines sessions Antigravity) et docs/ROADMAP.md (suivi S0..S8 avec S0 cochée).
  Teste scripts/fetch-assets.sh avant de pousser sur origin.
  ```

---

### Session `S1` — CMake, `win32_compat.h`, shim `CString` & compilation arm64 *(Jalon M1)*
- **Modèle** : ★ `Orchestrator` (`Planner` : `Gemini Carbon High`, `Executor` : `Gemini Helium`) *(alt : `Gemini Carbon High`)*
- **Périmètre** :
  - `CMakeLists.txt` (≥ 3.25, C++20) + `CMakePresets.json` (`macos`, `linux`, `windows-msvc`, `macos-asan`), `FetchContent` avec `FIND_PACKAGE_ARGS` pour `SDL3`, `Catch2` (v3), `imgui` et `miniaudio`, option `ZG_MULTIPLAYER=OFF`.
  - `compat/win32_compat.h` : `DWORD` = **`uint32_t`** (`static_assert(sizeof(DWORD) == 4)`), `WORD`, `BYTE`, `LONG` = `int32_t`, `BOOL`, `RECT`, `POINT`, `COLORREF`, `RGB()`, `HRESULT`, `ZeroMemory`, `itoa`, `strlwr`, `stricmp`, `wsprintf`, `GetTickCount` → `SDL_GetTicks()`, `_asm int 3` → `SDL_TriggerBreakpoint()`, `MessageBoxA` → macro/fonction `ZG_WARN` / `ZG_FATAL` (`SDL_Log` + `SDL_ShowSimpleMessageBox`).
  - Shim minimal `compat/cstring_shim.h` pour les ~150 usages de `CString`, migration `<fstream.h>` → `<fstream>`, correction des portées de boucles `for` MSVC6.
  - Squelettes/stubs compilables dans `platform/sdl3/` pour les interfaces `DDlib`, `D3DLib` (`Sprite3DTile`, `TD3DSpecialEffect`), `DIlib`, `DSLib`, `ForceFeedback*` et stub `MPMonitor`.
- **Critère de fin (DoD)** : `cmake --preset macos && cmake --build --preset macos` compile `libzegame_engine` et un binaire minimal sur macOS arm64 sans erreur, avec un premier test Catch2 trivial (`ctest --preset macos`).
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S1 (Jalon M1 : compilation headless C++20 sur macOS arm64).
  Mets en place CMakeLists.txt + CMakePresets.json (SDL3, Catch2 v3, Dear ImGui, miniaudio via FetchContent), compat/win32_compat.h (attention : DWORD = uint32_t 4 octets vérifié par static_assert), le shim CString, la migration des headers pré-standard et des boucles for MSVC6, ainsi que les stubs de plateforme (DDlib, D3D, DIlib, DSLib, MPMonitor avec ZG_MULTIPLAYER=OFF).
  Touche le moins possible à la logique métier dans engine/. Valide avec cmake --build --preset macos et ctest --preset macos, mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S2` — Lecteurs binaires little-endian, FS insensible à la casse, `zgpak` & tests 100 % assets *(Jalon M2)*
- **Modèle** : ★ `Gemini Carbon (High)` ou `Gemini Neon (High)`
- **Périmètre** :
  - Audit et sécurisation 64 bits de tous les chargements binaires (`PakFile`, `ImageFile`, `ImDecors2`, `Animall`, `SpritesLib`, `MapLib`, `MapZone`, `IDMap`, `ScnScript`...) : helpers de lecture explicite little-endian (`read_u32_le`, `read_i32_le`, `read_f32_le`, `read_bool8`...), préservation de la taille disque historique des structures (notamment le cas `Trapeze` Borland 72 / MSVC 76 octets), `static_assert`.
  - Normalisation des chemins `\` → `/` et résolution **insensible à la casse** sur le disque comme dans les `.zgp` (`FileVirtual`, `FileManager`, `PakFile`, `INILib`), `SDL_GetBasePath` / `SDL_GetPrefPath("arey", "ZeGame")`.
  - Conversion Latin-1 → UTF-8 au chargement des textes de jeu (`.ini`, `.zfs`, dialogues).
  - Outil CLI `tools/zgpak` (`zgpak list <file.zgp>`, `zgpak extract <file.zgp> <out_dir>`).
  - Suite de tests **Catch2** ouvrant les 5 vrais `.zgp` de `assets/` et chargeant 100 % des `.dec`, `.spi`, `.ina`, `.zfs`, `.id` et les 3 cartes (`new.niv`, `Milia.niv`, `big.niv`).
- **Critère de fin (DoD)** : `zgpak list` inspecte les 5 archives `.zgp`, et `ctest --preset macos` charge 100 % des assets de ZeGame v1.75 sans erreur ni crash.
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, vérifie que le build S1 est vert, puis réalise la session S2 (Jalon M2 : E/S binaires 64-bit safe, chemins insensibles à la casse, outil CLI zgpak et tests Catch2 sur 100 % des assets).
  Porte une attention particulière aux structs lues par fread (alignement 32 bits MSVC6/Borland vs 64 bits arm64, notamment Trapeze, en-têtes .zgp, .niv, .dec, .spi, .ina). Ajoute la conversion Latin-1 -> UTF-8 pour les textes lus depuis les assets.
  Écris les tests Catch2 qui chargent réellement tous les paks et les 3 niveaux depuis assets/. Tout doit passer sous ctest --preset macos. Mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S3` — Framebuffer 32 bits `XRGB8888`, réécriture C++ des 5 routines ASM & effets D3D *(Jalon M3a — headless)*
- **Modèle** : ★ `Gemini Neon (High / Extra)` ou `Gemini Carbon (High)` *(joker relecture si besoin : `Claude Opus 5.5`)*
- **Périmètre** :
  - Implémentation logicielle 32 bits `XRGB8888` de `DDSurface` et `TDirectScreen` (sans ouvrir de fenêtre obligatoire en mode test headless) : conversion 16 bits (RGB565) → 32 bits au chargement des sprites/décors (`ImageDDFile`, `ImageFile`, `ImageUtil`, `ColorFormat.h`) en conservant une correspondance exacte du **color key**, adaptation des accès directs `WORD*` / `lPitch` et des constantes couleur debug de `MapLib.cpp`.
  - Primitives 2D : `Draw`, `DrawFast`, `DrawFastCK`, `Fill`, `Line`, `PutPixel`.
  - Réécriture C++20 lisible et fidèle des **5 routines assembleur x86** de `legacy/DDLibAsm.cpp` (ombres portées avec et sans clipping, translucidité alpha, filtre de nuit).
  - Réécriture logicielle 32 bits de `Sprite3DTile` (blending `SRCALPHA/INVSRCALPHA`, additif `ONE/ONE`, alpha test ≥ 8) et `TD3DSpecialEffect` (quad teinté jour/nuit/brouillard et transitions).
  - Tests Catch2 : tests unitaires pixel-exact sur les blits/color-key/ombres/blending + test d'intégration qui charge `new.niv`, exécute le rendu d'une frame dans un buffer hors-écran et sauvegarde un `.png` (ou `.bmp`) inspectable !
- **Critère de fin (DoD)** : `ctest --preset macos` vert + image générée de `new.niv` montrant décors isométriques, personnages, ombres et effets de transparence corrects (sans halo magenta/color key ni inversion de canaux).
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S3 (Jalon M3a : pipeline de rendu logiciel 32 bits XRGB8888 hors-écran, réécriture des 5 blocs ASM de legacy/DDLibAsm.cpp et des effets Direct3D de legacy/D3DLib.cpp).
  Vérifie soigneusement la conversion des surfaces et color keys 16 bits vers 32 bits XRGB8888 ainsi que tous les accès directs lpSurface / lPitch dans DDlib, ImageDDFile, ImageFile, ImageUtil et MapLib.
  Ajoute des tests Catch2 pour chaque mode de blit/ombre/blending et génère une capture PNG/BMP hors-écran d'une frame de new.niv, puis inspecte visuellement l'image générée avec read_file pour vérifier l'absence d'artefacts de color key ou d'ombres. Mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S4` — Fenêtre SDL3, présentation 16:9 / `PIXELART`, HiDPI & affichage live *(Jalon M3b)*
- **Modèle** : ★ `Orchestrator` (`Planner` : `Gemini Carbon High`, `Executor` : `Gemini Helium`)
- **Périmètre** :
  - `game/main_sdl.cpp` basé sur les **main callbacks SDL3** (`SDL_AppInit`, `SDL_AppIterate`, `SDL_AppEvent`, `SDL_AppQuit`).
  - Fenêtre SDL3 redimensionnable HiDPI, `SDL_Renderer` + `SDL_Texture` streaming `SDL_PIXELFORMAT_XRGB8888`.
  - Résolution interne dynamique : hauteur interne fixe (480 ou 540 px selon réglage), largeur calculée d'après le ratio fenêtre (16:9 par défaut, mode 4:3 `640×480` en option), mise à l'échelle `SDL_SCALEMODE_PIXELART` (ou integer scale), plein écran fenêtré sans bordure (`ToggleFullScreenMode`), table de correction gamma.
  - Ajustement du culling/clipping de la carte isométrique (`MapLib` / vue caméra) et de l'ancrage du HUD pour les largeurs > 640 px.
- **Critère de fin (DoD)** : `./build/macos/game/zegame` s'ouvre sur macOS, affiche `new.niv` en temps réel en 16:9 et en 4:3, supporte le redimensionnement et le basculement plein écran sans artefact aux bords.
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S4 (Jalon M3b : exécutable SDL3 avec SDL_AppInit/Iterate/Event/Quit, texture streaming XRGB8888, support HiDPI, ratio 16:9 à hauteur interne 480/540 + option 4:3, SDL_SCALEMODE_PIXELART et plein écran borderless).
  Vérifie dans le moteur que l'élargissement du viewport au-delà de 640 px (ex. 854x480 ou 960x540) ne provoque ni clipping prématuré des tuiles isométriques sur les côtés, ni décalage du HUD. Lance le binaire pour vérifier l'absence d'erreur au démarrage, mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S5` — Boucle 33 Hz fixe, contrôles (actions, clavier, manette, rumble) & UI Dear ImGui *(Jalon M4)*
- **Modèle** : ★ `Orchestrator` (`Planner` : `Gemini Carbon High`, `Executor` : `Gemini Helium`)
- **Périmètre** :
  - Accumulateur de temps fixe à **33 Hz** (`REFRESH_FPS`, touches `+`/`-` conservées) découplé de la fréquence VSync d'affichage ; mise en pause automatique quand la fenêtre perd le focus.
  - Couche d'actions logiques dans `platform/sdl3/input_sdl.cpp` connectée à `DIlib` (`AnalyseKeys`) : mapping par défaut via `SDL_Scancode` positionnels (identique AZERTY/QWERTY), remappage sauvegardé dans `ZeGame.ini` (`SDL_GetPrefPath`), support complet `SDL_Gamepad` (stick gauche / D-pad + boutons d'action) et vibration `SDL_RumbleGamepad` pour `ForceFeedbackEffect_BumpIntoWall`.
  - Arguments CLI (`--windowed`, `--fullscreen`, `--4-3`, `--level <nom>`), suppression définitive du dialogue de setup initial.
  - Overlay **Dear ImGui** : aide `F1`, compteur FPS `F2`, panneaux de debug existants (`F4` layers, `F6` collisions, état du héros) et nouveau menu d'options (`Échap` : affichage 16:9 vs 4:3, plein écran, gamma, volumes, remappage des touches).
- **Critère de fin (DoD)** : Les 3 niveaux (`new.niv`, `Milia.niv`, `big.niv`) sont jouables de bout en bout (marche, course, saut, combat, armes, dialogues/actions, overlays F1..F8 et menu Échap).
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S5 (Jalon M4 : boucle de jeu à pas fixe 33 Hz + VSync, couche d'actions remappable dans ZeGame.ini via SDL_GetPrefPath, clavier scancodes + SDL_Gamepad + vibration, options CLI et overlays Dear ImGui pour F1, F2, debug F4/F6/héros et menu d'options Échap).
  Assure-toi que tous les raccourcis historiques documentés dans F1 continuent de fonctionner par défaut. Ajoute des tests unitaires pour la sérialisation du mapping d'actions dans le .ini, vérifie le build et ctest, mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S6` — Audio `miniaudio` (WAV/MP3 en mémoire, spatialisation & playlists) *(Jalon M5 — parallélisable après `S2`)*
- **Modèle** : ★ `Gemini Helium (High)` *(alt : `Orchestrator Carbon + Helium`)*
- **Périmètre** :
  - Implémentation `platform/sdl3/audio_miniaudio.cpp` derrière les interfaces `DSLib` / `SoundLib` / `SoundEffect` / `MuzikManage` (suppression complète de DirectSound et `mpglib` LGPL).
  - Décodage WAV et MP3 directement depuis les buffers mémoire `FileVirtual` (`.zgp`) ainsi que streaming des musiques `Muzik/plaine.mp3` et `Muzik/machines.mp3`.
  - Conversion fidèle des volumes DirectSound (centièmes de décibels `-10000..0`) en gain linéaire et du panoramique stéréo spatialisé de `SoundEffect` ; liaison avec les réglages de volume du `.ini` (et du menu ImGui si `S5` est déjà passée).
  - Test Catch2 (sans périphérique audio requis : `ma_engine` en mode `noDevice` ou test des décodeurs) vérifiant le décodage de tous les bruitages et MP3 des assets v1.75.
- **Critère de fin (DoD)** : Musiques d'ambiance, transitions de playlist et bruitages spatialisés fonctionnent en jeu + test `ctest` audio vert en mode headless (compatible CI).
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S6 (Jalon M5 : backend audio miniaudio remplaçant DirectSound et mpglib).
  Implémente le décodage WAV/MP3 depuis FileVirtual (.zgp) et le dossier Muzik/, la conversion d'atténuation DirectSound (dB -> linéaire), le panoramique stéréo de SoundEffect et la playlist MuzikManage.
  Ajoute un test Catch2 fonctionnant sans carte son (compatible CI) qui valide le chargement et le décodage de tous les fichiers audio des assets v1.75. Vérifie ctest, mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S7` — Audit ASan/UBSan, validation gameplay face à la vidéo & golden frames *(Jalon M6)*
- **Modèle** : ★ `Gemini Neon (High)` ou `Gemini Carbon (High)` *(joker second regard si besoin : `Claude Sonnet 5.5` ou `Opus 5.5`)*
- **Périmètre** :
  - Build et campagne de tests sous **ASan + UBSan** (`--preset macos-asan`) : correction des variables non initialisées, lectures hors bornes, UB d'arithmétique signée ou de durée de vie que MSVC6 laissait passer.
  - Audit systématique du code par rapport à la checklist iso-fonctionnelle : déplacements 8 directions, course (`Shift`), saut (`W`), attaque (`Ctrl`), action (`Espace`), changement d'arme (`Alt`, `1-2-3`), mort/résurrection (`K`), exécution des scripts `.zfs` (robot, PNJ, déclencheurs de zones, scénario), transitions jour/nuit/brouillard.
  - Mise en place dans Catch2 des **tests de non-régression par images de référence** (*golden frames*) : graine aléatoire fixée, chargement de chacun des 3 niveaux à une position caméra connue, simulation de $N$ ticks en headless, comparaison d'image (tolérance 0 en logiciel pur).
- **Critère de fin (DoD)** : Zéro alerte ASan/UBSan, tests *golden frames* verts sur les 3 niveaux, et checklist fonctionnelle intégralement validée dans `docs/ROADMAP.md`.
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S7 (Jalon M6 : stabilisation ASan/UBSan, audit iso-fonctionnel complet et tests Catch2 de non-régression par images de référence sur les 3 niveaux).
  Active le preset macos-asan, exécute et enrichis les scénarios de simulation headless (scripts .zfs, PNJ, déplacements, combat, zones, changements d'armes, effets jour/nuit) pour traquer et corriger tout comportement indéfini ou fuite mémoire hérités de MSVC6.
  Génère et fige les golden frames déterministes des 3 niveaux dans tests/, inspecte-les avec read_file, vérifie que tout passe sous ASan/UBSan, mets à jour docs/ROADMAP.md et commit.
  ```

---

### Session `S8` — CI GitHub Actions 3 OS, packaging (`.dmg`, `.zip`, `AppImage`) & essai Emscripten *(Jalon M7)*
- **Modèle** : ★ `Gemini Helium (High)`
- **Périmètre** :
  - `.github/workflows/ci.yml` : matrice **macOS** (`universal2` `arm64 + x86_64`), **Windows** (`MSVC 2022 x64`), **Ubuntu** (`GCC` / `Clang`), téléchargement en cache des assets v1.75 via `scripts/fetch-assets.sh`, exécution complète de `ctest`, plus un job `macos-asan` / `linux-asan`.
  - `.github/workflows/release.yml` déclenché sur tag `v*` : bundle `ZeGame.app` signé ad hoc (`codesign --sign -`) empaqueté en `.dmg`, archive `.zip` portable Windows, `AppImage` Linux (sans embarquer les assets propriétaires si l'accord CC BY-NC-SA n'est pas encore formalisé, ou avec script premier lancement automatique ; ou bundle complet si accord reçu).
  - Bonus léger : preset expérimental `emscripten` dans CMake + job CI non-bloquant vérifiant que le moteur compile en WebAssembly (prépare le terrain pour la phase 2 et l'article `javaetmoi.com`).
- **Critère de fin (DoD)** : Tous les jobs GitHub Actions passent au vert sur `arey/zegame-reborn`.
- **Prompt à coller** :
  ```text
  Lis AGENTS.md et docs/ROADMAP.md, puis réalise la session S8 (Jalon M7 : CI GitHub Actions macOS universal / Windows MSVC x64 / Linux, exécution de fetch-assets + ctest + ASan en CI, workflow de release .dmg / .zip / AppImage sur tag, et preset CMake expérimental Emscripten).
  Corrige les éventuels warnings ou différences de compilation Windows MSVC / Linux GCC révélés par la CI jusqu'à obtenir un pipeline 100 % vert. Mets à jour README.md et docs/ROADMAP.md.
  ```
