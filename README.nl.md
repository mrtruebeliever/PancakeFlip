# Pancake Flip

Pannenkoeken bakken met een rode panda, voor de Pebble Time 2 (emery) en de
ronde Pebble Round 2 (gabbro). Voor kinderen vanaf 4 jaar, en ook leuk voor
grote koks. Gieten, bakken, met je pols omgooien, versieren en opeten. Alles
werkt met plaatjes: lezen hoeft niet.

## Spelen

| | Knoppen | Pols | Scherm |
|---|---|---|---|
| **Gieten** | SELECT ingedrukt houden, loslaten = klaar | | vasthouden |
| **Omgooien** | OMHOOG (langer houden = hoger) | korte ruk omhoog, harder = hoger | naar boven vegen |
| **Vangen** | gaat vanzelf | kantelen schuift de pan | |
| **Op het bord** | SELECT | | tik op het bordje rechts |
| **Andere pan** | OMLAAG | | tik op de pan |
| **Versieren** | OMHOOG/OMLAAG kiezen, SELECT leggen | kantelen verschuift de plek | tik rechts om te kiezen, tik op de pannenkoek om te leggen |
| **Siroop** | SELECT ingedrukt houden | kantelen laat hem lopen | vasthouden |
| **Klaar** | kies het belletje, SELECT | | |

TERUG is pauze; nog eens TERUG gaat naar het titelscherm. Met één pan en een
lege pan wisselt OMLAAG van soort pan (als je er al een extra hebt).

- **JUST BAKE** (vrij bakken): niets kan mislukken. De pannenkoek brandt nooit
  aan en er is geen klok. Het pannetje in het rijtje bakt er nog een bovenop.
- **ORDERS** (bestellingen): een gast toont in een wolkje hoe bruin, hoeveel keer
  omgooien, hoeveel pannenkoeken en wat erop moet. De groene balk is zijn geduld.
  Is het op, dan gaat hij weg en kost dat een hartje. Drie hartjes; na elke dag
  krijg je er een terug. Vanaf dag 5 staan er twee pannen op het vuur.

De ster op de balk onderaan is de kleur die je wilt. Belletjes, damp en een gloed
rond de pannenkoek tonen dat het tijd is om om te gooien. Een pannenkoek kan ook
op de lamp, de kat of het hoofd van de kok landen. Hij komt altijd terug.

Perfecte bestellingen na elkaar tellen tot vijf keer zoveel punten. Met sterren
komen er bij: kikker (4), bosbessen (8), hartjespan (12), pinguïn (18),
chocolade (24), kattenpan (30), olifant (38), kersen (46), eenhoorn (55),
sterrensnoep (65), dino (80) en de gouden pan (100).

## Opties

Geluid (uit, 1, 2, 3), trillen, pols (OFF, EASY, NORMAL, HARD) en de soort pan. Reageert
het horloge te weinig op een ruk, kies EASY; gooit het vanzelf, kies HARD of OFF.

Na 70 seconden zonder iets te doen pauzeert een bestelling, na drie minuten sluit
de app. De Round 2 heeft geen luidspreker en is dus stil.

## Bouwen

```sh
pebble build
python3 tools/release.py               # build/PancakeFlip-release.pbw, voor de store
GAME_MUTE=1 pebble build               # voor de emulator, die geen luidspreker heeft
GAME_TEST=1 GAME_MUTE=1 pebble build   # speelt zelf (5 = vanaf dag 5, 14 = luie kok, 100 = vrij bakken)
GAME_PERF=1 pebble build               # logt de tekentijd per beeld
tools/test/run.sh                      # test de polsworp en de spelregels op de pc
python3 tools/gen_art.py               # maakt alle beelden opnieuw
python3 tools/gen_icon.py              # het icoon in het menu
```

Bouw een release altijd zonder die vlaggen.

- `src/c/flip.c`: herkent de polsworp; de drempels staan bovenaan
- `src/c/rules.c`: bakken, bestellingen, punten, sterren en siroop, zonder horloge erin
- `src/c/stove.c`: het fornuis; hoogte, duur en slow motion van de worp staan bovenaan
- `src/c/plate.c`: gast, bestelling, versieren en opeten
- `src/c/cake.c`, `src/c/chef.c`: hoe pannenkoek, kok en gasten eruitzien
- `src/c/main.c`: invoer, schermen, opslag
- `src/c/gfx.c`, `src/c/snd.c`: tekenen in de framebuffer, en geluid
