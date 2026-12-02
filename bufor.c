/* gcc -Wall -pthread bufor.c -o bufor ; ./bufor n m a b c d k [przebiegi] */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>

#define MAX_W 10         /* maks. producentow / konsumentow */
#define TABELA 10        /* ile pierwszych przebiegow pokazac w tabeli */
#define PRZERWA_MS 1000  /* minimalny czas miedzy partiami */
#define MAGAZYN "magazyn.txt"

static int n, m, a, b, c, d, k, limit;

static sem_t mutex;                  /* sekcja krytyczna */
static sem_t prywatny[2 * MAX_W];    /* na nim czeka watek, ktory nie moze dzialac */
static int chce[2 * MAX_W];          /* > 0: watek czeka na tyle sztuk */
static sem_t koniec;
static volatile sig_atomic_t przerwano = 0;

/* watki 0..n-1 to producenci, n..n+m-1 konsumenci */
static char wynik[2 * MAX_W][TABELA][16];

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
    struct timespec t;
    struct tm tm;
    va_list ap;

    clock_gettime(CLOCK_REALTIME, &t);
    localtime_r(&t.tv_sec, &tm);
    fprintf(log, "%02d:%02d:%02d.%03ld  ", tm.tm_hour, tm.tm_min, tm.tm_sec,
            t.tv_nsec / 1000000);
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

/* Wyjscie z sekcji krytycznej z dziedziczeniem: jesli ktorys czekajacy
   watek moze teraz dzialac, budzimy go i przekazujemy mu sekcje
   (mutex zostaje zajety). Najpierw sprawdzamy druga strone. */
static void wyjdz(int ja, int stan)
{
    int start = ja < n ? n : 0;
    for (int x = 0; x < n + m; x++) {
        int j = (start + x) % (n + m);
        if (chce[j] && mozna(j, chce[j], stan)) {
            chce[j] = 0;
            sem_post(&prywatny[j]);
            return;
        }
    }
    sem_post(&mutex);
}

static void *praca(void *arg)
{
    int ja = (int)(long)arg;
    int prod = ja < n;
    int nr = prod ? ja + 1 : ja - n + 1;
    char typ = prod ? 'P' : 'K';
    char znak = prod ? '+' : '-';
    unsigned ziarno = (unsigned)time(NULL) ^ (ja * 7919u);
    char nazwa[32];

    snprintf(nazwa, sizeof nazwa, prod ? "producent%d.log" : "konsument%d.log", nr);
    FILE *log = fopen(nazwa, "w");

    for (int i = 0; limit == 0 || i < limit; i++) {
        usleep((PRZERWA_MS + rand_r(&ziarno) % 500) * 1000);
        int ile = prod ? a + rand_r(&ziarno) % (b - a + 1)
                       : c + rand_r(&ziarno) % (d - c + 1);
        loguj(log, prod ? "wyprodukowano partie %d szt."
                        : "zapotrzebowanie na partie %d szt.", ile);
        int czekal = 0;

        sem_wait(&mutex);
        int stan = czytaj_magazyn();
        if (!mozna(ja, ile, stan)) {
            printf("%c%d it%2d: chce %c%d  stan %2d        czeka\n",
                   typ, nr, i + 1, znak, ile, stan);
            loguj(log, "czeka (magazyn %d/%d)", stan, k);
            if (i < TABELA)
                snprintf(wynik[ja][i], 16, "%c%d czeka", znak, ile);
            chce[ja] = ile;
            czekal = 1;
            sem_post(&mutex);
            sem_wait(&prywatny[ja]);         /* dziedziczymy sekcje krytyczna */
            stan = czytaj_magazyn();
        }
        int nowy = prod ? stan + ile : stan - ile;
        zapisz_magazyn(nowy);
        printf("%c%d it%2d: chce %c%d  stan %2d -> %2d  OK\n",
               typ, nr, i + 1, znak, ile, stan, nowy);
        loguj(log, prod ? "wstawiono partie %d szt. (magazyn %d -> %d)"
                        : "pobrano partie %d szt. (magazyn %d -> %d)", ile, stan, nowy);
        if (i < TABELA)
            snprintf(wynik[ja][i], 16, "%c%d %s", znak, ile, czekal ? "OK*" : "OK");
        wyjdz(ja, nowy);
    }

    fclose(log);
    sem_post(&koniec);
    return NULL;
}

