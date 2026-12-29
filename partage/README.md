# Pilotes virtuels dans MXBMRP3

Depuis la 3.2, MXB Race Team montre ses pilotes virtuels dans MXBMRP3 (classement,
carte, radar, journal des événements) au format « outside riders » de MXBMRP3 1.39.1 :

- `mxbmrp3_outside_riders.h` : le format, copié tel quel depuis MXBMRP3
  (`sdk/mxbmrp3_outside_riders.h`, licence MIT, © thomas4f) ;
- les règles : `docs/outside-riders.md` dans le dépôt de MXBMRP3.

MXB Race Team écrit, depuis sa télémétrie (100 fois par seconde) : les entrées
(numéro, nom, moto), le classement complet (toi compris), les positions sur la piste
et, dans l'anneau d'événements, les tours bouclés et les abandons.
Seulement quand tu roules seul (hors ligne, ou partie hébergée sans personne).

L'ancien bloc `Local\MXBRaceTeam_VirtualRiders_v1` n'est plus écrit.
