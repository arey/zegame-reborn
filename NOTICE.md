# Droits d'auteur et licences

## Code source

ZeGame (1998-2001) et ZeGame Reborn (2026) : copyright © 1998-2026 **Antoine Rey**.
Distribué sous licence **GNU General Public License v3.0 ou ultérieure** (`GPL-3.0-or-later`), voir [LICENSE](LICENSE).

### Code tiers archivé

Le dossier `legacy/` contient des fichiers dont Antoine Rey n'est pas l'auteur. Ils gardent leur licence d'origine, ne sont pas couverts par la GPL ci-dessus et ne sont jamais compilés :

- `legacy/win32_directx/MPGLIB/` : décodeur MP3 mpglib / mpg123, sous LGPL.

## Graphismes

Sprites, animations, tuiles isométriques, décors, interface et artworks contenus dans les archives `.zgp` et les ressources associées : copyright © 1998-2001 **Joël « Jojotonic » Mouclier**.

L'artiste conserve tous ses droits intellectuels (droit moral et droits patrimoniaux). La distribution est autorisée dans le cadre du jeu ZeGame. Toute extraction, modification commerciale ou réutilisation dans un autre projet demande son autorisation préalable.

Les images de la page web (`web/images/`), du README (`docs/images/`) et du mode d'emploi de l'éditeur (`editor/images/`) viennent de ces graphismes et suivent les mêmes conditions : logo, animations et captures du jeu, et écran de chargement d'origine. Le logo et l'écran de chargement ont été agrandis par des outils d'IA (Real-ESRGAN, SwinIR), puis l'écran de chargement a été retouché (lumière, couleurs). L'icône du site (`favicon.ico`, `favicon.svg`, `touch-icon.png`) et celle du jeu (`game/icons/App.*`) ont été dessinées pour ce portage, d'après le nain du logo.

## Polices de la page web

Alegreya, Alegreya Sans et Grenze Gotisch (`web/fonts/`), sous SIL Open Font License 1.1 : voir [OFL.txt](web/fonts/OFL.txt).

## Musiques

`plaine.mp3`, `machines.mp3` et compositions originales : copyright © 1998-2001 **Guy-Roger Duvert**.

Le compositeur conserve tous ses droits intellectuels (droit moral et droits patrimoniaux). La distribution est autorisée dans le cadre du jeu ZeGame. Toute réutilisation hors de ZeGame demande son autorisation préalable.

## Où sont les données du jeu ?

Les données (`.zgp`, `Levels/`, `Muzik/`) ne sont pas stockées dans ce dépôt. `./scripts/fetch-assets.sh` les récupère depuis la release `v1.75` de <https://github.com/arey/zegame>. Les paquets à télécharger (`.dmg`, `.zip`, AppImage) les contiennent, dans le cadre du jeu et aux conditions ci-dessus.
