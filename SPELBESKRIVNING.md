# Solkusten – spelbeskrivning

## Kort om spelet
**Solkusten** är ett open world-spel i tredjeperson, inspirerat av känslan i GTA 6. Spelet utspelar sig i den påhittade kuststaden **Palmviken** under en het sommar. Där finns skyskrapor av glas, art deco-hotell i pastell längs stranden, palmkantade boulevarder, neonskyltar och solnedgångar över havet.

Du spelar **Bill**. Han bor i en vit villa med pool vid stranden och tar sig fram genom stadens undre värld genom rån, jakter och snabba bilar. Du gör vad du vill och när du vill: kör runt och utforska, råna en kiosk, planera en bankkupp eller fly från polisen.

> Spelet lånar känslan och tempot från GTA 6, men inga namn, figurer, platser eller annat material. Allt i Solkusten är eget.

---

## Kärnan i spelet

### Gå och springa
- Mjuk tredjepersonskamera som ligger lite över axeln.
- Tre fartlägen: lugn promenad, jogg och sprint, med tröghet när man startar och stannar.
- Hoppa och klättra över låga hinder (planerat).
- Gå in i butiker, banken, juveleraren, vapenaffären och Bills villa.

### Köra bil
- Gå fram till en bil, öppna dörren, sätt dig och kör. Kliv ur på samma sätt.
- Körkänsla med tyngd: gas, broms, handbroms, sladd och kurvtagning som beror på farten.
- Bilarna har riktiga modeller med hjul som snurrar och svänger, strålkastare på natten och bromsljus.
- Skador: krockar gör bilen sämre, glaset spricker, motorn börjar brinna och till slut går bilen sönder.
- Kameran följer bakom bilen och vidgas i hög fart. Man kan byta kameraavstånd.
- Planerat: bilradio med flera kanaler, motorcyklar och båtar på havet.

### Råna butiker och banker
- **Kiosker och närbutiker:** snabba rån med liten vinst och en polisstjärna.
- **Juveleraren:** större byte, två stjärnor.
- **Banken:** valvet ger mest pengar, men larmet ger tre stjärnor direkt.
- Håll inne rånknappen för att fylla väskan. Kassören hukar sig bakom disken och larmet tjuter.
- Bytet är bara ditt när du har skakat av dig polisen. Blir du gripen förlorar du det.
- **Rånjobb via telefonen:** få uppdrag med bonus och en markering på kartan.
- Planerat: större kupper i flera steg (spana, skaffa flyktbil, genomför, fly).

### Slåss och skjuta
- **Närstrid:** slag, sparkar och knuffar med enkla kombinationer, och att ducka eller blockera (planerat).
- **Vapen:** köp pistoler i vapenaffären. Ta fram vapnet, sikta över axeln och skjut.
- Den som träffas ramlar omkull och reser sig sedan. Spelet visar inget blod och inga blodiga effekter, så det passar en bredare publik.
- Skottlossning skrämmer folk och lockar dit polisen.
- Planerat: fler vapen, skydd bakom väggar och bilar, och att sikta från bilen.

### Polisen och efterlyst-systemet
- 1–5 stjärnor. Fler stjärnor ger fler och snabbare polisbilar.
- Polisen jagar dig, försöker blockera vägen och griper dig om du står still.
- Ta dig ur deras synfält för att stjärnorna ska försvinna.
- Planerat: vägspärrar, helikopter med strålkastare och polis till fots.

### Staden lever
- Trafik som stannar vid rödljus, svänger i korsningar och tutar.
- Folk på trottoarerna som går, står och pratar i telefon och flyr när något händer.
- Dag och natt: guldig solnedgång, neon och fönster som tänds på kvällen.
- Ljud: stadsbrus, vågor vid stranden, sirener och larm, motorljud som växlar upp, fotsteg och en egen hiphop-beat i bakgrunden.

---

## Grafiken – målet är att det ska se verkligt ut

Nuvarande version har en egen stad byggd med kod, riktiga bilar och människor från Epics *City Sample* och Lumen-ljus. Nästa steg är att grafiken ska kännas **klart bättre och mer naturtrogen**, nära en modern AAA-nivå.

### Bilar
- Använd Epics **City Sample Vehicles** fullt ut, med Nanite-detaljer, riktig billack med metallflingor och klarlack, och glas med reflexer.
- Riktiga skador: bucklor och delar som lossnar med hjälp av paketets skadesystem (Chaos).
- Fler bilmodeller från Fab (sportbilar, cabrioleter, SUV:ar och polisbilar) så att trafiken känns varierad.
- Avancerad fjädring och vägkänsla med Chaos Vehicles, där bilen lutar i kurvor och nigar vid inbromsning.

### Hus och stad
- Ersätt de enkla lådhusen med riktiga byggnader från t.ex. **City Sample Buildings** och modulära byggsatser från Fab, med fasaddetaljer, balkonger, fönsterkarmar och reklamskyltar.
- **Art deco-strandgatan** med detaljerade hotell, neonskyltar och caféer med uteservering.
- **Gatumiljö:** riktiga trottoarer med kantsten, slitna vägmarkeringar, brunnslock, pölreflexer efter regn, sopor och klotter.
- Använd **PCG** (Procedural Content Generation) för att fylla kvarteren med varierade byggnader och detaljer automatiskt.
- **Inomhusmiljöer** för butiker, bank och lägenheter, med möbler och belysning.

