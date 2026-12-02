# Magazyn producent–konsument na semaforach – koncepcja

## Koncepcja

- **Magazyn** to plik `magazyn.txt` z jedną liczbą – liczbą sztuk towaru (0..k). Każda zmiana nadpisuje tę liczbę.
- n producentów produkuje partie o losowej wielkości z [a; b], m konsumentów zgłasza zapotrzebowanie na partie z [c; d]. Kolejna partia nie wcześniej niż po 1 s.
- **Tylko całe partie:** partia jest wstawiana/pobierana w całości albo wątek czeka.
- **Logi:** każdy producent i konsument ma własny plik (`producentN.log`, `konsumentN.log`). Po każdym zapisie `fflush` + `fsync`, żeby dane trafiły na dysk.
- **Sekcja krytyczna** (odczyt i zapis `magazyn.txt`) jest chroniona semaforem `mutex`.
- **Dziedziczenie sekcji krytycznej:** wątek, który nie może działać, zapisuje wielkość partii w `chce[ja]`, zwalnia `mutex` i śpi na swoim semaforze `prywatny[ja]`. Wątek wychodzący z sekcji krytycznej sprawdza, czy któryś czekający może teraz działać. Jeśli tak, budzi go i **nie zwalnia** `mutex` – obudzony od razu ma sekcję krytyczną i nikt nie może go uprzedzić. Jeśli nie, zwalnia `mutex`. Nie ma aktywnego czekania.
- System działa w sposób ciągły, do przerwania Ctrl+C. Opcjonalnie można podać liczbę przebiegów (do testów).

![Jeden przebieg wątku](flowchart.png)

## Uruchomienie i monitorowanie

```
./bufor n m a b c d k [przebiegi]

watch -n 1 cat magazyn.txt
tail -f producent1.log
tail -f konsument1.log
```

Po zakończeniu (lub po Ctrl+C) program wypisuje tabele pierwszych 10 przebiegów każdego wątku. Oznaczenia: `OK` – od razu, `OK*` – po czekaniu, `czeka` – nadal czeka.

## Warianty

| Wariant | Polecenie | n | m | [a; b] | [c; d] | k |
|---|---|---|---|---|---|---|
| 1 – równowaga | `./bufor 3 3 1 4 1 4 10 10` | 3 | 3 | [1; 4] | [1; 4] | 10 |
| 2 – nierównowaga | `./bufor 1 3 1 4 1 4 10 10` | 1 | 3 | [1; 4] | [1; 4] | 10 |
| 3 – blokada | `./bufor 3 3 4 4 3 3 5` | 3 | 3 | [4; 4] | [3; 3] | 5 |

## Wyniki

### Wariant 1 – równowaga

_(zrzut ekranu – do uzupełnienia)_

### Wariant 2 – nierównowaga (1 producent, 3 konsumentów)

_(zrzut ekranu – do uzupełnienia)_

Konsumenci prawie zawsze czekają. Po ostatniej partii producenta zostają uśpieni na zawsze, program trzeba przerwać Ctrl+C.

### Wariant 3 – system sam się blokuje

_(zrzut ekranu – do uzupełnienia)_

Kolejność stanów jest wymuszona niezależnie od kolejności wątków: 0 → 4 → 1 → 5 → 2. W stanie 2 producent potrzebuje `stan ≤ 1`, a konsument `stan ≥ 3`, więc wszystkie wątki śpią na swoich semaforach i nikt ich nie obudzi. `magazyn.txt` stoi na 2, logi kończą się wpisem „czeka”.

## Wnioski

1. Jeden semafor `mutex` zapewnia wzajemne wykluczanie przy dostępie do pliku magazynu.
2. Dziedziczenie sekcji krytycznej usuwa aktywne czekanie: czekający wątek śpi, a budzący przekazuje mu sekcję razem z gwarancją, że warunek jest spełniony.
3. Poprawna synchronizacja nie gwarantuje braku zablokowania – wariant 3 blokuje się zawsze.
