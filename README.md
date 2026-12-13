# OCR Word Search Solver

Programme en C qui lit l'image d'une grille de mots mêlés, la découpe,
reconnaît les lettres avec un réseau de neurones, résout la grille et affiche
le résultat. Une interface GTK 3 permet de suivre et d'enregistrer chaque
étape du traitement.

Projet S3, EPITA : Julien Allane-Allion, Lucas Bret, Josias Legesse.

## Fonctionnalités

- **Prétraitement** : niveaux de gris, réduction du bruit (filtre médian),
  amélioration du contraste, binarisation adaptative (seuil local) ou globale
  (Otsu).
- **Rotation** : détection automatique de l'inclinaison, ou angle saisi à la
  main.
- **Détection** : repérage de la grille et de la liste de mots.
- **Découpage** : chaque case de la grille et chaque lettre de la liste est
  enregistrée en image 28 x 28 dans `out/`.
- **Reconnaissance** : réseau de neurones (784 entrées, 128 neurones cachés,
  26 sorties, une par lettre).
- **Reconstruction** de la grille et de la liste de mots.
- **Résolution** : recherche de chaque mot dans les 8 directions.
- **Affichage** de la grille résolue, chaque mot entouré dans sa propre
  couleur, et **enregistrement** du résultat en PNG.
- **Interface graphique** qui enchaîne toutes ces étapes.

## Nouveautés depuis la première soutenance

- L'interface SDL2 est remplacée par une interface **GTK 3** : sélecteur de
  fichier natif, options cochables, liste des étapes, barre d'état.
- Tout le traitement passe par `pipeline.c` : un seul appel lance les 8 étapes
  et garde le résultat de chacune.
- Rotation **automatique**, réduction du bruit et binarisation **adaptative**.
- Réseau de neurones complet : programme d'entraînement et reconnaissance des
  lettres de la grille et de la liste.
- Reconstruction de la grille et des mots, résolution, affichage et
  enregistrement de la grille résolue.
- Le solveur en ligne de commande partage le code de recherche de
  l'interface.

## Prérequis

Sous Debian ou Ubuntu :

```bash
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev \
    libgtk-3-dev
```

## Compilation

Depuis la racine du projet :

```bash
make            # construit ./ocr (interface) et ./solver
make clean      # supprime les exécutables, les .o et out/
```

Autres cibles :

| Commande        | Programme(s)              | Rôle                                   |
| --------------- | ------------------------- | -------------------------------------- |
| `make gui`      | `ocr`                     | Interface graphique                    |
| `make solver`   | `solver`                  | Solveur en ligne de commande           |
| `make network`  | `train`, `recognize`      | Entraînement et test du réseau         |
| `make grid`     | `splitter`                | Découpage de la grille seule           |
| `make wordlist` | `wordlist_test`           | Découpage de la liste de mots seule    |

Le code est compilé avec `-Wall -Wextra -Wvla -Werror -std=c99 -pedantic`.

## Utilisation de l'interface

```bash
./ocr [poids]
```

`poids` est le fichier du réseau entraîné (`weights.bin` par défaut). Sans
lui, toutes les étapes jusqu'au découpage fonctionnent, mais pas la
reconnaissance. Lancer le programme depuis la racine du projet : les images
des lettres sont écrites dans `out/`.

1. **Open an image** : choisir une image (exemples dans `test/`, niveaux 1 à
   3).
2. Choisir les options :
   - **Noise reduction** : filtre médian 3 x 3.
   - **Contrast** : étirement du contraste.
   - **Black and white** : seuil adaptatif (par défaut) ou global (Otsu).
   - **Automatic deskew** : décocher pour saisir l'angle dans **Angle**
     (-180 à 180 degrés).
3. **Run** : lance les 8 étapes. La liste de gauche montre chaque étape
   (✓ réussie, ✗ échouée, · non atteinte) avec une ligne d'information.
   Cliquer sur une étape affiche son image ; une étape échouée affiche la
   raison.
4. **Save** : enregistre l'étape affichée en PNG. L'étape **Solved** donne la
   grille résolue (`solved.png`).

Les 8 étapes : Grayscale, Cleaned, Black and white, Rotated, Detection
(grille en rouge, liste en bleu), Letters (toutes les lettres découpées),
Recognized (grille et mots lus ; une lettre illisible apparaît en `?` rouge),
Solved.

## Solveur en ligne de commande

```bash
./solver fichier_grille mot
```

`fichier_grille` contient une ligne de lettres par rangée de la grille. Le
programme affiche `(x0,y0)(x1,y1)`, la colonne et la rangée de la première et
de la dernière lettre (à partir de 0, en haut à gauche), ou `Not found`. Le
mot peut être en minuscules.

```bash
$ ./solver test/grid.txt HORIZONTAL
(0,0)(9,0)
$ ./solver test/grid.txt hello
(9,8)(5,8)
```

## Réseau de neurones

```bash
./train dossier_donnees fichier_poids [epoques] [taux]
./recognize fichier_poids dossier_cases rangees colonnes
```

- `train` : `dossier_donnees` contient un dossier par lettre (`A` à `Z`) avec
  des images `00001.png`, `00002.png`... Par défaut 30 époques et un taux
  d'apprentissage de 0,05. Une image sur 10 est gardée pour mesurer la
  précision.
- `recognize` : lit les cases `cell_RR_CC.png` écrites par le découpage et
  affiche la grille reconnue.

## Preuve de concept : XNOR

Le dossier `xnor/` contient le petit réseau de la première soutenance :
2 entrées (0 ou 1), une couche cachée de 3 neurones et 1 sortie, qui apprend
la fonction logique XNOR.

```bash
cd xnor
make
./xnor
make clean
```

Le programme affiche les poids et biais tirés au hasard (entre -1 et 1), puis
la perte toutes les 1000 époques. Les sorties du réseau entraîné sont écrites
dans le fichier `results`.

## Organisation du projet

| Fichier                                     | Rôle                                                    |
| ------------------------------------------- | ------------------------------------------------------- |
| `src/main.c`                                | Point d'entrée : charge le réseau et ouvre l'interface  |
| `src/gui.c`                                 | Interface GTK, affiche seulement les résultats          |
| `src/pipeline.c`                            | Enchaînement des 8 étapes, sans code d'interface        |
| `src/Image_processing.c`                    | Chargement, gris, filtres, binarisation, rotation       |
| `src/grid_split.c`, `src/wordlist_split.c`  | Détection et découpage de la grille et des mots         |
| `src/network.c`                             | Réseau de neurones                                      |
| `src/train.c`, `src/recognize.c`            | Entraînement et test du réseau                          |
| `src/puzzle.c`                              | Reconstruction de la grille et des mots, recherche      |
| `src/solver.c`                              | Solveur en ligne de commande                            |
| `src/splitter.c`, `src/wordlist_test.c`     | Programmes de test du découpage                         |
| `include/`                                  | En-têtes                                                |
| `test/`                                     | Images d'essai                                          |
| `grid.txt`                                  | Grille d'essai du solveur                               |
| `xnor/`                                     | Preuve de concept XNOR                                  |
