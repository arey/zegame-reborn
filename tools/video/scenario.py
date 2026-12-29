# SPDX-License-Identifier: GPL-3.0-or-later
#
# What the presentation video shows: the takes to film, how they are cut, and the words on screen.
# To change the video, this is normally the only file to edit.

# --- Takes -------------------------------------------------------------------------------------
# film.py starts the game with `args`, waits for it, records `seconds` of it, and plays `keys` from
# the first second of the recording:
#   hold KEY S    keep a key down for S seconds       wait S      do nothing for S seconds
#   click X Y     move the mouse there, then click    move X Y    move the mouse there
# Key names are those of xdotool. `until` names a check of film.py, for what the game draws by lot.
# Up again after the vase: the hero must face the ogre that comes out of it.
FIGHT = "hold Up 0.12; hold x 0.12; wait 1.6; hold Up 0.12" + "; hold x 0.12; wait 0.3" * 20

TAKES = {
    "jars": dict(args="--level New.niv --start 13,46", seconds=13,
                 keys="hold 2 0.1; hold Up 0.3; wait 2.0; hold x 0.12"),
    "old": dict(args="--level New.niv --4-3", seconds=6,
                keys="hold Left 0.8; wait 0.2; hold Right 1.6"),
    "walk": dict(args="--level New.niv --start 56,58", seconds=9, keys="hold Down 6"),
    # The ogre of the vase may walk away: filmed again until it hits back.
    "fight": dict(args="--level New.niv --start 31,33", seconds=12, until="blows", keys=FIGHT),
    "renegades": dict(args="--level New.niv --start 70,56", seconds=15,
                      keys="hold Down 0.9; hold Right 0.5"),
    # The robot kills one time in three: filmed again until it does.
    "robot": dict(args="--level New.niv --start 25,82", seconds=9, until="death",
                  keys="hold Up 0.12; wait 0.4; hold x 0.12; wait 3.6; hold k 0.12"),
    # Night falls at a random time after F8. The take is cut to begin 1.5 s before.
    "night": dict(args="--level New.niv", seconds=75, until="night",
                  keys="hold F8 0.12" + "; hold Left 0.7; wait 1.5; hold Right 0.7; wait 1.5" * 16),
    "menu": dict(args="--level New.niv", seconds=7, mouse=True,
                 keys="hold Escape 0.12; wait 0.5; move 300 200; wait 0.4; click 372 121"),
    "milia": dict(args="--level Milia.niv", seconds=9, keys="hold Down 1.4; wait 0.3; hold Left 1"),
    "editor": dict(kind="editor", seconds=26),
    # The map that the "editor" take has just drawn.
    "own": dict(args="--level _essai.niv", seconds=9, home="editor",
                keys="hold Left 1; wait 0.4; hold Right 0.6"),
    "web": dict(kind="browser", seconds=11),
    "phone": dict(kind="browser", seconds=9),
}

