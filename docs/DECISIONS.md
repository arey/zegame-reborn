# ZeGame Reborn : décisions de la phase 1 (benchmark, reco, alternatives)

Pour chaque choix : les options comparées, ma **recommandation** (★) et l'alternative crédible. J'ai intégré ton feu vert pour **quelques concessions sur l'iso-fonctionnel** quand elles correspondent aux pratiques 2026. Elles sont repérées par 🔄 et récapitulées à la fin.

> [!IMPORTANT]
> **Licence d'origine retrouvée.** La fiche SourceForge du projet `zegame` (enregistré le **21/08/2000**, archivée par la Wayback Machine le 24/12/2001) indique **« License: GNU General Public License (GPL) »**, sans numéro de version.
> - Sans version précisée, la GPL v2 (§9) laisse le destinataire choisir **n'importe quelle version** publiée par la FSF.
> - Ailleurs, aucune mention : le repo GitHub `arey/zegame` n'a pas de fichier LICENSE, et les `ZG*.txt` ne contiennent qu'un « (c) copyright 1998-2000 » et un disclaimer (« créditez-moi », « prévenez-moi en cas de diffusion sur CD ou site »).
> - Tu es l'**unique auteur du code** (hors mpglib, sous LGPL, qu'on supprime), donc **tu peux relicencier librement** le nouveau repo. Les copies diffusées en 2000 restent sous GPL, quoi qu'il arrive.
> - **Les assets** (graphismes de Joël Mouclier, musiques de Guy-Roger Duvert) ne sont pas couverts de façon certaine par cette mention : leur accord reste nécessaire.

> [!NOTE]
> **Nettoyage effectué sur `arey/zegame`.** Le fichier `docs/rslicens.txt` a bien été purgé de l'historique Git (nouveau `HEAD` : `76d2f84`, tag `v1.75` : `900742b`). C'est ce SHA `900742b` que référencera le commit d'import de `zegame-reborn`.

---

## A. Projet et juridique

### A1. Licence du code

| Option | Pour | Contre | Exemples de projets similaires |
|---|---|---|---|
| ★ **GPL-3.0-or-later** | **Continuité avec ton choix de 2000.** Copyleft : un fork doit rester ouvert, ce qui colle à l'esprit de ton disclaimer. Compatible avec SDL3 (zlib), miniaudio (MIT-0), Dear ImGui (MIT) et Catch2 (BSL). | Incompatible avec les SDK consoles et compliqué sur l'App Store. **Parade** : en tant que titulaire des droits, tu peux toujours double-licencier, à condition de garder la maîtrise des contributions (DCO ou CLA). | OpenRCT2, OpenMW |
| GPL-2.0-or-later | La plus proche de l'original | Version vieillissante, sans clause anti-tivoïsation ni clarifications sur les brevets | OpenTTD, fheroes2 |
| MIT | Simplicité, réutilisation maximale (articles, extraits de code) | N'importe qui peut faire un fork fermé et commercial | La plupart des moteurs indés |
| MPL-2.0 | Copyleft limité aux fichiers modifiés | Peu utilisée dans les jeux, demande plus d'explications | — |
| Apache-2.0 | MIT + clause brevets | La clause brevets n'apporte rien à un jeu | — |

**Décision validée : ✅ GPL-3.0-or-later**, avec un en-tête `SPDX-License-Identifier: GPL-3.0-or-later` dans chaque nouveau fichier.

### A2. Licence et distribution des assets (droits des artistes)

> [!IMPORTANT]
> **Droit d'auteur des artistes (Joël « Jojotonic » Mouclier & Guy-Roger Duvert) :**
> Leur accord de 2000 pour une diffusion open source **ne leur retire aucunement leur propriété intellectuelle**. En droit français (et international) :
> 1. **Droit moral** (art. L121-1 CPI) : perpétuel, inaliénable et imprescriptible — ils restent à jamais auteurs, avec obligation de les créditer (paternité) et de respecter leurs œuvres.
> 2. **Droits patrimoniaux** : leur consentement vaut **licence d'utilisation et de redistribution non exclusive** avec ZeGame, et non cession de propriété.

