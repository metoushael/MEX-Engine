# Lot 5 — importeurs natifs OBJ et WAV

## Ajouts

- `core/io/builtin_importers.h/.cpp` expose `ObjModelImporter`, `WavAudioImporter` et `register_builtin_importers()`.
- L'importeur OBJ vérifie les sommets numériques, les faces (au moins trois coins), les indices positifs/négatifs et leurs limites avant copie. Les métadonnées retournées contiennent le nombre de sommets et de faces.
- L'importeur WAV vérifie RIFF/WAVE, les limites de chunks, le chunk `fmt `, la présence de données, le codec PCM/IEEE float, les canaux, la fréquence, la profondeur et l'alignement des blocs. Il retourne les paramètres audio avant copie.
- Les importeurs ne réencodent pas les fichiers : ils valident les sources et les conservent dans le format original. Ils ne remplacent pas encore les chargeurs runtime OBJ/glTF ni l'import audio vers une ressource PCM interne.

## Validation

`tests/import/test_builtin_importers.cpp` couvre l'import d'un OBJ triangulaire, l'import d'un WAV PCM stéréo et le rejet d'un OBJ dont un indice dépasse le nombre de sommets.

Test autonome compilé avec GCC, C++23, `-Wall -Wextra -Werror` et exécuté avec succès.

La compilation complète du moteur reste non validée : la tentative CMake a dépassé le délai de compilation de l'environnement pendant la compilation de la bibliothèque moteur. Le nouveau fichier `builtin_importers.cpp` a toutefois été compilé par cette tentative.
