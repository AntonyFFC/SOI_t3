/* gcc -Wall -pthread bufor.c -o bufor ; ./bufor [n m a b c d k przebiegi]  (domyslne w bufor.conf) */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <time.h>

#define MAX_W 10
#define MAX_P 20
#define MAGAZYN "magazyn.txt"
#define KONFIG "bufor.conf"

static int n, m, a, b, c, d, k, przebiegi;

static sem_t binarny;
static sem_t prywatny[2 * MAX_W];    /* tu spi czekajacy watek */
static int chce[2 * MAX_W];
static int czeka_od[2 * MAX_W];
static int licznik, czekajacych, skonczonych;

/* watki 0..n-1 to producenci, n..n+m-1 konsumenci */
static char wynik[2 * MAX_W][MAX_P][16];

static int czytaj_magazyn(void)
{
    int s = 0;
    FILE *f = fopen(MAGAZYN, "r");
    if (f) {
        if (fscanf(f, "%d", &s) != 1)
            s = 0;
        fclose(f);
    }
    return s;
}

static void zapisz_magazyn(int s)
{
    FILE *f = fopen(MAGAZYN, "w");
    fprintf(f, "%d\n", s);
    fflush(f);
    fsync(fileno(f));
    fclose(f);
}

static void loguj(FILE *log, const char *fmt, ...)
{
    char czas[16];
    time_t t = time(NULL);
    struct tm tm;
    va_list ap;

    strftime(czas, sizeof czas, "%H:%M:%S", localtime_r(&t, &tm));
    fprintf(log, "%s  ", czas);
    va_start(ap, fmt);
    vfprintf(log, fmt, ap);
    va_end(ap);
    fputc('\n', log);
    fflush(log);
    fsync(fileno(log));
}

static int mozna(int j, int ile, int stan)
{
    return j < n ? stan + ile <= k : stan >= ile;
}

static void drukuj_wynik(const char *uwaga)
{
    for (int s = 0; przebiegi && s < 2; s++) {
        int od = s ? n : 0, ile = s ? m : n;
        printf("\n%s\n it ", s ? "KONSUMENCI" : "PRODUCENCI");
        for (int j = 0; j < ile; j++)
            printf("|   %c%d    ", s ? 'K' : 'P', j + 1);
        printf("\n----");
        for (int j = 0; j < ile; j++)
            printf("+---------");
        printf("\n");
        for (int i = 0; i < przebiegi; i++) {
            printf(" %2d ", i + 1);
            for (int j = 0; j < ile; j++)
                printf("| %-8s", wynik[od + j][i]);
            printf("\n");
        }
    }
    printf("\nMagazyn: %d/%d%s\n", czytaj_magazyn(), k, uwaga);
    printf("OK = od razu, OK* = po czekaniu, czeka = nadal czeka\n");
}

static void sprawdz_blokade(void)
{
    if (czekajacych > 0 && czekajacych + skonczonych == n + m) {
        drukuj_wynik(" (system zablokowany)");
        exit(0);
    }
}

/* dziedziczenie: sekcje dostaje najdluzej czekajacy, ktory moze dzialac */
static void wyjdz(int stan)
{
    int w = -1;
    for (int j = 0; j < n + m; j++)
        if (chce[j] && mozna(j, chce[j], stan) && (w < 0 || czeka_od[j] < czeka_od[w]))
            w = j;

    if (w >= 0) {
        chce[w] = 0;
        czekajacych--;
        sem_post(&prywatny[w]);
    } else {
        sprawdz_blokade();
        sem_post(&binarny);
    }
}

static void *praca(void *arg)
{
    int ja = (int)(long)arg, prod = ja < n, nr = prod ? ja + 1 : ja - n + 1;
    char typ = prod ? 'P' : 'K', znak = prod ? '+' : '-', nazwa[32];
    unsigned ziarno = (unsigned)time(NULL) ^ (ja * 7919u);

    snprintf(nazwa, sizeof nazwa, prod ? "producent%d.log" : "konsument%d.log", nr);
    FILE *log = fopen(nazwa, "w");

    for (int i = 0; przebiegi == 0 || i < przebiegi; i++) {
        usleep((1000 + rand_r(&ziarno) % 500) * 1000);
        int ile = prod ? a + rand_r(&ziarno) % (b - a + 1)
                       : c + rand_r(&ziarno) % (d - c + 1);
        loguj(log, prod ? "wyprodukowano partie %d szt." : "zapotrzebowanie na partie %d szt.", ile);

        sem_wait(&binarny);
        int stan = czytaj_magazyn(), czekal = 0;
        if (!mozna(ja, ile, stan)) {
            printf("%c%d it%2d: chce %c%d  stan %2d        czeka\n", typ, nr, i + 1, znak, ile, stan);
            loguj(log, "czeka (magazyn %d/%d)", stan, k);
            if (i < MAX_P)
                snprintf(wynik[ja][i], 16, "%c%d czeka", znak, ile);
            chce[ja] = ile;
            czeka_od[ja] = licznik++;
            czekajacych++;
            czekal = 1;
            sprawdz_blokade();
            sem_post(&binarny);
            sem_wait(&prywatny[ja]);                 /* dziedziczymy sekcje krytyczna */
            stan = czytaj_magazyn();
        }
        int nowy = prod ? stan + ile : stan - ile;
        zapisz_magazyn(nowy);
        printf("%c%d it%2d: chce %c%d  stan %2d -> %2d  OK\n", typ, nr, i + 1, znak, ile, stan, nowy);
        loguj(log, prod ? "wstawiono partie %d szt. (magazyn %d -> %d)"
                        : "pobrano partie %d szt. (magazyn %d -> %d)", ile, stan, nowy);
        if (i < MAX_P)
            snprintf(wynik[ja][i], 16, "%c%d %s", znak, ile, czekal ? "OK*" : "OK");
        if (i == przebiegi - 1)
            skonczonych++;
        wyjdz(nowy);
    }
    fclose(log);
    return NULL;
}

int main(int argc, char *argv[])
{
    int *param[] = {&n, &m, &a, &b, &c, &d, &k, &przebiegi};

    FILE *f = fopen(KONFIG, "r");           /* jedna linia: n m a b c d k przebiegi */
    for (int i = 0; f && i < 8 && fscanf(f, "%d", param[i]) == 1; i++)
        ;
    if (f)
        fclose(f);
    for (int i = 1; i < argc && i <= 8; i++)  /* argumenty nadpisuja kolejne wartosci */
        *param[i - 1] = atoi(argv[i]);

    if (n < 1 || n > MAX_W || m < 1 || m > MAX_W || a < 1 || a > b ||
        c < 1 || c > d || k < 1 || przebiegi < 0 || przebiegi > MAX_P) {
        fprintf(stderr, "bledne parametry (sprawdz %s)\n", KONFIG);
        return 1;
    }
    printf("n=%d m=%d partia P=[%d;%d] K=[%d;%d] k=%d przebiegi=", n, m, a, b, c, d, k);
    przebiegi ? printf("%d\n\n", przebiegi) : printf("bez konca\n\n");

    zapisz_magazyn(0);
    sem_init(&binarny, 0, 1);
    for (int j = 0; j < n + m; j++)
        sem_init(&prywatny[j], 0, 0);

    pthread_t t[2 * MAX_W];
    for (long j = 0; j < n + m; j++)
        pthread_create(&t[j], NULL, praca, (void *)j);
    for (int j = 0; j < n + m; j++)
        pthread_join(t[j], NULL);

    drukuj_wynik("");
    return 0;
}
