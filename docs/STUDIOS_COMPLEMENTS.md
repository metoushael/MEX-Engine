# Compléments des studios MEX

## Contenu

### Animation
- Sélection de clés par piste, déplacement, copie et suppression avec vérification des collisions.
- Édition graphique des courbes et tangentes, repères de pose local et global, aimantation.
- Affichage de la trajectoire échantillonnée de l’os sélectionné dans l’aperçu.
- Graphe de poses enrichi avec vitesse, transition et sortie, paramètres de mélange et lecture runtime.
- Capture gyroscopique par contrôleurs compatibles SDL2, association aux os et calibration. La capture existante peut enregistrer les poses obtenues.

### Audio
- Lecture WAV depuis le disque avec décodage en arrière-plan, tampon circulaire, boucle et départ à un instant choisi.
- Zones acoustiques 3D sphériques ou rectangulaires, priorité et fondu, réverbération et occlusion par raycast.
- Effets chorus, flanger, phaser, largeur stéréo et compression multibande.
- Snapshots incluant effets, routage et état des bus. Les bus temporaires des zones sont exclus des snapshots.

## Utilisation
Créer un nœud AudioZone3D dans la scène et régler sa forme, son étendue, son fondu et sa réverbération. L’auditeur détermine la zone active. Dans Audio Studio, choisir le chargement WAV en flux pour les fichiers longs.

Dans Motion Capture Studio, démarrer les capteurs, associer chaque contrôleur à un os, maintenir les capteurs immobiles puis calibrer. Activer l’aperçu et utiliser l’enregistreur de poses. Les axes dépendent de l’orientation physique des contrôleurs.

Dans l’éditeur d’animation, sélectionner un os puis activer Trajectoire. Les outils de clés et courbes se trouvent dans la section dédiée. Les nœuds de poses sont éditables dans AnimationTree.

## Limites et validation
La capture utilise les gyroscopes de contrôleurs reconnus par SDL2. Elle ne fournit pas de position absolue, de capture optique ni de pilote pour les systèmes professionnels propriétaires. Une dérive gyroscopique reste possible.

Le streaming disque prend en charge les WAV RIFF mono ou stéréo PCM 16/24/32 bits et flottants 32 bits, sur des fichiers accessibles directement. Le streaming compressé et les fichiers intégrés aux paquets ne sont pas pris en charge par ce lecteur. Le transport du studio reste piloté par la cadence de mise à jour.

La transition du graphe de poses est un mélange piloté par un poids. Les transitions temporelles d’états restent gérées par la machine à états existante. Les trajectoires sont échantillonnées sur 48 intervalles.

Des tests sources ont été ajoutés pour les clés, la validation du graphe, les zones, la largeur stéréo et le lecteur WAV. Aucune compilation ni exécution de tests n’a été effectuée, conformément à la consigne. Le fonctionnement sur matériel, les interactions graphiques et la compilation restent à vérifier.
