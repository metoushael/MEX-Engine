# Panneaux spécialisés de l'éditeur

## Ouverture et organisation

Les panneaux spécialisés ne doivent pas encombrer l'espace de travail au démarrage. Ils sont masqués par défaut et ouverts depuis **Affichage > Panneaux spécialisés**. Les panneaux qui possèdent une API runtime doivent commander cette API ; une vue décorative ou un aperçu fictif n'est pas considéré comme une intégration.

## Audio Mixer

Le panneau **Mixeur audio** est relié à `AudioServer`. Il gère la création/suppression de bus, leur nom, volume, mute, solo, bypass, routage, niveau de crête et chaîne d'effets. Les effets disponibles sont amplification, passe-bas, passe-haut, delay, reverb, distortion et limiter. Les modifications s'appliquent aux ressources `AudioEffect` attachées au bus.

Le vumètre est une mesure de crête du dernier bloc audio, et non un analyseur de loudness ou de fréquences.

## Animation

Le dock Animation utilise les lecteurs et arbres d'animation de la scène. Pour le squelette 3D, la prévisualisation agit sur le `Skeleton3D` réel et son mesh skinné dans le viewport de la scène. Restaurer remet les poses précédentes. Le graphe de transitions agit sur l'`AnimationTree` réel, avec les limites d'édition de graphe consignées dans `ANIMATION_EDITOR_AUDIT_2026-12-19.md`.

## Terrain, navigation et physique — panneaux ajoutés

Les panneaux sont accessibles depuis **Affichage > Panneaux spécialisés** et restent masqués au démarrage.

- **Terrain 3D** (`editor/terrain/`) : cible le `Terrain3D` sélectionné, expose taille des chunks, régénération, génération procédurale et sculpture additive/soustractive sur `TerrainData`. Les données sont modifiées via `set_height`, puis les chunks sont régénérés. La sculpture se fait à partir d'un échantillon X/Z choisi dans le panneau ; ce n'est pas encore une brosse interactive directement peinte à la souris dans le viewport.
- **Navigation 3D** (`editor/navigation/`) : cible un `NavigationRegion3D` ou `NavigationAgent3D`. Sur une région, crée/supprime/active un polygone rectangulaire local XZ et affiche la révision. Sur un agent, modifie la cible et la vitesse et affiche prochaine position/vitesse souhaitée/fin de chemin. L'agent ne déplace pas le corps à lui seul.
- **Physique 3D** (`editor/physics/`) : inspecte `RigidBody3D`, `CharacterBody3D` et `StaticBody3D`. Les propriétés et impulsions du corps rigide sont appliquées aux objets sélectionnés via les méthodes runtime ; les indicateurs du personnage sont en lecture seule.

Ces outils commandent les objets runtime sélectionnés, mais ne fournissent pas encore le baking de NavMesh, la sculpture viewport temps réel, la simulation physique dans un viewport d'édition isolé ou une visualisation complète des contacts. Voir `editor-terrain-navigation-physics.md` pour les limites et procédures de validation.

## Contrôle qualité d'un panneau

Avant de déclarer un panneau terminé :
1. identifier le serveur ou l'objet runtime qu'il commande ;
2. faire agir chaque bouton sur cette API ;
3. vérifier les changements dans le viewport ou dans le jeu ;
4. ajouter un test automatisé pour la logique non graphique ;
5. tester l'interaction dans l'éditeur Windows ;
6. documenter les limites connues.
