/*
 * znajdz.c - szuka slowa kluczowego ("punapu") w nagraniu siecia z respeaker_xvf3800Key.
 * Cechy, siec i wynik liczy ten sam kod co na ESP32 (components\kws). Dekodowanie: ffmpeg.
 * Inaczej niz w urzadzeniu nie ma czasu martwego po wykryciu, wiec slowa mowione
 * jedno po drugim nie przepadaja.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "kws_detect.h"

#define PRZED 50                 /* ramek ciszy (20 ms) przed nagraniem: siec potrzebuje 1 s historii */
#define PO    25                 /* i po nagraniu */
#define PRZERWA 15               /* 0,3 s ponizej progu rozdziela wykrycia */

static const wchar_t *POMOC =
    L"znajdz - szuka slowa kluczowego w nagraniu\n\n"
    L"  znajdz nagranie.m4a [wiecej plikow albo folderow...] [opcje]\n\n"
    L"  -m PLIK.kws   inna siec (domyslnie respeaker_xvf3800Key\\kws\\models\\moje.kws)\n"
    L"  -p 0.9        prog 0..1; wyzszy = mniej falszywych (domyslnie zapisany w sieci)\n"
    L"  -w KATALOG    zapisz znalezione slowa jako WAV 16 kHz mono (nie nadpisuje)\n"
    L"  -k            krotko: jedna linia na plik (najwyzszy wynik, ile wykryc) i podsumowanie\n"
    L"  -v            pokaz tez najwyzszy wynik w kazdej sekundzie\n\n"
    L"Formaty: wszystko, co czyta ffmpeg. Kod wyjscia: 0 znaleziono, 1 brak slowa, 2 blad.\n";

static void pisz(FILE *f, const wchar_t *w)           /* UTF-16 -> UTF-8 */
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = (char *)malloc(n);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    fputs(s, f);
    free(s);
}

static void *wczytaj(const wchar_t *p, size_t *n)
{
    FILE *f = _wfopen(p, L"rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    void *b = malloc(*n + 1);
    size_t k = fread(b, 1, *n, f);
    fclose(f);
    if (k != *n) { free(b); return NULL; }
    return b;
}

/* ffmpeg uruchamiany bez powloki: nazwy z polskimi literami, spacjami, & i % sa bezpieczne */
static int16_t *dekoduj(const wchar_t *plik, int *n)
{
    wchar_t pelna[4096], cmd[4400];
    DWORD d = GetFullPathNameW(plik, 4096, pelna, NULL);
    if (!d || d >= 4096) return NULL;
    _snwprintf(cmd, 4400, L"ffmpeg -v error -nostdin -i \"%s\" -vn -ac 1 -ar 16000 -f s16le -", pelna);
    cmd[4399] = 0;
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &sa, 1 << 16)) return NULL;
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = w; si.hStdError = GetStdHandle(STD_ERROR_HANDLE); si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(r); CloseHandle(w);
        fprintf(stderr, "Nie moge uruchomic ffmpeg (musi byc w PATH).\n");
        return NULL;
    }
    CloseHandle(w);
    size_t cap = 1 << 20, len = 0;
    char *b = (char *)malloc(cap);
    DWORD k;
    while (ReadFile(r, b + len, (DWORD)(cap - len), &k, NULL) && k) {
        len += k;
        if (len == cap) { cap *= 2; b = (char *)realloc(b, cap); }
    }
    CloseHandle(r);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD kod = 1;
    GetExitCodeProcess(pi.hProcess, &kod);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    if (kod || len < 2) { free(b); return NULL; }
    *n = (int)(len / 2);
    return (int16_t *)b;
}

static int zapisz_wav(const wchar_t *kat, const char *slowo, const int16_t *x, int n, wchar_t *cel)
{
    static int nr = 1;
    for (;; nr++) {
        _snwprintf(cel, 4096, L"%s\\%S_%03d.wav", kat, slowo, nr);
        if (GetFileAttributesW(cel) == INVALID_FILE_ATTRIBUTES) break;
    }
    FILE *f = _wfopen(cel, L"wb");
    if (!f) return -1;
    uint32_t db = (uint32_t)n * 2, riff = 36 + db, u = 16, sr = KWS_SR, br = KWS_SR * 2;
    uint16_t a = 1, b = 2, c = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&u, 4, 1, f);
    fwrite(&a, 2, 1, f); fwrite(&a, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&b, 2, 1, f); fwrite(&c, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&db, 4, 1, f);
    int ok = fwrite(x, 2, n, f) == (size_t)n;
    if (fclose(f)) ok = 0;
    return ok ? 0 : -1;
}

/* granice slowa: od najglosniejszej ramki okna w obie strony, dziury do 0,2 s (przerwa przed "pu") */
static void granice(const float *en, int nh, int h, int *a, int *b)
{
    int p = h - KWS_FRAMES < 0 ? 0 : h - KWS_FRAMES, m = p;
    for (int i = p; i <= h; i++) if (en[i] > en[m]) m = i;
    float th = en[m] - 25;
    int kon = h + 5 < nh ? h + 5 : nh - 1;
    *a = *b = m;
    for (int i = m, cisza = 0; i >= p && cisza <= 10; i--) if (en[i] > th) { *a = i; cisza = 0; } else cisza++;
    for (int i = m, cisza = 0; i <= kon && cisza <= 10; i++) if (en[i] > th) { *b = i; cisza = 0; } else cisza++;
}

