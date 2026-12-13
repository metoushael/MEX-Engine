# Job System et mémoire

## Job Scheduler

Le scheduler conserve un pool partagé et des futures typés. `submit_with_priority`
ordonne les jobs selon leur priorité, avec vieillissement du score (un niveau
par seconde) pour éviter qu'une file continue de jobs prioritaires affame
indéfiniment les anciens jobs.
`submit_cancellable` remet un jeton d'annulation coopérative au job. Les exceptions
restent dans le future et les statistiques comptent les tâches terminées/échouées.

`JobFence` regroupe les fins de jobs : `submit_fenced` incrémente la barrière et
la signale sur tous les chemins de sortie, y compris une exception. Pour ordonner
deux lots dépendants, attendre la fence du premier lot depuis le thread appelant,
puis soumettre le second ; les workers ne bloquent donc pas sur des dépendances.
Cette première version expose des barrières entre lots, pas un graphe de dépendances
asynchrones ni du work-stealing, conformément à l'ordre progressif du cahier.
`wait_idle` et `shutdown` refusent également de bloquer ou rejoindre leur propre
worker, ce qui évite le deadlock classique d'un worker qui attend le pool entier.
`post_to_main_thread` et `drain_main_thread_completions` séparent le calcul worker
de l'application d'un résultat à l'éditeur ou au SceneTree. Seul le thread qui a
créé le scheduler peut vider cette file. Le `SceneTree` possède le scheduler
runtime, l'expose aux systèmes via `get_job_scheduler()` et dépile les retours au
début de chaque frame avant les notifications des nœuds. À sa destruction, il
arrête les workers et traite les retours restants avant de détruire les nœuds.

## Mémoire

`MemoryManager` suit les allocations, libérations, octets actifs, pic et cumul.
`MemoryAllocator<T>` permet de faire suivre les allocations d'un conteneur STL.
`ResourceCache` utilise le même allocateur pour ses nœuds/buckets, et les blocs
de contrôle des tâches soumises ainsi que les files internes du scheduler sont
suivis par le gestionnaire. Cela relie les deux services et le cache sans
remplacer globalement `operator new`.

`ArenaAllocator` alloue son stockage via `MemoryManager`, prend en charge le
transfert de propriété et libère toute l'arène en une fois. `PoolAllocator` est
un pool fixe, aligné et thread-safe qui refuse les pointeurs étrangers et les
libérations doubles. Le reset d'arène ou de pool invalide tous les pointeurs
obtenus précédemment : les appelants doivent d'abord terminer leur durée de vie.

Des tests ciblent les priorités, les fences, la file de retour principal,
l'annulation, les exceptions, le suivi du pool/arène et l'allocateur STL. Ils
n'ont pas été compilés ni exécutés dans cette session.
