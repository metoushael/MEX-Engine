# Import asynchrone

`ImportPipeline::run_async` sélectionne l'importeur avant la soumission, copie
les chemins et options dans le job et retourne un `std::future<ImportResult>`.
Le pool est fourni par l'appelant ; le SceneTree et le rendu restent hors du
worker. Les importeurs utilisés concurremment doivent garder leur état interne
local à chaque appel.

Le test `test_import_pipeline` couvre le succès asynchrone et une extension
inconnue. Ce test est découvert par la boucle CMake des essais d'import. Il
n'a pas été compilé ni exécuté durant cette session.
