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

<img src="wynik_1.png" class="wynik">

Fragment logu – bufor pełny, producenci czekają, aż konsument zrobi miejsce:

```
Wariant 1 (rownowaga): P=3 K=3 M=10 porcja P=1..4 K=1..4 ziarno=1796134260
...
P3 it 3: chce +4  stan  6 -> 10  OK
P2 it 3: chce +1  stan 10        czeka
P3 it 4: chce +3  stan 10        czeka
K1 it 3: chce -2  stan 10 ->  8  OK
P2 it 3: chce +1  stan  8 ->  9  OK
K3 it 2: chce -4  stan  9 ->  5  OK
P3 it 4: chce +3  stan  5 ->  8  OK
...
K2 it10: chce -3  stan  4 ->  1  OK
K1 it10: chce -2  stan  1        czeka
K1 it10: chce -2  stan  1        NIE (rezygnuje)
```

Producenci czekają tylko wtedy, gdy bufor jest prawie pełny, a konsumenci, gdy jest prawie pusty (`OK*`). Jedyne `NIE` (K1, przebieg 10) pojawia się, gdy producenci już skończyli, a w buforze został 1 element zamiast 2. Bilans się zgadza: wyprodukowano 77, wyjęto 76, w buforze został 1.

### Wariant 2 – nierównowaga (1 producent, 3 konsumentów)

<img src="wynik_2.png" class="wynik">

Fragment logu – trzech konsumentów czeka na jednego producenta, a po jego ostatnim przebiegu zostają już tylko rezygnacje:

```
Wariant 2 (nierownowaga): P=1 K=3 M=10 porcja P=1..4 K=1..4 ziarno=1796134291
...
K1 it 4: chce -3  stan  0        czeka
K2 it 3: chce -4  stan  0        czeka
K3 it 4: chce -3  stan  0        czeka
P1 it 8: chce +4  stan  0 ->  4  OK
K2 it 3: chce -4  stan  4 ->  0  OK
P1 it 9: chce +3  stan  0 ->  3  OK
K1 it 4: chce -3  stan  3 ->  0  OK
K2 it 4: chce -1  stan  0        czeka
P1 it10: chce +3  stan  0 ->  3  OK
K3 it 4: chce -3  stan  3 ->  0  OK
K3 it 5: chce -3  stan  0        czeka
K1 it 5: chce -2  stan  0        czeka
K2 it 4: chce -1  stan  0        NIE (rezygnuje)
```

Producent nigdy nie czeka, konsumenci prawie zawsze. Wyprodukowano 31 elementów i wyjęto dokładnie 31 (10 + 10 + 11). Po zakończeniu pracy producenta bufor jest pusty i dalsze próby kończą się `NIE`.

### Wariant 3 – system sam się blokuje

<img src="wynik_3.png" class="wynik">

Początek logu – po czterech operacjach stan 2 i wszyscy czekają:

```
Wariant 3 (blokada): P=3 K=3 M=5 porcja P=4..4 K=3..3 ziarno=1796134316
P1 it 1: chce +4  stan  0 ->  4  OK
P2 it 1: chce +4  stan  4        czeka
P3 it 1: chce +4  stan  4        czeka
K1 it 1: chce -3  stan  4 ->  1  OK
K2 it 1: chce -3  stan  1        czeka
K3 it 1: chce -3  stan  1        czeka
P2 it 1: chce +4  stan  1 ->  5  OK
K2 it 1: chce -3  stan  5 ->  2  OK
P2 it 2: chce +4  stan  2        czeka
K1 it 2: chce -3  stan  2        czeka
P1 it 2: chce +4  stan  2        czeka
K2 it 2: chce -3  stan  2        czeka
P3 it 1: chce +4  stan  2        NIE (rezygnuje)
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
