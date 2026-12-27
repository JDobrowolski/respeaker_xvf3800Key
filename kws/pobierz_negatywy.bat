@echo off
rem Pobiera polska mowe z audiobookow LibriVox (domena publiczna) jako negatywy do treningu:
rem do 10 minut na rozdzial, kazdy plik to inny lektor, 16 kHz mono -> dataset\negative\librivox\*.wav
rem Pliki, ktore juz sa, zostaja bez zmian. Wymaga curl (Windows 10+) i ffmpeg w PATH.
rem NIE dodawac lektora Piotr Nater: czyta ..\testdata\wilk2.wav (nagranie testowe).
rem UWAGA: boy1 to takze Piotr Nater (stary zestaw) - dlatego nie jest juz pobierany.
setlocal
cd /d "%~dp0"
set "D=dataset\negative\librivox"
set "BLEDY=0"
if not exist "%D%" mkdir "%D%"
where ffmpeg >NUL 2>NUL || (echo Brak ffmpeg w PATH - zainstaluj: winget install ffmpeg & exit /b 1)

rem      katalog archive.org                plik                                       nazwa      start [s]
call :get potop1_2209_librivox              potop1_01_sienkiewicz_64kb.mp3             potop1      0
call :get na_srebrnym_globie_1705_librivox  nasrebrnymglobie_01_Zulawski_64kb.mp3      globie1     0
call :get siedem_wybranych_1202_librivox    siedemwybranychopowiadan_1a_orkan_64kb.mp3 siedem1     0
rem od 40 s: bez angielskiej zapowiedzi LibriVox
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_01_schulz_64kb.mp3       iapetus     40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_02_schulz_64kb.mp3       wycislik    40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_03_schulz_64kb.mp3       kordas      40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_04_schulz_64kb.mp3       cicoree     40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_07_schulz_64kb.mp3       slodkowska  40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_08_schulz_64kb.mp3       tomker      40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_09_schulz_64kb.mp3       zera        40
call :get sklepy_cynamonowe_1004_librivox   sklepy_cynamonowe_12_schulz_64kb.mp3       malek       40
call :get doktormuchoapski_1604_librivox    doktormucholapski_11_erazm_64kb.mp3        krzys       40
call :get doktormuchoapski_1604_librivox    doktormucholapski_14_erazm_64kb.mp3        godfrey     40
call :get doktormuchoapski_1604_librivox    doktormucholapski_23_erazm_64kb.mp3        murawski    40
call :get tajemnica_baskervile_1302_librivox tajemnicabaskervillow_02_doyle_64kb.mp3   zaliwski    40
call :get tajemnica_baskervile_1302_librivox tajemnicabaskervillow_07_doyle_64kb.mp3   izaura      40
call :get wampir_1309_librivox              wampir_02_reymont_64kb.mp3                 unfinished8 40
call :get moralnosc_pani_dulskiej_1005_librivox dulskiej_1_zapolska_64kb.mp3           czaykowska  40
call :get manifestkomunistyczny_2012_librivox manifestkomunistyczny_01_marx_64kb.mp3   blazeiro    40
call :get balladyna_2012_librivox           balladyna_01_slowacki_64kb.mp3             reinfuss    40
call :get wnieznaneswiaty_2608_librivox     wnieznaneswiaty_02_uminski_64kb.mp3        glys        40
call :get balladyiromanse_1703_librivox     balladyiromanse_03_mickiewicz_64kb.mp3     leksandrowna 40
echo Gotowe: %D%, nieudane: %BLEDY%
if not "%BLEDY%"=="0" exit /b 1
exit /b 0

:get
if exist "%D%\%3.wav" (echo %3.wav juz jest & exit /b 0)
echo Pobieram %2 ...
curl -sL --fail --retry 3 -o "%D%\%3.mp3" "https://archive.org/download/%1/%2"
if errorlevel 1 goto blad
ffmpeg -nostdin -loglevel error -y -ss %4 -i "%D%\%3.mp3" -t 600 -ac 1 -ar 16000 -sample_fmt s16 "%D%\%3.wav"
if errorlevel 1 goto blad
del "%D%\%3.mp3"
exit /b 0
:blad
echo   nie udalo sie: %1/%2
del "%D%\%3.mp3" "%D%\%3.wav" 2>NUL
set /a BLEDY+=1
exit /b 0