### Träd, växter och natur
- Riktiga palmer, buskar och gräs från **Megascans**/Fab eller SpeedTree, med vind som rör bladen.
- Strand med riktig sand, våta partier, vågor och skum. Havet byggs med **Water**-pluginet och har reflexer och genomskinlighet.
- Kullar och natur utanför staden med vegetation som placeras ut med PCG.

### Människor
- **MetaHumans** och City Sample Crowd för alla figurer, med riktiga ansikten, hår och kläder.
- Riktiga animationer för att gå, springa, slåss och rånas, och rörelser för reaktioner (rädsla, att höja händerna).
- Bill som en egen MetaHuman med eget utseende och egna kläder.

### Ljus och känsla
- **Lumen** för realistiskt studsljus och reflexer, och **virtuella skuggor** för skarpa skuggor.
- **DirectX 12 med SM6** för Nanite och virtuella skuggor. Det kräver att DirectX 12 fungerar stabilt på datorn (se tekniskt nedan).
- Väder: sol, dis, åskregn med blöta gator och reflexer.
- Filmisk efterbearbetning: varm färgton, lätt dis i värmen, motion blur i fart och bländning från solen.

---

## Teknik
- **Motor:** Unreal Engine 5.8 (C++).
- **Kod:** staden, bilarna, spelaren, folket, polisen, rånen och HUD:en är skrivna i C++. Material och ljud skapas av ett Python-skript när editorn startar.
- **Tillgångar:** City Sample Vehicles och City Sample Crowds (gratis från Fab), egna ljud och egen musik.
- **Grafik-API:** DirectX 11 just nu, eftersom DirectX 12 har hängt sig på datorn. Målet är DirectX 12 + SM6 för Nanite och virtuella skuggor.
- **Prestanda:** målet är 60 bilder per sekund i 1440p på ett RTX 3060.

## Kontroller
| Knapp | Gör |
|---|---|
| WASD | gå / kör |
| Shift / Alt | spring / gå lugnt |
| Mus | titta |
| E | bil, dörrar, köpa |
| R (håll) | råna |
| Mellanslag | hoppa / handbroms |
| Q | byt vapen (händer, Pistol 19, kulsprutepistol, hagelgevär, automatkarbin) |
| Höger / vänster mus | sikta / skjut eller slå |
| J | telefonen: rånjobb och Storkuppen. I bilen byter J radiokanal |
| V | byt kamera |

## Plan framåt
1. **Grafiklyft:** DirectX 12 + Nanite, riktiga byggnader, Megascans-växter och vattenytor.
2. **Strid:** närstrid, fler vapen och skydd.
3. **Större kupper** i flera steg med flyktbilar.
4. **Mer liv:** väder, bilradio, motorcyklar och båtar.
5. **Prestanda och polering:** laddning i bakgrunden, LOD och optimering för 60 bilder per sekund.

### Klart i december 2026
- **Grafik:** DirectX 12 med SM6, Nanite och virtuella skuggor är på. Havet har rörliga vågor. Palmerna har böjda stammar och 13 blad. Träden har fylligare kronor och lövmaterial som släpper igenom ljus. Solen ger ljusstrålar.
- **Strid:** utan vapen slår Bill med vänster musknapp (tre olika slag). I vapenaffären finns nu även kulsprutepistol och hagelgevär. Q byter mellan vapnen du äger.
- **Storkuppen:** en kupp i fyra steg. Stjäl den svarta flyktbilen, kör till banken, töm valvet och fly hem till villan. Uppdraget visas överst på skärmen och som en lila prick på kartan.
- **Bilradio:** J i bilen byter mellan tre kanaler eller stänger av radion.
- **Vapen:** Bill har Standard-pistolen och en automatkarbin från start. Automatkarbinen skjuter så länge man håller in knappen.
- **Kroppshållning:** Bill håller vapnen med båda händerna. Pistolen hålls framför bröstet, och kolven på gevären ligger mot axeln. Siktar man sträcks armarna ut. Slagsmålet går slag, slag, spark.

## Uppdatering – Kaj, poliser, granater och skador
- Huvudpersonen heter **Kaj**, är alltid en man och börjar i t-shirt och shorts. **K** byter mellan 8 klädstilar.
- Kameran kan snurras runt Kaj så man ser honom framifrån. Kaj syns bakom ratten, och förare syns i andra bilar (även poliser).
- Parkerade bilar står på marken.
- Vapen hålls med riktigt grepp (fingrar runt kolven). Slag: jabb + kross, tredje slaget en spark.
- Skjutna personer haltar, stönar och ligger kvar på marken (inget blod – damm och träffeffekter i stället).
- Poliser i uniform och keps kliver ur polisbilen, springer efter Kaj och kan gripa honom.
- **Tab** = vapenhjul (tiden saktas ner), **G** = handgranat (5 från start, fler i vapenaffären).
- Fönster krossas när man skjuter, kulhål i väggar, sprickor och bråte när bilar krockar med hus, sotmärken efter granater.
- Träd och palmer har lövkort med riktiga blad i stället för solida gröna klot.
