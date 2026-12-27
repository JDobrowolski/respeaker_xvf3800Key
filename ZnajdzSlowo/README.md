# ZnajdzSlowo

Szuka słowa kluczowego „punapu" w nagraniu siecią z `respeaker_xvf3800Key`. Liczy ten sam kod co na ESP32.

    znajdz nagranie.m4a                      lista: od, do, wynik
    znajdz a.wav b.mp3 -w slowa              zapisuje też znalezione słowa jako WAV 16 kHz mono
    znajdz nagranie.m4a -p 0.8               niższy próg: więcej trafień, więcej pomyłek
    znajdz nagranie.m4a -m inna.kws -v       inna sieć, wykres wyniku co sekundę
    znajdz -k folder                         ocena wszystkich nagrań z folderu, jedna linia na plik

- Domyślna sieć: `..\kws\models\moje.kws`. Po nowym treningu do tego pliku narzędzie od razu używa nowej wersji.
- Formaty: wszystko, co czyta `ffmpeg` (musi być w PATH).
- Kod wyjścia: 0 znaleziono, 1 brak słowa, 2 błąd.
- Inaczej niż w urządzeniu nie ma 1,5 s przerwy po wykryciu, więc wyników może być trochę więcej.
- Granice są orientacyjne: gdy przed słowem nie ma pauzy, wycinek obejmie też kawałek sąsiedniego słowa.
- `moje.kws` z 2026-12-27: na nagraniach spoza treningu 10 z 11 prawdziwych „punapu", 0 fałszywych alarmów
  na 11 podobnych słowach i w 38 minutach mowy. Poprzednia wersja: `-m ...\models\moje_2026-12-26.kws`.

Budowanie (TCC64): `build.bat`
