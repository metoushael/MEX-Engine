# La Crypte : crédits

Le code du jeu (`*.mx`, `*.scn`, `outils/*.py`) fait partie des exemples de MEX.
Tout le reste vient de packs libres, tous placés sous licence **CC0 1.0** (domaine public) :
ils peuvent être réutilisés, modifiés et redistribués, y compris dans un jeu vendu.

## Modèles 3D

| Dossier | Pack | Auteur | Source |
|---|---|---|---|
| `modeles/squelettes/` | KayKit Character Pack : Skeletons 1.0 | Kay Lousberg | https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Skeletons-1.0 |
| `modeles/armes/skeleton_*.glb` | KayKit Character Pack : Skeletons 1.0 | Kay Lousberg | même dépôt |
| `modeles/armes/crossbow_2handed.glb`, `arrow.glb` | KayKit Character Pack : Adventurers 1.0 | Kay Lousberg | https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Adventures-1.0 |
| `modeles/donjon/` | KayKit Dungeon Remastered 1.0 | Kay Lousberg | https://github.com/KayKit-Game-Assets/KayKit-Dungeon-Remastered-1.0 |

Site de l'auteur : https://www.kaylousberg.com. Les textes de licence d'origine sont dans `licences/`.

Modifications faites pour ce projet :

- les quatre squelettes ne gardent que 23 des 95 animations d'origine (`outils/alleger_glb.py`),
  ce qui ramène chaque fichier de 4,8 Mo à 1,5 Mo ;
- les armes livrées en `.gltf` + `.bin` + image ont été réunies en un seul `.glb`
  (`outils/gltf_vers_glb.py`) ;
- les pièces du donjon sont copiées telles quelles, seul le nom change (`mur.gltf.glb` devient `mur.glb`).

## Sons

| Fichiers | Pack | Auteur | Source |
|---|---|---|---|
| `sons/impact.ogg`, `touche.ogg`, `recharge.ogg`, `pas1.ogg` à `pas4.ogg`, `clic.ogg` | RPG Audio (50 RPG sound effects) | Kenney Vleugels, www.kenney.nl | https://opengameart.org/content/50-rpg-sound-effects |
| `sons/*.wav` sauf `ambiance.wav` | RPG Sound Pack | artisticdude | https://opengameart.org/content/rpg-sound-pack |
| `sons/ambiance.wav` | fabriqué pour ce projet par un petit programme (bruit filtré) | MEX | |

Les fichiers WAV du « RPG Sound Pack » ont été convertis en mono, 16 bits, 22 050 Hz pour alléger le projet.
Ce pack ne contient pas de fichier de licence : la mention CC0 est celle de sa page OpenGameArt.

## Ajouter d'autres modèles

Les trois dépôts KayKit contiennent bien plus que ce qui est utilisé ici (95 animations par personnage,
203 pièces de donjon, aventuriers, armes). Pour en ajouter :

```
python3 outils/alleger_glb.py Skeleton_Mage.glb modeles/squelettes/squelette_mage.glb Idle Walking_A Death_A
python3 outils/gltf_vers_glb.py Skeleton_Axe.gltf modeles/armes/skeleton_axe.glb
```