| Option | Pour | Contre |
|---|---|---|
| ★ **`fetch-assets` dès M0 + mention explicite de leurs droits dans `NOTICE.md`**, complété si possible par un accord écrit **CC BY-NC-SA 4.0** | Respecte intégralement leur propriété intellectuelle, débloque le dev immédiatement, et sécurise d'éventuelles releases « tout-en-un » ainsi que la phase 2 | Demande un message à Joël et Guy-Roger pour formaliser la CC BY-NC-SA (belle occasion pour l'article `javaetmoi.com`) |
| S'appuyer uniquement sur leur accord historique de 2000 + `fetch-assets` depuis la release v1.75 | Aucun blocage pour la phase 1 tant que les assets ne sont pas modifiés ni vendus | Périmètre juridique plus flou pour des œuvres dérivées (refonte 3D en phase 2, forks tiers) |

**Reco retenue : `fetch-assets` dès M0 + séparation stricte dans `LICENSE` / `NOTICE.md`** (code sous licence open source choisie par Antoine ; graphismes © Joël Mouclier et musiques © Guy-Roger Duvert distribués avec leur autorisation, tous autres droits réservés, ou sous CC BY-NC-SA 4.0 s'ils le confirment).

### A3. Nom, visibilité et emplacement du repo — ✅ Validé

- Repo créé : **`https://github.com/arey/zegame-reborn`**, conservé en **privé** dans un premier temps (jusqu'à M3/S4 ou la fin de la phase 1).
- Clone local cible : `/Users/arey/Dev/GitHub/perso/zegame-home/zegame-reborn`.

### A4. Historique Git

Constat : le dossier `sources/` du repo n'a que **3 commits, tous du 01/01/2020** (l'import initial). Il n'y a pas d'historique 1998-2001 à préserver.

| Option | Pour | Contre |
|---|---|---|
| ★ **Repartir de zéro** avec un premier commit « Import ZeGame v1.75 sources from arey/zegame@`<sha>` » | Simple, filiation documentée par le message de commit et le README | Les 3 commits de 2020 ne sont pas repris (aucune perte réelle) |
| `git filter-repo` de `sources/` | Garde les commits de 2020 | Complexité pour presque aucune valeur ajoutée |

Dans les deux cas, on enchaîne avec **un commit purement mécanique** (Latin-1 → UTF-8, CRLF → LF), pour que les commits de portage restent lisibles.

---

## B. Build et outillage

### B1. Langage et standard

| Option | Avis |
|---|---|
| ★ **C++20** | Supporté partout (Apple Clang, MSVC 2022, GCC ≥ 11) : `std::span`, `std::format`, concepts, `<bit>` (`std::endian` pour les lecteurs binaires) |
| C++23 | `std::expected` et `std::print` sont tentants, mais leur support est encore inégal selon les compilateurs et les versions de Xcode des runners CI |
| C++17 | Aucune raison de se priver de C++20 en 2026 |

### B2. Système de build

| Option | Avis |
|---|---|
| ★ **CMake ≥ 3.25 + `CMakePresets.json`** | Standard de fait. SDL3 est construit avec CMake. Ouverture directe dans CLion, VS Code, Visual Studio et Xcode (générateur). |
| Meson | Élégant, mais moins bien outillé côté IDE et Windows |
| xmake, Premake | Petites communautés |

### B3. Gestion des dépendances

| Option | Pour | Contre |
|---|---|---|
| ★ **CMake `FetchContent` avec `FIND_PACKAGE_ARGS`** | Zéro outil à installer : `cmake --preset macos && cmake --build` suffit. Utilise SDL3 du système s'il est présent, sinon le télécharge. | Premier build plus long (SDL3 compilé depuis les sources, environ 1 min) |
| vcpkg (mode manifest) | Cache binaire, versions figées, bien intégré à MSVC | Un outil de plus à installer et à expliquer |
| CPM.cmake | Surcouche pratique de FetchContent | Dépendance supplémentaire pour un gain faible ici |
| Conan | Puissant | Surdimensionné pour 4 dépendances |

Dépendances visées : **SDL3, miniaudio, Dear ImGui, Catch2**. Pas plus.

### B4. Tests

| Option | Avis |
|---|---|
| ★ **Catch2 v3** | Projet très actif, intégration CTest, BDD optionnel, *matchers*. Je change ma reco initiale : doctest est plus léger, mais sa maintenance a nettement ralenti. |
| doctest | Compilation la plus rapide, header unique |
| GoogleTest | Lourd, plutôt orienté entreprise |

Deux niveaux de tests :
- **tests de formats** : chargement de 100 % des assets réels ;
- **tests d'images de référence** : rendu déterministe d'une frame N, comparé à un PNG avec une tolérance.

### B5. Qualité de code

| Sujet | ★ Reco | Alternative |
|---|---|---|
| Formatage | **`clang-format` sur le nouveau code uniquement** (`platform/`, `tools/`). Le moteur d'origine n'est pas reformaté au début, pour garder des diffs lisibles. | Tout reformater d'un coup, en un commit mécanique, en fin de M6 |
| Analyse | Warnings stricts sur le nouveau code. **ASan et UBSan** dans un preset `debug-asan` exécuté en CI. `clang-tidy` est introduit progressivement. | — |
| Encodage | UTF-8 partout. Les textes de jeu en Latin-1 (`.zfs`, dialogues) sont convertis en UTF-8 **au chargement**. | Convertir les fichiers d'assets eux-mêmes (on casse la compatibilité avec les éditeurs d'origine) |

