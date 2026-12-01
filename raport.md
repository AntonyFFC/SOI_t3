# Bufor producent–konsument na semaforach – koncepcja

## Koncepcja

- Bufor to licznik `stan` (0..M). Każdy wątek w każdym z 10 przebiegów losuje porcję k.
- **Wszystko albo nic:** porcja jest dodawana/wyjmowana w całości albo wcale. Jeśli się nie da, wątek czeka i ponawia próbę.
- **Sekcja krytyczna:** sprawdzenie warunku i zmiana `stan` są chronione semaforem binarnym `mutex`. Czekanie odbywa się poza nią.
- Po 500 ms czekania wątek rezygnuje (`NIE`), żeby program się kończył nawet przy zablokowaniu.

![Jeden przebieg wątku](flowchart.png)

Oznaczenia: `OK` – od razu, `OK*` – po czekaniu, `NIE` – rezygnacja (nic nie zmieniono).

## Warianty

| Wariant | Producenci | Konsumenci | M | Porcja producenta | Porcja konsumenta |
|---|---|---|---|---|---|
| 1 – równowaga | 3 | 3 | 10 | 1–4 | 1–4 |
| 2 – nierównowaga | 1 | 3 | 10 | 1–4 | 1–4 |
| 3 – blokada | 3 | 3 | 5 | 4 | 3 |

Uruchomienie: `./bufor 1`, `./bufor 2`, `./bufor 3`.

## Wyniki

### Wariant 1 – równowaga

```
PRODUCENCI                              KONSUMENCI
 it |   P1    |   P2    |   P3          it |   K1    |   K2    |   K3
----+---------+---------+---------     ----+---------+---------+---------
  1 | +3 OK   | +1 OK   | +3 OK          1 | -2 OK   | -3 OK   | -1 OK
  2 | +2 OK   | +1 OK   | +3 OK          2 | -1 OK   | -3 OK   | -1 OK
  3 | +1 OK   | +3 OK   | +1 OK          3 | -4 OK*  | -2 OK*  | -4 OK
  4 | +1 OK   | +3 OK   | +2 OK          4 | -1 OK*  | -4 OK*  | -2 OK
  5 | +1 OK   | +4 OK   | +3 OK          5 | -3 OK   | -2 OK*  | -1 OK
  6 | +4 OK   | +4 OK   | +4 OK          6 | -4 OK   | -4 OK*  | -4 OK*
  7 | +2 OK   | +3 OK   | +4 OK          7 | -3 OK   | -1 OK   | -2 OK
  8 | +2 OK   | +3 OK   | +4 OK          8 | -3 OK   | -4 OK   | -1 OK
  9 | +3 OK   | +3 OK   | +3 OK          9 | -4 OK*  | -4 NIE  | -4 OK
 10 | +1 OK   | +2 OK   | +2 OK         10 | -2 OK   | -3 OK   | -3 OK
```

Fragment przebiegu – konsument czeka, aż producent dołoży brakujące elementy:

```
K1 it 3: chce -4  stan  3        czeka
P2 it 2: chce +1  stan  3 ->  4  OK
K1 it 3: chce -4  stan  4 ->  0  OK
```

Konsumenci czasem czekają, ale prawie zawsze dostają całą porcję (`OK*`). Jedyne `NIE` (K2, przebieg 9) pojawia się, gdy producenci już skończyli, a w buforze zostały 3 elementy zamiast 4.

### Wariant 2 – nierównowaga (1 producent, 3 konsumentów)

```
PRODUCENCI       KONSUMENCI
 it |   P1        it |   K1    |   K2    |   K3
----+---------   ----+---------+---------+---------
  1 | +1 OK        1 | -3 OK*  | -1 OK   | -3 OK*
  2 | +1 OK        2 | -3 OK*  | -1 OK   | -3 OK*
  3 | +3 OK        3 | -2 OK*  | -4 OK*  | -2 OK*
  4 | +3 OK        4 | -4 NIE  | -2 OK*  | -4 NIE
  5 | +4 OK        5 | -2 OK   | -1 OK*  | -4 NIE
  6 | +4 OK        6 | -4 NIE  | -4 NIE  | -4 NIE
  7 | +3 OK        7 | -1 NIE  | -2 NIE  | -3 NIE
  8 | +3 OK        8 | -4 NIE  | -1 NIE  | -2 NIE
  9 | +3 OK        9 | -4 NIE  | -4 NIE  | -4 NIE
 10 | +2 OK       10 | -3 NIE  | -3 NIE  | -4 NIE
```

Producent nigdy nie czeka, konsumenci prawie zawsze. Wyprodukowano 27 elementów i wyjęto dokładnie 27 (10 + 9 + 8). Po zakończeniu pracy producenta bufor jest pusty i dalsze próby kończą się `NIE`.

### Wariant 3 – system sam się blokuje

```
PRODUCENCI                              KONSUMENCI
 it |   P1    |   P2    |   P3          it |   K1    |   K2    |   K3
----+---------+---------+---------     ----+---------+---------+---------
  1 | +4 OK   | +4 OK*  | +4 NIE         1 | -3 OK   | -3 OK*  | -3 NIE
  2 | +4 NIE  | +4 NIE  | +4 NIE         2 | -3 NIE  | -3 NIE  | -3 NIE
  3 | +4 NIE  | +4 NIE  | +4 NIE         3 | -3 NIE  | -3 NIE  | -3 NIE
 ...    (przebiegi 4–10 identyczne: same NIE)
```

Początek przebiegu:

```
P1 it 1: chce +4  stan  0 ->  4  OK
K1 it 1: chce -3  stan  4 ->  1  OK
P2 it 1: chce +4  stan  1 ->  5  OK
K2 it 1: chce -3  stan  5 ->  2  OK
K1 it 2: chce -3  stan  2        czeka
K2 it 2: chce -3  stan  2        czeka
P2 it 2: chce +4  stan  2        czeka
P1 it 2: chce +4  stan  2        czeka
```

Kolejność stanów jest wymuszona niezależnie od kolejności wątków: 0 → 4 → 1 → 5 → 2. W stanie 2 producent potrzebuje `stan ≤ 1`, a konsument `stan ≥ 3`, więc wszyscy czekają na siebie nawzajem. Bez timeoutu program wisiałby w nieskończoność.

## Czy system może się zablokować?

Tak.

1. **Przez parametry (wariant 3)** – porcje niedopasowane do pojemności prowadzą do stanu, z którego nikt nie może wyjść.
2. **Przez brak drugiej strony (wariant 2)** – po zakończeniu pracy producenta konsumenci czekają bez końca.
3. **Przez częściowe pobieranie** – gdyby konsument brał elementy po jednym i je trzymał, dwóch konsumentów mogłoby podzielić je tak, że żaden nie ma kompletu (zakleszczenie). Sprawdzanie całej porcji w sekcji krytycznej to wyklucza.

## Wnioski

1. Jeden semafor binarny wystarcza do wzajemnego wykluczania – stan nigdy nie wyszedł poza 0..M, a liczba wyprodukowanych i skonsumowanych elementów się zgadza.
2. „Wszystko albo nic” jest proste do zrealizowania przez sprawdzenie warunku w sekcji krytycznej; semaforem zliczającym (±1) nie da się atomowo pobrać k elementów.
3. Poprawna synchronizacja nie gwarantuje braku zablokowania – wariant 3 blokuje się zawsze.