static int krotko;                                     /* -k */

static int szukaj(const wchar_t *plik, const nn_model *m, const kws_meta *meta, float prog, const wchar_t *kat, int gadaj)
{
    int n = 0;
    int16_t *x = dekoduj(plik, &n);
    if (!krotko) pisz(stdout, plik);
    if (!x) {
        if (krotko) pisz(stdout, plik);
        printf("\n"); fflush(stdout); fprintf(stderr, "  BLAD: nie moge odczytac nagrania\n"); return -1;
    }
    int nh = PRZED + (n + KWS_HOP - 1) / KWS_HOP + PO;
    int16_t *y = (int16_t *)calloc((size_t)nh * KWS_HOP, 2);
    memcpy(y + PRZED * KWS_HOP, x, (size_t)n * 2);
    free(x);
    if (!krotko) printf("  (%.1f s)\n", n / (double)KWS_SR);

    float *sc = (float *)calloc(nh, sizeof(float)), *en = (float *)calloc(nh, sizeof(float));
    kws_det *d = (kws_det *)malloc(sizeof *d);
    if (kws_det_init(d, m, meta)) { fprintf(stderr, "  BLAD: brak pamieci\n"); free(d); free(sc); free(en); free(y); return -1; }
    d->thr = 2;                                        /* sam wynik, decyzja nizej */
    for (int h = 0; h < nh; h++) {
        int ran;
        kws_det_hop(d, y + (size_t)h * KWS_HOP, &ran);
        sc[h] = ran ? d->score : -1;                   /* -1: w tej ramce siec nie liczyla */
        en[h] = d->energy_db;
    }
    kws_det_free(d); free(d);

    if (gadaj && !krotko)
        for (int s = 0; s * KWS_SR < n; s++) {
            float mx = 0;
            for (int h = PRZED + s * 50; h < PRZED + s * 50 + 50 && h < nh; h++) if (sc[h] > mx) mx = sc[h];
            char pas[31];
            for (int i = 0; i < 30; i++) pas[i] = i < (int)(mx * 30) ? '#' : '.';
            pas[30] = 0;
            printf("    %4d s  %s %.2f\n", s, pas, mx);
        }

    int ile = 0;
    for (int h = 0; h < nh; h++) {
        if (sc[h] < prog) continue;
        int naj = h, ost = h;
        for (; h < nh && h - ost <= PRZERWA; h++) if (sc[h] >= prog) { ost = h; if (sc[h] > sc[naj]) naj = h; }
        h = ost;
        int a, b;
        granice(en, nh, naj, &a, &b);
        double ta = (a - PRZED) * 0.02, tb = (b + 1 - PRZED) * 0.02, kon = n / (double)KWS_SR;
        if (ta < 0) ta = 0;
        if (tb > kon) tb = kon;
        ile++;
        if (!krotko) printf("  %3d.  %6.2f - %6.2f s   \"%s\"   wynik %.2f", ile, ta, tb, meta->keyword, sc[naj]);
        if (kat) {
            int s0 = (a - 10) * KWS_HOP, s1 = (b + 11) * KWS_HOP;    /* 0,2 s zapasu */
            if (s0 < PRZED * KWS_HOP) s0 = PRZED * KWS_HOP;
            if (s1 > PRZED * KWS_HOP + n) s1 = PRZED * KWS_HOP + n;
            wchar_t cel[4096];
            if (s1 <= s0 || zapisz_wav(kat, meta->keyword, y + s0, s1 - s0, cel)) { fprintf(stderr, "   BLAD ZAPISU"); }
            else if (!krotko) { printf("   -> "); pisz(stdout, cel); }
        }
        if (!krotko) printf("\n");
    }
    if (krotko) {
        float mx = 0;
        for (int h = 0; h < nh; h++) if (sc[h] > mx) mx = sc[h];
        printf("%.2f  %3d  %7.1f s  ", mx, ile, n / (double)KWS_SR);
        pisz(stdout, plik);
        printf("\n");
    } else printf(ile ? "  Znaleziono: %d\n" : "  Nie znaleziono slowa.\n", ile);
    fflush(stdout);
    free(sc); free(en); free(y);
    return ile;
}

/* nagrania z folderu (bez podfolderow), alfabetycznie */
static int por(const void *a, const void *b) { return _wcsicmp(*(wchar_t *const *)a, *(wchar_t *const *)b); }

