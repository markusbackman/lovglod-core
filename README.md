# lovglod-core

Gemensam kod för [LövGlöd](https://github.com/markusbackman/lovglod) och
[Hejaklack](https://github.com/markusbackman/bjorkloven-hejaklack), som ett
PlatformIO-bibliotek. Det som är lika i båda produkterna ligger här, så att en
rättelse når båda. Det som är unikt (listen, ansiktet, sensorerna) ligger kvar i
respektive projekt.

| Fil | Vad |
|---|---|
| `shl` | spelschema, resultat, tabell, live-strömmen, mål, skott och utvisningar |
| `shl_config.h` | laget, servrarna, matchfönstret, gränserna för tv-fördröjningen |
| `updater`, `ota_policy` | signerad självuppdatering från GitHub Releases, bara till nyare versioner |
| `netcheck` | nätverkskollen: DNS, routing, blockerade portar |
| `telemetry` | driftstatistiken till flottans sida, i två nivåer, aldrig under en match |
| `offlinelog` | minns WiFi-avbrott tills statistiken fått kvittens |
| `request_guard` | skyddar adminsidan mot anrop från främmande webbplatser |
| `lovglod_core.h` | produktens namn, nyckel och version, och krokarna ut till den |

## Använda

```ini
lib_deps = https://github.com/markusbackman/lovglod-core.git#<commit>
```

Anropa `LovGlodCore::begin()` i `setup()`, efter att inställningarna lästs in.
Varje projekt pekar på en bestämd commit på main och väljer själv när det byter.

## Ändra

Biblioteket byggs på två plattformar: Arduino core 2 (LövGlöd) och core 3
(Hejaklack). CI kör båda, plus värdtesterna:

```
pio test -d ci/native
pio run  -d ci/esp32
```

När CI är grön på main: byt commit i projektens `platformio.ini`.

`lovglod-ota-manifest-v1` i `ota_policy.cpp` är en del av det som signeras.
Ändras den slutar enheter ute i fält att ta emot uppdateringar.