# --- Cut ---------------------------------------------------------------------------------------
# picture: "full" (the whole game picture), an integer (zoomed 1.5 times, from that line of the
# picture down), "smooth" (editor, menu, browser) or "phone" (in the drawing of a phone).
# text: when it comes and goes, in seconds from the start of the shot.
# joined: "start" or "end", no fade on that side, for two shots that share one text or one action.
SHOTS = [
    dict(take="jars", start=1.0, length=7.5, picture=62, text=(3.7, 7.1),
         fr=("Neuf bocaux, neuf ogres", "Il ne fallait pas y toucher"),
         en=("Nine jars, nine ogres", "You should not have touched them")),
    dict(card="title", length=3.6),
    dict(take="old", start=0.4, length=3.6, picture="full", text=(0.3, 3.4),
         fr=("À l’époque", "Sous Windows, en image 4:3"),
         en=("Back in the day", "On Windows, with a 4:3 picture")),
    dict(take="walk", start=1.0, length=7.0, picture="full", text=(0.5, 4.8),
         fr=("De retour en 2026", "Un monde de mines et de vapeur"),
         en=("Back again in 2026", "A world of mines and steam")),
    dict(take="fight", start=0.9, length=9.7, picture=62, text=(3.0, 7.7),
         fr=("Les ogres rendent les coups", "Au poing, à l’épée ou à la pétoire"),
         en=("The ogres hit back", "Fight with fists, sword or gun")),
    dict(take="renegades", start=0.8, length=11.0, picture="full", text=(5.6, 10.2),
         fr=("Gare aux pièges", "Huit nains renégats surgissent autour de vous"),
         en=("Watch out for traps", "Eight renegade dwarves spring up around you")),
    dict(take="robot", start=0.5, length=4.6, picture=60, text=(1.6, 4.6), top=True, joined="end",
         fr=("Mourir...", "Ce robot tue une fois sur trois"),
         en=("Die...", "This robot kills one time in three")),
    dict(take="robot", start=5.1, length=3.2, picture=60, text=(0.0, 2.9), top=True, joined="start",
         fr=("... et revivre", "Une touche suffit"),
         en=("... and live again", "One key is all it takes")),
    dict(take="night", start=0.0, length=7.0, picture="full", text=(1.8, 6.4),
         fr=("Le jour, la nuit", "À activer avec la touche F8"),
         en=("Day and night", "Press F8 to turn it on")),
    dict(take="menu", start=0.6, length=4.4, picture="smooth", text=(0.4, 4.4), joined="end",
         fr=("Trois cartes à explorer", "On en change depuis le menu"),
         en=("Three maps to explore", "Switch from the menu")),
    dict(take="milia", start=0.3, length=4.2, picture="full", text=(0.0, 2.6), joined="start",
         fr=("Trois cartes à explorer", "On en change depuis le menu"),
         en=("Three maps to explore", "Switch from the menu")),
    dict(take="editor", start=0.3, length=21.0, picture="smooth", speed=1.65, text=(0.6, 5.6),
         fr=("Dessinez votre carte", "Les décors et les personnages se posent à la souris"),
         en=("Draw your own map", "Place scenery and characters with the mouse")),
    dict(take="own", start=0.4, length=4.6, picture="full", text=(0.3, 4.2),
         fr=("Puis jouez-la aussitôt", "Un clic suffit pour l’essayer"),
         en=("Then play it right away", "One click is enough to try it")),
    dict(take="web", start=0.7, length=7.4, picture="smooth", text=(2.6, 7.0),
         fr=("Dans le navigateur", "Sans rien installer"),
         en=("In your browser", "Nothing to install")),
    dict(take="phone", start=0.8, length=5.0, picture="phone", text=(0.3, 4.7),
         fr=("Et sur téléphone", "Avec des commandes tactiles"),
         en=("And on your phone", "With touch controls")),
    dict(card="end", length=7.5),
]

TITLE = {"fr": ("Un jeu de rôle français", "1998 - 2001"),
         "en": ("A French role-playing game", "1998 - 2001")}

END = {
    "fr": dict(title="Jouez maintenant", address="arey.github.io/zegame-reborn",
               lines=("macOS · Windows · Linux · Android · navigateur", "Jeu gratuit, code libre"),
               credits=("Code : Antoine Rey", "Graphismes : Joël « Jojotonic » Mouclier",
                        "Musique : Guy-Roger Duvert")),
    "en": dict(title="Play now", address="arey.github.io/zegame-reborn",
               lines=("macOS · Windows · Linux · Android · browser", "Free to play, open source"),
               credits=("Code: Antoine Rey", "Graphics: Joël “Jojotonic” Mouclier",
                        "Music: Guy-Roger Duvert")),
}

# Starts after the first shot, which keeps only the sounds of the game.
MUSIC = "Muzik/plaine.mp3"

# --- Thumbnails --------------------------------------------------------------------------------
# frame: take, second, then left, top and width of the part of the picture to show.
THUMBNAILS = {
    "nain": dict(frame=("walk", 1.5, 160, 60, 640)),
    "duel": dict(frame=("fight", 5.9, 320, 175, 216), fr=("Il est", "de retour"), en=("It’s", "back")),
    "cercle": dict(frame=("jars", 5.0, 220, 112, 520), fr="1 héros, 9 ogres", en="1 hero, 9 ogres"),
}
