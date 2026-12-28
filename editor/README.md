# Éditeur de cartes : mode d'emploi

L'éditeur crée des cartes pour ZeGame, sous macOS, Windows, Linux et dans le navigateur. Il ne modifie jamais les cartes du jeu.

![L'éditeur, avec l'onglet Personnages](images/editeur.webp)

## Ouvrir l'éditeur

Dans le jeu, ouvrir le menu (Échap) et cliquer sur « Éditeur de cartes ». Autres chemins :

- **Windows** : `ZeGame-Editeur.exe`, à côté de `ZeGame.exe`.
- **Linux** : `./ZeGame-*.AppImage --editor`.
- **macOS**, dans le Terminal : `/Applications/ZeGame.app/Contents/MacOS/ZeGame --editor`.
- **Dans le navigateur** : la page `editeur.html`, <https://arey.github.io/zegame-reborn/editeur.html>. Voir [Dans le navigateur](#dans-le-navigateur).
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
| Vérifier la carte | F6 |

## Les personnages

- **Héros** : sa case est le départ de la partie. Sans héros, la partie commence près du coin haut de la carte.
- **Ogre** : se promène, et riposte si on le frappe.
- **Moine, nain, bûcheron, renégat** : restent sur place.

## Faire réagir la carte

![Une zone reliée à une table piégée](images/zones.webp)

Un décor sélectionné montre son « Action », et le menu propose celles qu'il peut avoir :

| Décor | Actions |
|---|---|
| Vase (`bocal1`) | Vase à l'ogre, vase au renégat, vase piégé, vase qui suit |
| Robot (`robot`) | Robot de garde (avec une zone), robot qui riposte, robot invincible |
| Locomotive (`loco`) | Locomotive qui fume |
| N'importe lequel, avec une zone | Piège aux trois ogres, met les nains au travail, cercle de renégats, bourrasques |

Une zone est une partie du sol. Quand quelqu'un y marche, elle prévient les décors qui lui sont reliés. Pour un piège :

1. Sous « Décors », sélectionner un décor, puis choisir « Piège aux trois ogres ».
2. Cliquer sur « Dessiner sa zone », puis tirer avec la souris sur la carte. La zone est reliée au décor.
3. Tester la carte et marcher dans la zone. Le jeu regarde les zones toutes les trois secondes : la réaction peut se faire attendre.

Sous « Zones », on dessine des rectangles et des cercles, on les déplace en les tirant, et on les agrandit par leurs carrés blancs. « Relier un décor » attend un clic sur le décor voulu. « Met les nains au travail » et « cercle de renégats » ne servent qu'avec une seule zone par carte.

## Vérifier la carte

« Vérifier » (F6) cherche ce qui ne marcherait pas : une action sans sa zone, une zone où personne ne peut aller, un départ dans un mur... Cliquer sur une remarque montre l'endroit. « Tester la carte » fait la même recherche, et n'interrompt que s'il y a quelque chose à corriger.

## Donner une carte à quelqu'un

« Fichier > Montrer le dossier de mes cartes » ouvre le dossier où elles sont rangées. Une carte se compose de trois fichiers, à garder ensemble :

- `MaCarte.niv` : les sols, les décors et les zones ;
- `MaCarte.LiL` : la liste des décors utilisés ;
- `MaCarte.ini` : le départ du héros et les personnages, modifiable dans un éditeur de texte.

L'autre joueur les copie dans son propre dossier, puis choisit la carte dans le menu du jeu.

Dans le navigateur, « Fichier > Télécharger la carte » donne ces trois fichiers dans un `.zip`, telle que la carte est à l'écran. « Fichier > Importer une carte » lit ce `.zip`, ou les fichiers eux-mêmes, qu'on peut aussi déposer sur la page. Une carte passe ainsi du navigateur à l'éditeur installé, et inversement. L'import ne remplace rien : si le nom est déjà pris, la nouvelle carte s'appelle `MaCarte-2`.

## Dans le navigateur

L'éditeur s'utilise de la même façon, à quelques différences près :

- Les cartes restent dans ce navigateur, sur cet ordinateur. Elles apparaissent dans le menu du jeu ouvert à la même adresse. Effacer les données du site les efface aussi : garder une copie des cartes importantes avec « Fichier > Télécharger la carte ».
- « Tester la carte » ouvre le jeu dans un autre onglet, qui resservira au test suivant. Si le navigateur bloque cet onglet, un lien apparaît en bas de la page. Le son commence au premier clic ou à la première touche.
- Un seul éditeur s'ouvre à la fois : un deuxième onglet attend la fermeture du premier.
- Ctrl+N ouvre une fenêtre du navigateur : passer par « Fichier > Nouvelle carte ».

## Limites

- Un nom de carte a 14 caractères au plus : lettres sans accent, chiffres, `-` et `_`.
- Une carte mesure 500 cases de côté au plus.
- Les actions sont celles du jeu d'origine : l'éditeur ne permet pas d'en écrire de nouvelles.
- L'éditeur n'existe pas sur Android. Dans le navigateur, il demande un ordinateur, avec une souris.
