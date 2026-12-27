# Éditeur de cartes : mode d'emploi

L'éditeur crée des cartes pour ZeGame, sous macOS, Windows et Linux. Il ne modifie jamais les cartes du jeu.

![L'éditeur, avec l'onglet Personnages](images/editeur.webp)

## Ouvrir l'éditeur

Dans le jeu, ouvrir le menu (Échap) et cliquer sur « Éditeur de cartes ». Autres chemins :

- **Windows** : `ZeGame-Editeur.exe`, à côté de `ZeGame.exe`.
- **Linux** : `./ZeGame-*.AppImage --editor`.
- **macOS**, dans le Terminal : `/Applications/ZeGame.app/Contents/MacOS/ZeGame --editor`.
- **Depuis les sources** : `zegame-editor`, compilé à côté de `zegame`.

## Votre première carte

1. Choisir « Nouvelle carte », puis ses dimensions. Pour partir d'une carte existante, choisir plutôt une carte du jeu dans la liste : vos changements iront dans une copie.
2. À droite, sous « Sols », choisir un sol, puis cliquer sur la carte. Tirer avec la souris pour peindre.
3. Sous « Décors », placer les arbres, les maisons et les objets. Le cadre sous la souris est vert quand la place est libre, orange quand le décor en recouvre un autre, rouge quand il ne tient pas.
4. Sous « Personnages », placer le départ du héros et ceux qui habitent la carte. Il faut une case libre, où l'on peut marcher.
5. Cliquer sur « Tester la carte » (F5). Le jeu s'ouvre dans une autre fenêtre, sans qu'il soit nécessaire d'enregistrer. Le fermer avant de tester de nouveau.
6. Enregistrer (Ctrl+S). La carte apparaît dans le menu du jeu, à la ligne « Vos cartes ».

Les outils ne touchent qu'à l'onglet choisi : pour effacer un arbre, il faut être sous « Décors ».

## Souris et raccourcis

Sur Mac, Cmd remplace Ctrl.

| Action | Geste |
|---|---|
| Parcourir la carte | Défilement, ou clic droit tiré |
| Agrandir, réduire | Ctrl + défilement, pincement, `+` et `-` |
| Taille réelle, toute la carte | `1`, `0` |
| Sélectionner, placer, effacer | `V`, `P`, `E` |
| Déplacer un objet | Le tirer, avec l'outil « Sélectionner » |
| Superposer en partie deux décors | Maj + clic |
| Supprimer l'objet sélectionné | Suppr |
| Annuler, rétablir | Ctrl+Z, Ctrl+Maj+Z |
| Grille, cases où l'on ne passe pas | `G`, `B` |
| Nouvelle carte, ouvrir, enregistrer | Ctrl+N, Ctrl+O, Ctrl+S |
| Tester depuis le départ du héros | F5 |
| Tester depuis le milieu de l'écran | Maj+F5 |

## Les personnages

- **Héros** : sa case est le départ de la partie. Sans héros, la partie commence près du coin haut de la carte.
- **Ogre** : se promène, et riposte si on le frappe.
- **Moine, nain, bûcheron, renégat** : restent sur place.

## Donner une carte à quelqu'un

« Fichier > Montrer le dossier de mes cartes » ouvre le dossier où elles sont rangées. Une carte se compose de trois fichiers, à garder ensemble :

- `MaCarte.niv` : les sols et les décors ;
- `MaCarte.LiL` : la liste des décors utilisés ;
- `MaCarte.ini` : le départ du héros et les personnages, modifiable dans un éditeur de texte.

L'autre joueur les copie dans son propre dossier, puis choisit la carte dans le menu du jeu.

## Limites

- Un nom de carte a 14 caractères au plus : lettres sans accent, chiffres, `-` et `_`.
- Une carte mesure 500 cases de côté au plus.
- Les zones et les scripts ne se modifient pas encore. Ceux d'une carte copiée du jeu sont conservés.
- L'éditeur n'existe pas dans le navigateur ni sur Android.