### B6. CI et packaging

| Plateforme | ★ Reco | Alternatives |
|---|---|---|
| macOS | `.app` **universal** (arm64 + x86_64) dans un `.dmg`, avec **signature ad hoc**. Gatekeeper affichera un avertissement, contourné par clic droit puis Ouvrir. | Notarisation (compte Apple Developer, 99 \$/an) : à envisager plus tard |
| Windows | `.zip` portable, MSVC x64 (+ arm64 presque gratuit) | Signature Azure Trusted Signing (payant) pour éviter l'avertissement SmartScreen |
| Linux | **AppImage** + `.tar.gz` | Flatpak sur Flathub (ultérieurement) |
| Web | Job Emscripten **expérimental**, sans blocage du build | — |

---

## C. Moteur

### C1. Format du framebuffer 🔄

Constat : le moteur possède **déjà une abstraction de format de pixel** (`PixelFormat.h` gère le 8, 16, 24 et 32 bits). Le 565 en dur se limite aux 5 routines ASM (réécrites de toute façon), à environ 20 accès `WORD*` dans 4 fichiers et à quelques couleurs de debug dans `MapLib.cpp`.

| Option | Pour | Contre |
|---|---|---|
| ★ **32 bits XRGB8888** | Les palettes 8 bits sont restituées **sans perte** (le 565 tronque à 5 ou 6 bits par canal). Les dégradés de nuit et de brouillard ne présentent plus de bandes. Le blending est plus propre. C'est le format natif des GPU, donc il prépare la phase 2. Le travail n'est fait qu'une fois. | Les couleurs sont légèrement différentes de l'original : plus fidèles aux BMP sources, mais pas identiques au pixel près à la vidéo |
| RGB565 | Fidélité au bit près, diff minimal | Il faudra refaire le travail pour la phase 2. Les bandes de couleur d'époque sont conservées. |

**Reco : 32 bits.** Les ombres et la translucidité sont réécrites directement en 8 bits par canal. La color key est déterminée à partir de l'index de palette, à la conversion.

### C2. Pipeline de rendu

| Option | Pour | Contre |
|---|---|---|
| ★ **Rendu CPU dans un framebuffer**, puis `SDL_Texture` en streaming et `SDL_Renderer` | Le code de dessin d'origine (`DDSurface::Draw*`) reste presque tel quel. Ombres et masques lisent les pixels de destination, ce qui est naturel sur CPU. Un CPU de 2026 fait ça sans effort, même en 1080p. | Ne profite pas du GPU (inutile pour du 2D de cette taille) |
| SDL_Renderer avec une texture par sprite | Blits accélérés par le GPU | Réécriture de toute la couche de dessin. Les ombres « lisant la destination » deviennent délicates. Ce n'est plus vraiment un portage. |
| SDL_GPU (shaders) | La voie royale pour la phase 2 (3D) | C'est la phase 2 |

**Reco : rendu CPU en phase 1.** Le passage au GPU fera partie de la refonte de la phase 2.

### C3. Cadence de la boucle 🔄

Constat : la logique est **liée au framerate** (33 images/s, réglables avec `+`/`-`, et attente active).

| Option | Pour | Contre |
|---|---|---|
| ★ **Logique en pas de temps fixe à 33 Hz (accumulateur), présentation en VSync** à la fréquence de l'écran, sans interpolation | Gameplay **identique** à l'original. Fluidité de présentation, plus d'attente active, CPU au repos. Pratique « Fix your timestep », compatible avec `SDL_AppIterate` et le web. | Le mouvement reste à 33 images/s (fidèle, mais pas « 120 Hz ») |
| Idem, **avec interpolation** du rendu | Mouvement fluide à 60, 120 ou 144 Hz | Demande de mémoriser l'état précédent de chaque entité, ce qui est intrusif. Plutôt pour plus tard ou pour la phase 2. |
| Logique à 60 Hz, constantes de vitesse recalibrées | Plus réactif | Les animations sprite par sprite sont calibrées pour 33 images/s : risque de changer le ressenti |

