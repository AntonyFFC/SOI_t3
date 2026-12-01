/* gcc -Wall -pthread bufor.c -o bufor ; ./bufor <wariant 1|2|3> [ziarno] */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <time.h>

#define ITER 10
#define MAX_WATKOW 3
#define TIMEOUT_MS 500   /* po tylu ms czekania watek rezygnuje (NIE) */

typedef struct {
    const char *nazwa;
    int P, K, M;
    int pmin, pmax;
    int kmin, kmax;
} Wariant;

static const Wariant WARIANTY[] = {
    {"rownowaga",    3, 3, 10, 1, 4, 1, 4},
    {"nierownowaga", 1, 3, 10, 1, 4, 1, 4},
    {"blokada",      3, 3,  5, 4, 4, 3, 3},
};

static Wariant w;
static unsigned ziarno0;

static int stan = 0;     /* liczba elementow w buforze */
static sem_t mutex;

/* wynik[0] - producenci, wynik[1] - konsumenci */
static char wynik[2][MAX_WATKOW][ITER][16];

typedef struct {
    int producent;
    int nr;
} Watek;

static long teraz_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void *praca(void *arg)
{
    Watek *ja = arg;
    char typ = ja->producent ? 'P' : 'K';
    char znak = ja->producent ? '+' : '-';
    int min = ja->producent ? w.pmin : w.kmin;
    int max = ja->producent ? w.pmax : w.kmax;
    unsigned ziarno = ziarno0 + ja->producent * 100 + ja->nr;

    for (int i = 0; i < ITER; i++) {
        int k = min + rand_r(&ziarno) % (max - min + 1);
        int czekal = 0, udalo = 0, koniec = 0;
        long start = teraz_ms();

        while (!koniec) {
            sem_wait(&mutex);                       /* sekcja krytyczna */
            int mozna = ja->producent ? (stan + k <= w.M) : (stan >= k);
            if (mozna) {                            /* cala porcja albo nic */
                int przed = stan;
                stan += ja->producent ? k : -k;
                printf("%c%d it%2d: chce %c%d  stan %2d -> %2d  OK\n",
                       typ, ja->nr, i + 1, znak, k, przed, stan);
                if (stan < 0 || stan > w.M)
                    printf("BLAD: stan %d poza zakresem 0..%d\n", stan, w.M);
                udalo = koniec = 1;
            } else if (!czekal) {
                printf("%c%d it%2d: chce %c%d  stan %2d        czeka\n",
                       typ, ja->nr, i + 1, znak, k, stan);
                czekal = 1;
            } else if (teraz_ms() - start > TIMEOUT_MS) {
                printf("%c%d it%2d: chce %c%d  stan %2d        NIE (rezygnuje)\n",
                       typ, ja->nr, i + 1, znak, k, stan);
                koniec = 1;
            }
            sem_post(&mutex);
            if (!koniec)
                usleep(1000);
        }

        snprintf(wynik[!ja->producent][ja->nr - 1][i], 16, "%c%d %s",
                 znak, k, udalo ? (czekal ? "OK*" : "OK") : "NIE");
        usleep((rand_r(&ziarno) % 50) * 1000);
    }
    return NULL;
}

static void drukuj_tabele(const char *tytul, char typ, int n, int strona)
{
    printf("\n%s\n it ", tytul);
    for (int j = 0; j < n; j++)
        printf("|   %c%d    ", typ, j + 1);
    printf("\n----");
    for (int j = 0; j < n; j++)
        printf("+---------");
    printf("\n");
    for (int i = 0; i < ITER; i++) {
        printf(" %2d ", i + 1);
        for (int j = 0; j < n; j++)
            printf("| %-7s ", wynik[strona][j][i]);
        printf("\n");
    }
}

int main(int argc, char *argv[])
{
    int nr = argc > 1 ? atoi(argv[1]) : 0;
    if (nr < 1 || nr > 3) {
        fprintf(stderr, "uzycie: %s <wariant 1|2|3> [ziarno]\n", argv[0]);
        return 1;
    }
    w = WARIANTY[nr - 1];
    ziarno0 = argc > 2 ? (unsigned)atoi(argv[2]) : (unsigned)time(NULL);

    printf("Wariant %d (%s): P=%d K=%d M=%d porcja P=%d..%d K=%d..%d ziarno=%u\n\n",
           nr, w.nazwa, w.P, w.K, w.M, w.pmin, w.pmax, w.kmin, w.kmax, ziarno0);

    sem_init(&mutex, 0, 1);

    pthread_t t[2 * MAX_WATKOW];
    Watek dane[2 * MAX_WATKOW];
    int n = 0;
    for (int j = 0; j < w.P; j++, n++) {
        dane[n] = (Watek){1, j + 1};
        pthread_create(&t[n], NULL, praca, &dane[n]);
    }
    for (int j = 0; j < w.K; j++, n++) {
        dane[n] = (Watek){0, j + 1};
        pthread_create(&t[n], NULL, praca, &dane[n]);
    }
    for (int j = 0; j < n; j++)
        pthread_join(t[j], NULL);

    sem_destroy(&mutex);

    drukuj_tabele("PRODUCENCI", 'P', w.P, 0);
    drukuj_tabele("KONSUMENCI", 'K', w.K, 1);
    printf("\nStan koncowy bufora: %d/%d\n", stan, w.M);
    printf("OK = od razu, OK* = po czekaniu, NIE = rezygnacja po %d ms (nic nie zmieniono)\n",
           TIMEOUT_MS);
    return 0;
}
