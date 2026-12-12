# Mise à jour des textures RGBA — MEX

## Changement livré

`Texture2D::set_rgba()` met maintenant à jour une texture SDL existante avec `SDL_UpdateTexture` quand ses dimensions ne changent pas. Cela évite de détruire puis recréer la ressource GPU/SDL à chaque modification d’une texture dynamique (par exemple une image générée ou peinte à l’exécution), et conserve son RID. Le filtrage demandé est réappliqué.

Si les dimensions changent, une nouvelle texture est créée avant de remplacer l’ancienne. En cas d’échec de mise à jour/allocation, une texture existante reste intacte. La copie RGBA CPU servant au chemin 3D est synchronisée et son cache 3D est invalidé pour qu’il soit régénéré avec les pixels à jour.

## Vérification

Le test autonome `mex-essais-texture-update` utilise le renderer SDL logiciel et vérifie :

1. la création d’une texture RGBA ;
2. la conservation du RID lors d’une mise à jour de mêmes dimensions ;
3. la synchronisation de la copie de pixels CPU ;
4. l’affichage effectif des nouveaux pixels par SDL ;
5. la recréation correcte lorsque les dimensions changent.

Le test a été construit et exécuté : **5 vérifications réussies, 0 échec**.

Cette version conserve le standard C++17, SDL et le chemin OpenGL existant. Elle n’intègre pas Skia. Le changement vise les textures modifiées en continu ; aucun gain global de FPS n’est revendiqué sans mesure du jeu sur matériel cible.