static int dodaj(const wchar_t *co, wchar_t ***pl, int np)
{
    static const wchar_t *ROZ[] = { L".wav", L".m4a", L".mp3", L".flac", L".ogg", L".opus", L".mp4", L".aac", L".wma", NULL };
    DWORD a = GetFileAttributesW(co);
    int start = np;
    wchar_t wz[4096];
    WIN32_FIND_DATAW fd;
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
        *pl = (wchar_t **)realloc(*pl, sizeof(wchar_t *) * (np + 1));
        (*pl)[np] = _wcsdup(co);
        return np + 1;
    }
    size_t dl = wcslen(co);
    const wchar_t *kr = dl && (co[dl - 1] == L'\\' || co[dl - 1] == L'/') ? L"" : L"\\";
    _snwprintf(wz, 4096, L"%s%s*", co, kr); wz[4095] = 0;
    HANDLE h = FindFirstFileW(wz, &fd);
    if (h == INVALID_HANDLE_VALUE) return np;
    do {
        const wchar_t *r = wcsrchr(fd.cFileName, L'.');
        int i = 0;
        if (!r || (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        while (ROZ[i] && _wcsicmp(r, ROZ[i])) i++;
        if (!ROZ[i]) continue;
        _snwprintf(wz, 4096, L"%s%s%s", co, kr, fd.cFileName); wz[4095] = 0;
        *pl = (wchar_t **)realloc(*pl, sizeof(wchar_t *) * (np + 1));
        (*pl)[np++] = _wcsdup(wz);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    qsort(*pl + start, np - start, sizeof(wchar_t *), por);
    return np;
}

int main(void)
{
    int argc, np = 0, gadaj = 0, wynik = 1;
    /* TCC nie ma shell32.def, stad reczne wczytanie */
    typedef wchar_t **(WINAPI *argw_t)(const wchar_t *, int *);
    argw_t argw = (argw_t)GetProcAddress(LoadLibraryA("shell32.dll"), "CommandLineToArgvW");
    wchar_t **av = argw ? argw(GetCommandLineW(), &argc) : NULL;
    if (!av) return 2;
    wchar_t domyslna[4096];
    const wchar_t *siec = NULL, *kat = NULL;
    float prog = -1;
    SetConsoleOutputCP(CP_UTF8);
    wchar_t **pliki = NULL;
    for (int i = 1; i < argc; i++) {
        int jest = i + 1 < argc;
        if (!wcscmp(av[i], L"-m") && jest) siec = av[++i];
        else if (!wcscmp(av[i], L"-w") && jest) kat = av[++i];
        else if (!wcscmp(av[i], L"-p") && jest) {
            wchar_t *e; prog = (float)wcstod(av[++i], &e);
            if (*e || prog <= 0 || prog > 1) { fprintf(stderr, "-p: liczba od 0 do 1, z kropka, np. 0.9\n"); return 2; }
        }
        else if (!wcscmp(av[i], L"-v")) gadaj = 1;
        else if (!wcscmp(av[i], L"-k")) krotko = 1;
        else if (av[i][0] == L'-') { fprintf(stderr, "Nieznana albo niepelna opcja: "); pisz(stderr, av[i]); fprintf(stderr, "\n\n"); pisz(stderr, POMOC); return 2; }
        else np = dodaj(av[i], &pliki, np);
    }
    if (!np) { pisz(stderr, POMOC); return 2; }
    if (!siec) {                                       /* wzgledem exe, wiec dziala z kazdego katalogu */
        DWORD k = GetModuleFileNameW(NULL, domyslna, 3900);
        while (k && domyslna[k - 1] != L'\\') k--;
        wcscpy(domyslna + k, L"..\\..\\respeaker_xvf3800Key\\kws\\models\\moje.kws");
        siec = domyslna;
    }
    size_t sz = 0;
    void *buf = wczytaj(siec, &sz);
    nn_model m; kws_meta meta;
    int e = buf ? kws_model_parse(buf, sz, &m, &meta, 1) : 0;
    if (!buf || e) {
        fprintf(stderr, buf ? "Zly plik sieci (blad %d): " : "Brak pliku sieci: ", e);
        pisz(stderr, siec); fprintf(stderr, "\n");
        return 2;
    }
    free(buf);
    if (prog < 0) prog = meta.threshold;
    if (kat && !CreateDirectoryW(kat, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        fprintf(stderr, "Nie moge utworzyc katalogu "); pisz(stderr, kat); fprintf(stderr, "\n"); return 2;
    }
    const wchar_t *nz = wcsrchr(siec, L'\\');
    printf("Siec: "); pisz(stdout, nz ? nz + 1 : siec); printf(", slowo \"%s\", prog %.2f\n\n", meta.keyword, prog);
    int trafione = 0, wykryc = 0, bledy = 0;
    if (krotko) printf("wynik ile     czas    plik\n");
    for (int i = 0; i < np; i++) {
        int k = szukaj(pliki[i], &m, &meta, prog, kat, gadaj);
        if (k < 0) wynik = 2;
        else if (k && wynik == 1) wynik = 0;
        if (k < 0) bledy++; else if (k) { trafione++; wykryc += k; }
    }
    if (krotko || np > 1) {
        printf("\nRazem: slowo w %d z %d plikow, wykryc: %d", trafione, np, wykryc);
        if (bledy) printf(", nieodczytane: %d", bledy);
        printf("\n");
    }
    return wynik;
}
