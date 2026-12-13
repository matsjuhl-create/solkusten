# Solkusten

Ett open world-spel i Unreal Engine 5 som utspelar sig i den soliga kuststaden **Palmviken**.
Kör bil, gå runt i staden, råna butiker, banken och juveleraren, och skaka av dig polisen.

## Starta spelet
1. Dubbelklicka på `Solkusten.uproject`.
2. Svara **Ja** när Unreal frågar om modulerna ska byggas. Första gången tar det några minuter.
3. Editorn skapar materialen och banan *Palmviken* automatiskt. Tryck **Play**.

## Riktiga bilar och människor (Epics gratis Fab-paket)
Spelet använder **City Sample Vehicles** och **City Sample Crowds** från Fab. De är för stora för GitHub, så lägg till dem själv:
1. Epic Games Launcher → Utveckla → Fab → sök på paketet → *Add to My Library* → *Add to project* → välj Solkusten.
2. Öppna projektet. Första gången förbereder editorn alla modeller med en förloppsruta – det tar en stund men görs bara en gång.

Utan paketen fungerar spelet ändå, med bilar och figurer som spelet bygger själv.

## Kontroller
| Knapp | Gör |
|---|---|
| WASD | gå / kör |
| Shift | spring |
| Alt | gå lugnt |
| Mus | titta |
| V | byt kameraavstånd |
| E | öppna bildörren och kliv in / ur, köp i pistolaffären |
| R (håll) | råna kassan / valvet / smyckena |
| Mellanslag | hoppa / handbroms |
| J | telefonen: få ett rånjobb |
| Q | ta fram pistolen |
| Höger mus / vänster mus | sikta / skjut |

Handkontroll fungerar också.

## Så är spelet byggt
Allt byggs med C++ när spelet startar, så det behövs nästan inga filer i `Content`:
- `SKCity` – stad, gator, hus med fönster som lyser på kvällen, palmer, strand, hav, trafikljus, gatlampor, butiker, Bills villa, dag och natt.
- `SKCar` – bilarna: egen kaross, hjul som snurrar och svänger, dörrar som öppnas, sladd, bucklor, trafik-AI och polis.
- `SKPlayer` – Bill: gå, jogga, springa, kliva in och ur bilar, råna, pistol.
- `SKPed` – folk på trottoarerna.
- `SKGameMode` – pengar, stjärnor, polisjakt, rånjobb.
- `SKHUD` – karta, pengar, stjärnor, hastighet.
- `SKCityDistricts` – stadsdelarna: skyskrapor, kontor, tegelhus, art deco, butiker och gatumöbler.
- `SKCrowd` – klär folk och Bill som riktiga människor från City Sample Crowd.
- `SKAudio` + `RawAudio/` – egna ljudeffekter och hiphop-musik (skapade med `sfx.py` och `music.py`).
- `Content/Python/init_unreal.py` – skapar material, importerar ljud, skapar banan och förbereder modellerna när editorn startar.

Inga blodeffekter: den som blir träffad ramlar omkull och får snurrande stjärnor runt huvudet.