`+`/`-` restent disponibles en mode debug (modification du pas de la logique).

### C4. Résolution, ratio et mise à l'échelle 🔄

| Sujet | ★ Reco | Alternatives |
|---|---|---|
| Résolution interne | **Choisie automatiquement depuis la fenêtre** : hauteur de référence 480 ou 540, largeur libre. On voit plus de carte en largeur, comme fheroes2 ou OpenRCT2. | Modes fixes de l'original (640×480 à 1600×1200) via `.ini`, toujours disponibles |
| Ratio | **16:9 et ultra-large acceptés.** À vérifier en M3 : le HUD est-il positionné en dur ? La carte se *clippe*-t-elle correctement ? | 4:3 strict avec bandes noires, pour le mode « puriste » |
| Mise à l'échelle | **Entière si possible**, sinon **`SDL_SCALEMODE_PIXELART`** (SDL ≥ 3.4) : pixels nets, sans scintillement | `NEAREST` (scintille à l'échelle non entière), `LINEAR` (flou) |
| HiDPI et Retina | Activé (`SDL_WINDOW_HIGH_PIXEL_DENSITY`) | — |
| Plein écran | **Fenêtré sans bordure** (« borderless ») par défaut, avec Alt+Entrée ou F11 | Plein écran exclusif avec changement de mode vidéo, déconseillé en 2026 |

### C5. Audio

| Option | Pour | Contre |
|---|---|---|
| ★ **miniaudio** | Un seul header, licence MIT-0. Décodage **MP3 et WAV intégré**, mixage, volume, panoramique, streaming, **fonctionne sur le web**. Remplace DirectSound et mpglib (LGPL) d'un coup. | Une deuxième couche audio à côté de SDL (sans conflit) |
| SDL3_mixer | Cohérent avec l'écosystème SDL | Bibliothèque supplémentaire à compiler, avec ses propres dépendances de codecs |
| SDL3 audio brut + dr_mp3 et dr_wav | Minimaliste | Mixage et streaming sont à écrire soi-même |
| FMOD, Wwise | Standards de l'industrie | Propriétaires, incompatibles avec la GPL, surdimensionnés |

### C6. Contrôles 🔄

| Sujet | ★ Reco | Alternative |
|---|---|---|
| Architecture | **Couche d'« actions »** (`MoveUp`, `Run`, `Jump`, `Hit`, `Action`, `Weapon1`…) entre les périphériques et `AnalyseKeys`. Le code de jeu ne voit plus de touches. | Simple table `DIK_*` → `SDL_Scancode` (portage direct) |
| Clavier | **Raccourcis d'origine par défaut**, sur des scancodes positionnels : W reste « la touche à gauche de X » en AZERTY comme en QWERTY. **Remappage** dans le `.ini`. | — |
| Manette | `SDL_Gamepad`, base de mappings intégrée, configuration par défaut prête (stick et croix, A = saut…), **vibration** pour « BumpIntoWall » | — |

### C7. Texte, aide, debug et menu d'options 🔄

Constat : le texte GDI ne sert qu'à l'aide F1, au FPS (F2), au panneau de debug et au moniteur multijoueur.

| Option | Pour | Contre |
|---|---|---|
| ★ **Dear ImGui** (backends SDL3 officiels) pour F1, F2, les panneaux de debug et un **menu d'options** (résolution, plein écran, volumes, remappage) | Plus besoin de police bitmap, Unicode gratuit. Un menu d'options en jeu, c'est le standard attendu en 2026. Base réutilisable pour les **éditeurs de la phase 1.5**. | Le style de l'aide F1 diffère de l'original |
| Police bitmap 8×8 embarquée | Rendu fidèle au GDI d'époque | Pas de menu d'options, tout est à faire à la main |

### C8. Configuration et chemins

