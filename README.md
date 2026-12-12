# Word Search OCR

Application C qui lit l'image d'une grille de mots mêlés, la découpe,
reconnaît les lettres avec un réseau de neurones et affiche la grille résolue.
L'interface (GTK 3) montre chaque étape du traitement.

## Prérequis

Sous Debian ou Ubuntu :

```bash
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev \
    libgtk-3-dev
```

## Compilation et lancement

Depuis la racine du projet :

```bash
make
./ocr [poids]
```

`poids` est le fichier du réseau entraîné (`weights.bin` par défaut). Sans lui,
toutes les étapes jusqu'au découpage fonctionnent, mais pas la reconnaissance.
Les images des lettres sont écrites dans `out/`.

```bash
make clean      # supprime les exécutables, les .o et out/
make network    # ./train et ./recognize
make grid       # ./splitter, découpe de la grille seule
make wordlist   # ./wordlist_test, découpe de la liste de mots seule
```

## Utilisation

1. **Open an image** : choisir une image (exemples dans `test/`).
2. Cocher si besoin **Noise reduction** et **Contrast**. Décocher
   **Automatic deskew** pour saisir l'angle de rotation à la main.
3. **Run** : lance toutes les étapes. La liste de gauche montre chaque étape
   (✓ réussie, ✗ échouée, · non atteinte) ; cliquer sur une étape affiche son
   image. Une étape échouée affiche la raison.
4. **Save** : enregistre l'étape affichée en PNG (l'étape **Solved** donne la
   grille résolue).

## Organisation du projet

- `src/main.c` : point d'entrée, charge le réseau et ouvre l'interface.
- `src/gui.c` : interface GTK, affiche uniquement les résultats.
- `src/pipeline.c` : enchaînement des étapes, sans code d'interface.
- `src/Image_processing.c` : niveaux de gris, binarisation, rotation, filtres.
- `src/grid_split.c`, `src/wordlist_split.c` : découpage de la grille et des
  mots.
- `src/network.c`, `src/train.c`, `src/recognize.c` : réseau de neurones.
- `src/puzzle.c` : reconstruction de la grille et des mots, recherche des mots.
- `include/` : en-têtes. `test/` : images d'essai.

## réseau de neurones

réseau de neurones avec 2 neurones dans la couoche d'entrée qui peuvent être 0 ou 1,
1 couche cachée avec 3 neurones et 1 neurone dans la couche de sortie.
Le réseau de neurones a pour but d'apprendre la fonction logique xnor.

## Prérequis
Sous Debian ou ubuntu, installez make et gcc.

## Compilation et lancement
entrer dans 'xnor/' et tapez 'make all' et './xnor', ne pas oublier make clean après utilisation

## Utilisation
1. Le programme affiche sur la console les biais et les poids générés aléatoirement (entre -1 et 1)
2. Le programme affiche sur la console le résultat de la fonction de perte toutes les 1000 époques (forcément décroissante)
3. Le programme crée un fichier et met dans celui-ci les résultats de sortie de toutes les propagations avant avec les poids et biais modifiés
