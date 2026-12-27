## Wynik z 2026-12-27: nowa `moje.kws`

Nagrania odłożone (`testowe.txt`), których trening nie widział: `kwstool ocen models\moje.kws dataset testowe.txt`

| | `moje_2026-12-26.kws` | `moje.kws` (próg 0,87) |
|---|---|---|
| prawdziwe „punapu” | 10 z 11 | 10 z 11 (brak `punapu_04`: 44,1 kHz, inny mikrofon) |
| złe słowa z `negative\moje` | 6 z 11 fałszywych | 0 z 11 |
| 38 min mowy (3 obcych lektorów, `boy1`, własna) | 25 alarmów | 0 |
| `wilk2.wav`, 5 min | 49 alarmów | 0 |

- Trening: `kwstool train dataset -o models\moje.kws -keyword punapu -bez testowe.txt -seed 1 -t 6` (wersja MSVC, 60 epok);
  z trzech losowań wybrane po walidacji, dziennik: `models\moje_trening.log`.
- `boy1.wav` i pliki testowe zostają w `dataset\`, pomija je `-bez testowe.txt`. Bez tej opcji test traci sens.
- Nowe w `kwstool`: `-bez`, `ocen`, większa waga własnych nagrań, douczanie na własnych pomyłkach.
- Wgrana do urządzenia 2026-12-27; `idf.py flash` wgrywa teraz `moje.kws`.
- Od 2026-12-27 urządzenie nadaje PRAWY kanał XVF3800 (x10); dotychczasowe nagrania są z lewego. Nowe próbki będą z prawego.
- Czego brakuje: rozmowa i tło nagrane ReSpeakerem (`noise\` nie istnieje), „punapu” innych osób i z daleka.

# Plan: lepsza sieć „punapu" (na 2026-12-27)

## Stan z 2026-12-26

| Test | `punapu.kws` (stara) | `moje.kws` (nowa) |
|---|---|---|
| `testdata\test_prawdziwe.wav`: 9 prawdziwych „punapu" spoza treningu | 0 z 9 | 8 z 9 |
| `testdata\test_niewyrazne.wav`: 21 niewyraźnych słów z syntezatora | 15 alarmów | 1 alarm |
| `testdata\wilk2.wav`: 5 min mowy, lektor jest też w treningu (`boy1.wav`) | 0 alarmów | 49 alarmów |
| `testdata\stream_test.wav`: ta sama mowa + 10 „punapu" z syntezatora | 10 z 10, 0 fałszywych | 2 z 10, 45 fałszywych |

- `moje.kws` NIE nadaje się do wgrania do urządzenia: za mało zwykłej mowy w `negative\` (40 min, 4 długie nagrania).
- `dataset\keyword`: 78 plików `.wav` (62 `punapu_*`, 10 `lektor_*`, 6 `tts_*`). 61 `tts_*.neg` to niewyraźne, trening je pomija.
  Nie dopisywać im `.wav`, bo wrócą do treningu jako dobre przykłady.
- Gradienty w `nn_train.c` sprawdzone numerycznie: poprawne.

## Do przygotowania (użytkownik)

- Najwygodniej nagrywać oknem `..\..\tools\nagrywarka\nagrywarka.exe` (samo znajduje urządzenie i zapisuje do właściwych folderów).
  Polecenia poniżej to wersja z wiersza poleceń. 2026-12-27 urządzenie miało adres 192.168.0.35, nie 192.168.1.35.
- [ ] ReSpeaker włączony i w sieci (w `recordWords.bat` ma adres 192.168.1.35).
- [ ] Komendy uruchamiać z folderu `kws`. Najpierw raz utworzyć foldery: `mkdir dataset\negative\moje dataset\noise`
- [ ] 10-20 minut zwykłej rozmowy, tych samych osób, które mówią „punapu", bez tego słowa (900 = sekundy):
      `..\host\vsmic.exe 192.168.1.35 record dataset\negative\moje\rozmowa1.wav 900`
      (nie `kwstool record`: odrzuca wypowiedzi dłuższe niż 1,6 s)
- [ ] Podobne słowa, pojedynczo: „napu", „puna", „puma", „papu", „na pół":
      `kwstool record 192.168.1.35 dataset\negative\moje -prefix inne`
- [ ] Kilka minut tła bez mowy (kuchnia, wentylator, TV bez głosów):
      `..\host\vsmic.exe 192.168.1.35 record dataset\noise\tlo1.wav 180`
- [ ] Więcej „punapu": inne osoby, 1 m / 3 m / z drugiego pokoju: `kwstool record 192.168.1.35 dataset\keyword`
- [ ] Odsłuchać `dataset\negative\tts\punapu_0012.wav`: jeśli słowo jest poprawne, przenieść do `keyword\`.
- [ ] Odsłuchać 10 plików `dataset\keyword\lektor_*.wav`.

Bez nagrań też można zacząć od punktu 1 poniżej.

## Do zrobienia (Claude)

1. [x] 2026-12-27: `pobierz_negatywy.bat` pobiera ok. 3 h mowy, 19 nowych lektorów po ok. 10 min.
   Uwaga: `boy1.wav` czyta Piotr Nater, ten sam lektor co `wilk2.wav`. Test `wilk2.wav` nie był więc „spoza treningu”.
   Przed treningiem wyjąć `boy1.wav` z `dataset\`.
2. Stały zestaw testowy poza `dataset\`. Dziś podział to „co 7. plik", więc po dodaniu plików do `keyword\`
   zmieni się i pliki z `test_prawdziwe.wav` mogą trafić do treningu. Odłożyć na stałe te nagrania:
   `punapu_0001, 0011, 0019, 0028, 0038, 0045, 0054, 0062, punapu_04`.
3. [x] 2026-12-27: poprawki w `kwstool.c`:
   - ostrzeżenie i kod wyjścia 3, gdy żaden próg nie spełnia warunków albo sieć wykrywa mniej niż połowę nagrań,
   - najlepsza epoka zapamiętywana także przy ujemnym wyniku; przerwana epoka się nie liczy,
   - końcówka słowa („napu”) jako zły przykład, pogłos i barwa mikrofonu w augmentacji,
   - limit alarmów na krótkich negatywach 5% (było 10%), opcja `-podobne`,
   - postęp widać od razu także po przekierowaniu do pliku,
   - `record` numeruje od najwyższego istniejącego numeru (wcześniej luki powodowały nadpisywanie nagrań).
4. [x] 2026-12-27: `build.bat msvc` (AVX2); bez opcji nadal TCC.
5. Trening do `models\moje.kws`; `punapu.kws` zostaje bez zmian. Dzisiejszą `moje.kws` zachować pod inną nazwą do porównania.
6. Powtórzyć 4 testy z tabeli. Dopiero dobry wynik: `kwstool upload`, za zgodą użytkownika.

Test na dowolnym nagraniu: `..\..\tools\ZnajdzSlowo\znajdz.exe plik.m4a`.
`zrob_testy.py KATALOG` to skrypt, którym powstały nagrania testowe (podział z 2026-12-26).
