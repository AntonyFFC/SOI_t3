# Magazyn producent–konsument na semaforach – koncepcja

## Koncepcja

- Magazyn to plik `magazyn.txt` z liczbą sztuk towaru, nadpisywaną przy każdej zmianie. Każdy wątek ma własny log (`producentN.log`, `konsumentN.log`), zapisy kończą się `fflush` + `fsync`.
- Dostęp do magazynu chroni semafor binarny.
- **Dziedziczenie sekcji krytycznej:** wątek, który nie może wstawić/pobrać całej partii, zwalnia semafor binarny i zasypia na własnym semaforze. Wątek wychodzący z sekcji krytycznej budzi najdłużej czekający wątek, który może teraz działać, i przekazuje mu sekcję bez zwalniania semafora binarnego. Jeśli takiego nie ma – zwalnia semafor binarny.
- Jeśli wszystkie wątki czekają albo skończyły pracę, program wypisuje „system zablokowany” i kończy się.

## Uruchomienie

```
./bufor n m a b c d k [przebiegi]
```

Bez liczby przebiegów program działa do przerwania. Z liczbą przebiegów na końcu wypisuje tabele wszystkich przebiegów: `OK` – od razu, `OK*` – po czekaniu, `czeka` – nadal czeka.

## Warianty

| Wariant | Polecenie | n | m | [a; b] | [c; d] | k |
|---|---|---|---|---|---|---|
| 1 – równowaga | `./bufor 3 3 1 4 1 4 10 10` | 3 | 3 | [1; 4] | [1; 4] | 10 |
| 2 – nierównowaga | `./bufor 1 3 1 4 1 4 10 10` | 1 | 3 | [1; 4] | [1; 4] | 10 |
| 3 – blokada | `./bufor 3 3 4 4 3 3 5 10` | 3 | 3 | [4; 4] | [3; 3] | 5 |

## Schemat działania wątku

![Jeden przebieg wątku](flowchart.png)

## Wyniki

### Wariant 1 – równowaga

<img src="wynik_1.png" class="wynik">

Fragment logu – dziedziczenie sekcji krytycznej w obie strony:

```
n=3 m=3 partia P=[1;4] K=[1;4] k=10 przebiegi=10

K1 it 1: chce -3  stan  0        czeka
P1 it 1: chce +3  stan  0 ->  3  OK
K1 it 1: chce -3  stan  3 ->  0  OK
...
P2 it 4: chce +2  stan  9        czeka
K1 it 4: chce -2  stan  9 ->  7  OK
P2 it 4: chce +2  stan  7 ->  9  OK
```

Konsument czeka przy pustym magazynie, producent przy prawie pełnym. Wątek, który zmienił stan magazynu, od razu przekazuje sekcję krytyczną czekającemu. Na koniec ostatniego zapotrzebowania K3 nie da się spełnić i program wykrywa zablokowanie.

### Wariant 2 – nierównowaga (1 producent, 3 konsumentów)

<img src="wynik_2.png" class="wynik">

Producent nigdy nie czeka, konsumenci prawie zawsze. Ostatnią partię producenta mogli wziąć wszyscy trzej konsumenci – dostał ją K1, bo czekał najdłużej. Potem wszyscy konsumenci czekają i program wykrywa zablokowanie.

### Wariant 3 – system sam się blokuje

<img src="wynik_3.png" class="wynik">

Stan magazynu zmienia się zawsze tak samo: 0 → 4 → 1 → 5 → 2. Przy 2 sztukach producent nie zmieści partii 4, a konsument nie dostanie 3 – wszystkie wątki śpią.

## Wnioski

1. Semafor binarny zapewnia wzajemne wykluczanie przy dostępie do pliku magazynu.
2. Dzięki dziedziczeniu sekcji krytycznej czekający wątek śpi zamiast aktywnie czekać, a po obudzeniu ma gwarancję, że jego warunek jest spełniony.
3. Poprawna synchronizacja nie gwarantuje braku zablokowania – wariant 3 blokuje się zawsze.