static void ctrl_c(int s)
{
    (void)s;
    przerwano = 1;
    sem_post(&koniec);
}

static void drukuj_tabele(const char *tytul, char typ, int od, int ile, int wiersze)
{
    printf("\n%s\n it ", tytul);
    for (int j = 0; j < ile; j++)
        printf("|   %c%d    ", typ, j + 1);
    printf("\n----");
    for (int j = 0; j < ile; j++)
        printf("+---------");
    printf("\n");
    for (int i = 0; i < wiersze; i++) {
        printf(" %2d ", i + 1);
        for (int j = 0; j < ile; j++)
            printf("| %-8s", wynik[od + j][i]);
        printf("\n");
    }
}

int main(int argc, char *argv[])
{
    if (argc < 8) {
        fprintf(stderr, "uzycie: %s n m a b c d k [przebiegi]\n"
                "  n, m - liczba producentow, konsumentow (1..%d)\n"
                "  [a;b] - partia producenta, [c;d] - partia konsumenta\n"
                "  k - pojemnosc magazynu, przebiegi - 0 lub brak = bez konca\n",
                argv[0], MAX_W);
        return 1;
    }
    n = atoi(argv[1]); m = atoi(argv[2]);
    a = atoi(argv[3]); b = atoi(argv[4]);
    c = atoi(argv[5]); d = atoi(argv[6]);
    k = atoi(argv[7]);
    limit = argc > 8 ? atoi(argv[8]) : 0;
    if (n < 1 || n > MAX_W || m < 1 || m > MAX_W || a < 1 || a > b ||
        c < 1 || c > d || k < 1 || limit < 0) {
        fprintf(stderr, "bledne parametry\n");
        return 1;
    }

    printf("n=%d m=%d partia P=[%d;%d] K=[%d;%d] k=%d przebiegi=%s\n\n",
           n, m, a, b, c, d, k, limit ? argv[8] : "bez konca");

    zapisz_magazyn(0);
    sem_init(&mutex, 0, 1);
    sem_init(&koniec, 0, 0);
    for (int j = 0; j < n + m; j++)
        sem_init(&prywatny[j], 0, 0);

    /* Ctrl+C obsluguje tylko main - watki maja SIGINT zablokowany */
    sigset_t sig;
    sigemptyset(&sig);
    sigaddset(&sig, SIGINT);
    pthread_sigmask(SIG_BLOCK, &sig, NULL);

    pthread_t t[2 * MAX_W];
    for (long j = 0; j < n + m; j++)
        pthread_create(&t[j], NULL, praca, (void *)j);

    signal(SIGINT, ctrl_c);
    pthread_sigmask(SIG_UNBLOCK, &sig, NULL);

    int skonczone = 0;
    while (skonczone < n + m && !przerwano)
        if (sem_wait(&koniec) == 0 && !przerwano)
            skonczone++;

    if (przerwano)                       /* zatrzymujemy watki na czas wydruku */
        while (sem_wait(&mutex) == -1 && errno == EINTR)
            ;

    int wiersze = limit && limit < TABELA ? limit : TABELA;
    drukuj_tabele("PRODUCENCI", 'P', 0, n, wiersze);
    drukuj_tabele("KONSUMENCI", 'K', n, m, wiersze);
    printf("\nMagazyn: %d/%d%s\n", czytaj_magazyn(), k, przerwano ? " (przerwano)" : "");
    printf("OK = od razu, OK* = po czekaniu, czeka = nadal czeka\n");
    fflush(stdout);
    _exit(0);
}
