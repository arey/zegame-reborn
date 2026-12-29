# Vidéo de présentation

Ces scripts refont la vidéo de présentation du jeu, en français et en anglais, sans personne au clavier : ils lancent le jeu sur un écran caché, jouent les scènes, puis montent les images avec les textes et la musique. Résultat en ligne : [en français](https://www.youtube.com/watch?v=w2GoGBSNrMU), [en anglais](https://www.youtube.com/watch?v=sCzX8ktiyTU).

## Préparer

Il faut Linux (Ubuntu ou Debian, une machine virtuelle convient), et :

```bash
sudo apt install xvfb openbox xdotool pulseaudio pulseaudio-utils ffmpeg nodejs npm
pip install "pillow>=11.3" fonttools brotli
npm install --global playwright && npx playwright install chromium
export NODE_PATH="$(npm root --global)"
./scripts/fetch-assets.sh
cmake --preset linux && cmake --build --preset linux
```

Node et Playwright ne servent qu'aux deux scènes du navigateur.

## Refaire la vidéo

```bash
tools/video/film.py          # filme les 13 prises, en 5 minutes environ
tools/video/montage.py       # monte les deux vidéos
tools/video/thumbnails.py    # dessine les vignettes YouTube
```

Tout arrive dans `build/video/`, hors de Git : les prises dans `takes/`, les vignettes dans `thumbnails/`, et les vidéos `ZeGame-Reborn-FR.mp4` et `ZeGame-Reborn-EN.mp4`, chacune avec une planche d'images `.jpg`.

Pour ne refaire qu'une partie : `film.py robot night`, `montage.py en`.

| Variable | Rôle | Par défaut |
|---|---|---|
| `ZG_BUILD` | Dossier de compilation | `build/linux` |
| `ZG_VIDEO_DIR` | Dossier des prises et des vidéos | `build/video` |
| `ZG_SITE` | Page filmée dans le navigateur | Le site public |

## Changer la vidéo

Tout est dans `scenario.py` : les prises et leurs touches (`TAKES`), le découpage et les textes (`SHOTS`), les cartons de début et de fin, la musique, les vignettes. Après un changement de texte ou de découpage, `montage.py` suffit.

Pour une nouvelle scène, ajouter une prise dans `TAKES`, la filmer seule, regarder à quelle seconde l'action arrive, puis ajouter un plan dans `SHOTS`.

## Vérifier avant de publier

1. Regarder la planche `.jpg`, puis la vidéo entière avec le son. `montage.py` affiche la durée, le volume (viser −14 LUFS) et la crête.
2. Chaque scène doit se comprendre seule : l'action montre d'où vient un ennemi, le texte ne la cache pas.
3. Un défaut d'affichage se corrige dans le jeu, pas au montage : la vidéo a déjà révélé le menhir que le héros semblait traverser.
4. Les vignettes prennent une image à une seconde précise : après de nouvelles prises, les regarder et ajuster `THUMBNAILS`.

## Pièges

- **540 lignes** : à 480, l'image est agrandie de travers et devient floue.
- **openbox** : sans gestionnaire de fenêtres, l'image du jeu est rognée.
- **Hasard** : le robot tue une fois sur trois, l'ogre du vase s'éloigne parfois et la nuit tombe quand elle veut. `film.py` recommence ces prises jusqu'à la bonne (`until`).
- **Éditeur** : la prise clique à des endroits fixes de la fenêtre. Si ses boutons bougent, revoir `film_editor` dans `film.py`.
- **Navigateur** : la prise montre le site public, pas la version en cours.