| Sujet | ★ Reco | Alternative |
|---|---|---|
| Assets | En lecture seule, à côté de l'exécutable ou dans `Contents/Resources` du `.app` (`SDL_GetBasePath`), plus `--data <dir>` | Variable d'environnement `ZEGAME_DATA` |
| Config utilisateur | `ZeGame.ini` copié au premier lancement dans **`SDL_GetPrefPath("arey","ZeGame")`** (`~/Library/Application Support/…`, `%APPDATA%`, `~/.local/share`), puis surchargé par les options en ligne de commande | Écrire à côté de l'exe, comme en 2000 : interdit dans un `.app` signé ou dans `Program Files` |
| Dialogue de setup | **Supprimé** : remplacé par le `.ini`, la ligne de commande et le menu d'options ImGui | — |
| Noms de fichiers | Résolution **insensible à la casse**, `\` → `/` | Renommer les assets (casse la compatibilité avec les éditeurs) |

### C9. Logs et erreurs

| Sujet | ★ Reco | Alternative |
|---|---|---|
| Logs | **`SDL_Log*` par catégories** (gfx, audio, script, IA…) + `std::format`, avec un fichier de log dans le PrefPath | spdlog, pratique mais c'est une dépendance de plus |
| Les 147 `MessageBoxA` | Macro `ZG_WARN` → simple log. **`ZG_FATAL`** → log + `SDL_ShowSimpleMessageBox` + arrêt propre. | Tout conserver en boîte modale (pénible, et bloquant en CI) |
| `_asm int 3` | `SDL_TriggerBreakpoint()` en debug, ignoré en release | — |

### C10. Migration de MFC `CString` (environ 150 usages)

| Option | Avis |
|---|---|
| ★ **Shim `CString` minimal** (sur `std::string`), puis migration au fil de l'eau | Diffs limités pendant le portage, donc moins de risque de régression |
| Remplacement direct par `std::string` | Plus propre tout de suite, mais un gros diff difficile à relire en M1 |

---

## D. Récapitulatif

| # | Décision | ★ Recommandation | Alternative |
|---|---|---|---|
| A1 | Licence du code | ✅ **GPL-3.0-or-later** | MIT |
| A2 | Assets | ✅ `fetch-assets` + `NOTICE.md` (+ CC BY-NC-SA en parallèle) | Distribution séparée seulement |
| A3 | Repo | ✅ `arey/zegame-reborn`, **privé** pour l'instant | Public dès M0 |
| A4 | Historique | Repartir de zéro + commit d'import référencé | filter-repo |
| B1 | Standard | C++20 | C++23 |
| B2 | Build | CMake + presets | Meson |
| B3 | Dépendances | FetchContent (+ SDL3 du système si présent) | vcpkg |
| B4 | Tests | Catch2 v3 + images de référence | doctest |
| B5 | Qualité | clang-format sur le nouveau code, ASan et UBSan en CI | Reformatage global |
| B6 | Packaging | dmg universal ad hoc, zip Windows, AppImage | Notarisation, Flatpak |
| C1 | Framebuffer 🔄 | 32 bits XRGB8888 | RGB565 |
| C2 | Rendu | CPU → texture en streaming | SDL_GPU (phase 2) |
| C3 | Cadence 🔄 | Logique à 33 Hz fixe + VSync | Interpolation |
| C4 | Affichage 🔄 | Largeur libre (16:9), PIXELART, borderless | 4:3 strict |
| C5 | Audio | miniaudio | SDL3_mixer |
| C6 | Contrôles 🔄 | Couche d'actions, remappage, manette | Table DIK → scancode |
| C7 | UI 🔄 | Dear ImGui (aide, debug, options) | Police bitmap 8×8 |
| C8 | Chemins | BasePath + PrefPath, sans dialogue de setup | À côté de l'exe |
| C9 | Erreurs | SDL_Log + ZG_FATAL | spdlog |
| C10 | CString | Shim puis std::string | Remplacement direct |

### Concessions à l'iso-fonctionnel 🔄 — ✅ Validées

- **Couleurs en 32 bits** : plus fidèles aux sources, mais pas identiques au pixel près au 565 d'époque.
- **Écran large** : on voit plus de carte en largeur. Le 4:3 reste disponible en option.
- **Aide F1 et panneaux de debug sous ImGui**, et un **menu d'options** qui n'existait pas.
- **Remappage et manette** de série.
- **Plus de dialogue de setup** au lancement.
- Config dans le dossier utilisateur au lieu du dossier du jeu.
- **Hors périmètre** (déjà acté) : multijoueur, éditeurs.

**Inchangé** : gameplay, vitesse du jeu (33 Hz), niveaux, scripts, sons, musiques, raccourcis par défaut.
