# Keitje

Een klein beestje dat uit een kiezelsteen komt, voor de Pebble Time 2 (emery) en
de ronde Pebble Round 2 (gabbro). Voor kinderen vanaf 4 jaar, met genoeg te
ontdekken voor volwassenen. Alles werkt met icoontjes: lezen hoeft niet.

Keitje gaat nooit dood en wordt nooit boos. Blijf je een tijdje weg, dan heeft
hij wat honger en is hij blij je te zien.

## Spelen

Tik op het ei tot het uitkomt. In zijn kamer kun je hem aaien (hartjes) en
kietelen (tikken). Zijn ogen volgen je vinger. Een denkwolkje toont wat hij
nodig heeft; tik erop en je bent er.

| | Scherm | Knoppen |
|---|---|---|
| **Eten** | sleep een hapje naar zijn mond | OMHOOG/OMLAAG kiezen, SELECT gooien |
| **Zingen** | tik de steentjes na | OMHOOG/OMLAAG kiezen, SELECT zingen |
| **Dansen** | links of rechts tikken als de bal in de ring valt | OMHOOG = links, OMLAAG = rechts, of schud je arm |
| **Touwtjespringen** | tikken | elke knop, of spring zelf |
| **Bad** | de modder wegwrijven | SELECT schrobt, de rest laat de eend piepen |
| **Maan** | licht uit en slapen, of weer wakker | |
| **Hoed** | hoedjes passen | OMHOOG/OMLAAG |
| **Ster** | hoe gaat het met hem? Tik op een balkje om er iets aan te doen | OMHOOG/OMLAAG, SELECT |

TERUG gaat altijd terug naar de kamer, en vandaar uit de app.

De ring rond de ster loopt vol tot hij groeit; is hij volgroeid, dan tot het
volgende hoedje. In het overzicht staan balkjes voor honger, plezier, bewegen,
proper en slaap (rood = nu nodig), en onderaan de sterren tot hij groeit, of hoeveel
uur hij nog ouder moet worden. Keitje toont het ook zelf: hand op zijn buik bij
honger, op en neer springen als hij wil bewegen.

## Voor wie verder kijkt

- **Eigen smaak:** elke Keitje heeft drie lievelingshapjes en twee die hij niet
  lust (en onthoudt). Peper, citroen en ijs doen iets bijzonders. Een nieuwe
  smaak geeft een extra ster.
- **Liedjes:** Jingle Bells, Hot Cross Buns, Au clair de la lune en Mary Had a
  Little Lamb, en daarna een eindeloze ronde met telkens een noot erbij.
- **Dansen past zich aan:** 80% raak en het wordt een niveau moeilijker, onder
  40% makkelijker. Vijf niveaus, van heel rustig tot druk.
- **Groeien:** met 12 sterren wordt hij groter. Met 45 sterren, en als hij minstens
  20 uur oud is, wordt hij wat jullie het meest deden: hond (eten), konijn
  (zingen), kat (dansen) of beer (sport).
- **Acht hoedjes** vanaf 4 tot 90 sterren. De kerstmuts is in december gratis.
- **Stappen:** elke 1000 stappen van vandaag geven een ster (hooguit 10 per dag).

## Instellingen (houd SELECT ingedrukt in de kamer)

Geluid, trillen, bedtijd (uit of 19 tot 22 uur, standaard 20 uur) en een nieuw
ei. Na bedtijd is Keitje te moe om te spelen en wijst hij naar de maan, tot 6 uur
's ochtends. De eerste drie uur na het uitkomen geldt dat niet. Zonder aanraking sluit de app na ongeveer vijf minuten in de kamer, en na
2,5 minuut in een spelletje. Engels, Nederlands, Frans, Duits en Spaans.

De Round 2 heeft geen luidspreker en is dus stil.

## Bouwen

```sh
pebble build
python3 tools/release.py               # build/Keitje-release.pbw, voor de store
KEITJE_MUTE=1 pebble build             # voor de emulator, die geen luidspreker heeft
KEITJE_TEST=1 KEITJE_MUTE=1 pebble build   # volgroeid, alle hoedjes; SELECT bij de hoedjes wisselt de vorm
KEITJE_PERF=1 pebble build             # logt de tekentijd per beeld
KEITJE_TOUCH=1 pebble build            # toont waar het horloge je vinger ziet
```

Bouw een release altijd zonder die vlaggen.

- `src/c/main.c`: invoer, scènes, sterren, opslag
- `src/c/home.c`: ei, kamer, slapen, groeien, hoedjes, instellingen
- `src/c/games.c`: de vijf spelletjes
- `src/c/pet.c`: hoe Keitje eruitziet en beweegt (getekend uit vormen, geen sprites)
- `src/c/gfx.c`: tekenen in de framebuffer
- `src/c/snd.c`: geluid en de discomuziek
- `tools/gen_art.py`: zet `art/` om naar 16-kleurenbeelden in `resources/images/`

De beelden in `art/` zijn gemaakt met Nano Banana Pro via Artlist.
