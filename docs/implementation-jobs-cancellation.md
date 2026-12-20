# Annulation coopérative des jobs

`JobCancellationSource` partage un état atomique avec ses
`JobCancellationToken`. Un job soumis par `JobScheduler::submit_cancellable`
reçoit son token en premier argument et peut vérifier `is_cancelled()` entre
des unités de travail bornées. Le scheduler ne tue pas un thread et ne force
pas l'arrêt d'une fonction déjà en cours.

L'annulation est observable même si le job attendait encore dans la file. Le
test du scheduler bloque l'unique worker, annule le job en attente, puis libère
le worker et vérifie que le job voit l'annulation. Aucun test n'a été compilé
ou exécuté dans cette session.
