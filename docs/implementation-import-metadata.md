# Métadonnées d'import persistantes

Après chaque import réussi, `ImportPipeline` écrit un fichier JSON adjacent à
la ressource, nommé `<fichier>.meximport`. Le document contient la version du
format, le nom de l'importeur, le nom de la source, les options d'import et les
métadonnées renvoyées par l'importeur. L'écriture passe par un fichier
temporaire avant son installation.

Le test du pipeline relit le JSON via le parseur du moteur et contrôle le nom
de l'importeur, la version, les options et la persistance pour l'exécution
asynchrone. La synchronisation automatique de ces métadonnées avec le
ResourceLoader et leur invalidation par empreinte de source restent à faire.
