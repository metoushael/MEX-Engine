# Credits — City Bay

Jeu développé avec **MEX** (Metoushela Engine X), un moteur de jeu 3D écrit en C++
par Metoushela (licence des sources : voir le dépôt MEX). Tout le code du jeu,
les scripts MexScript, la ville cuite et les outils sont de Metoushela.

## Actifs 3D et sons — packs Kenney (CC0)

Tous les actifs 3D, les interfaces et les sons proviennent des packs **Kenney**
(<https://kenney.nl>), publiés sous licence **CC0 1.0 Universal (Public Domain)** :
aucune attribution n'est requise, aucune redevance à payer.

- `city-kit-commercial`, `city-kit-industrial`, `city-kit-roads`,
  `city-kit-suburban` — bâtiments, rues, signalétique et décors de la ville cuite.
- `car-kit` — véhicules (sedan, SUV, taxi, van, police, camion, etc.).
- `mini-characters-1` — personnages et animations (idle, marche, course, saut,
  attaques, conduite).
- `nature-kit` — palmiers et décors végétaux.
- `impact-sounds`, `interface-sounds` — impacts, pas, clics et sons d'interface.

Vérification : chaque archive downloadée contient un fichier `License.txt`
indiquant « Kenney Media / CC0 1.0 Universal ». Aucun actif Kenney n'a été
modifié sauf la réduction du poids des personnages (suppression de polygones
inutiles) et l'ajustement des échelles.

## Polices de caractères

- Rajdhani (Regular / SemiBold / Bold) — licence **SIL Open Font License 1.1**.
- Pacifico — licence **SIL Open Font License 1.1**.

## Images du menu

Le fond du menu, le logo « CITY BAY » et l'icône de l'application sont des
images générées pour le jeu (conception Metoushela). Le bouton d'interface et
l'icône sont des ressources tracées vectoriellement avec Python/Pillow.

## Musique et effets générés

La musique d'ambiance, le son du moteur et la sirène de police sont des boucles
synthétisées programmatiquement (script `outils/generer_sons.py`, format WAV
16 bits, 22 050 Hz) : aucune œuvre musicale préexistante n'est utilisée.

## Sources consultées (recherche d'actifs)

Recherche menée pour choisir les actifs, tous finalement issus des packs Kenney
ci-dessus (licence CC0, aucune inscription requise) :

- Kenney — <https://kenney.nl/assets> (packs utilisés, CC0).
- KayKit Game Assets — <https://github.com/KayKit-Game-Assets> (CC0).
- Quaternius — <https://quaternius.com/packs.html> (CC0).
- 100 Avatars — <https://100avatars.com/> (CC0).
- Poly Pizza — <https://poly.pizza/> (actifs de modèles 3D, licences variées).
- Poly Haven — <https://polyhaven.com/> (modèles 3D, licences variées).
- OpenGameArt — <https://opengameart.org/> (licences variées).
- Stealthix (itch.io) — <https://stealthix.itch.io/low-poly-city-assets> (CC0,
  non utilisé : les kits Kenney couvraient déjà les besoins).
- KayKit City Builder Bits — <https://github.com/KayKit-Game-Assets/KayKit-City-Builder-Bits-1.0>
  (accessible, non téléchargé).

Aucun actif d'une licence incompatible n'a été intégré au jeu.
