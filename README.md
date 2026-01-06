---
header-includes:
    - \usepackage{graphicx}
    - \usepackage{placeins}
    - \usepackage{tikz}
    - \usetikzlibrary{positioning,arrows.meta}
---

**Autor:** Łukasz Zaręba  
**Numer indeksu:** 151946  
**Przedmiot:** Systemy Operacyjne  
**Temat:** Temat 1 - Rejs 

## 1. Założenia projektowe

### 1.1. Opis problemu

Przy nabrzeżu stoi statek o pojemności N pasażerów. Statek z lądem jest połączony mostkiem o pojemności K (K<N). 
Na statek próbują dostać się pasażerowie, z tym, że na statek nie może ich wejść więcej niż N, a wchodząc na statek na mostku nie może być ich równocześnie więcej niż K.
Statek co określoną ilość czasu T1 (np.: jedną godzinę) wypływa w rejs. W momencie odpływania kapitan statku musi dopilnować aby na mostku nie było żadnego wchodzącego pasażera.
Jednocześnie musi dopilnować by liczba pasażerów na statku nie przekroczyła N. Dodatkowo statek może odpłynąć przed czasem T1 w momencie otrzymania polecenia (sygnał1) od kapitana portu.
Rejs trwa określoną ilość czasu równą T2. Po dotarciu do portu pasażerowie opuszczają statek. Po opuszczeniu statku przez ostatniego pasażera, kolejni pasażerowie próbują dostać się na pokład (mostek jest na tyle wąski, że w danym momencie ruch może odbywać się tylko w jedną stronę).
Statek może wykonać maksymalnie R rejsów w danym dniu lub przerwać ich wykonywanie po otrzymaniu polecenia (sygnał2) od kapitana portu (jeżeli to polecenie nastąpi podczas załadunku, statek nie wypływa w rejs, a pasażerowie opuszczają statek. Jeżeli polecenie dotrze do kapitana w trakcie rejsu statek kończy bieżący rejs normalnie).
Napisz odpowiednio procedury Pasażer, KapitanStatku, KapitanPortu.

Program symuluje system transportu pasażerskiego statkiem, gdzie:

- Statek o pojemności **N** pasażerów stoi przy nabrzeżu
- Mostek łączący statek z lądem ma pojemność **K** osób (K < N)
- Ruch na mostku jest **jednokierunkowy** - pasażerowie albo wchodzą, albo schodzą
- Statek co czas **T1** wypływa w rejs trwający **T2**
- Kapitan portu może wysyłać sygnały sterujące - wypłynięcie statku z portu (**sygnał1**)
lub sygnał zakończenie rejsów (**sygnał2**)
- Statek wykonuje maksymalnie **R** rejsów

### 1.2. Wymagania funkcjonalne

1. **Kontrola pojemności statku** - nigdy więcej niż N pasażerów na statku
2. **Kontrola pojemności mostka** - nigdy więcej niż K osób na mostku
3. **Jednokierunkowy ruch** - na mostku ruch tylko w jedną stronę w danym momencie
4. **Bezpieczne odpłynięcie** - kapitan czeka aż mostek będzie pusty
5. **Obsługa sygnałów**:
   - Sygnał 1: wcześniejsze odpłynięcie
   - Sygnał 2: zakończenie rejsów
6. **Walidacja danych wejściowych**

### 1.3. Przyjęte rozwiązania

| Problem | Rozwiązanie |
|---------|-------------|
| Wielowątkowość | POSIX Threads (pthread) |
| Wzajemne wykluczanie | pthread_mutex_t |
| Sygnalizacja zdarzeń | pthread_cond_t (zmienne warunkowe) |
| Kontrola pojemności | Semafory POSIX (sem_t) |
| Obsługa błędów | Własne funkcje z perror()/errno |
| Komunikacja | Pamięć współdzielona (struktura StanWspoldzielony) |

## 2. Opis architektury

### 2.1. Struktura wątków

```{=latex}
\begin{figure}[!ht]
\centering
\resizebox{\textwidth}{!}{%
\begin{tikzpicture}[
    box/.style={draw, rounded corners, align=left, font=\small, text width=5.0cm, inner sep=7pt},
    arrow/.style={-Latex, thick},
    node distance=9mm and 9mm
]

\node[box] (main) {\textbf{WĄTEK GŁÓWNY}\\
-- Przetwarzanie argumentów\\
-- Inicjalizacja stanu współdzielonego\\
-- Tworzenie wątków:\\
\ \ \ - kapitan portu\\
\ \ \ - kapitan statku\\
\ \ \ - pasażerów\\
-- Oczekiwanie na zakończenie\\
-- Zwalnianie zasobów};

\node[box, below left=of main] (ship) {\textbf{KAPITAN STATKU}\\
-- Steruje cyklem rejsów (R)\\
-- Załadunek / rozładunek\\
-- Obsługa SYGNAŁ1 i SYGNAŁ2};

\node[box, below=of main] (port) {\textbf{KAPITAN PORTU}\\
-- UI: stdin (poll/read)\\
-- Wysyła SYGNAŁ1 / SYGNAŁ2\\
-- Wyświetla stan (s)};

\node[box, below right=of main] (pass) {\textbf{PASAŻER (wiele)}\\
-- Wchodzenie (mostek)\\
-- Rejs\\
-- Schodzenie (mostek)\\
-- Powtarzanie cyklu};

\draw[arrow] (main.south) -- (ship.north);
\draw[arrow] (main.south) -- (port.north);
\draw[arrow] (main.south) -- (pass.north);

\end{tikzpicture}%
}

\end{figure}
\FloatBarrier
```
\clearpage
### 2.2. Diagram stanów statku

![Diagram stanów statku](images/diagram_stanu.png){width=65%}

```{=latex}
\FloatBarrier
```

\clearpage
## 3 Kompilacja i uruchomienie programu

### 3.1 Podstawowa kompilacja

```bash
make all
```

### 3.2 Uruchomienie programu z własnymi parametrami
Po skompilowaniu program uruchamia się poleceniem `./ship_simulation` wraz
z podaniem przykładowych parametrów:

```bash
./ship_simulation -n 10 -k 3 -t1 15 -t2 10 -r 5 -p 20
```
### Parametry programu

| Parametr | Opis | Domyślna wartość | Zakres |
|----------|------|------------------|--------|
| `-n N` | Pojemność statku | 10 | 2 - 1000 |
| `-k K` | Pojemność mostka | 3 | 1 - (N-1) |
| `-t1 T1` | Czas załadunku [s] | 10 | 1 - 3600 |
| `-t2 T2` | Czas rejsu [s] | 5 | 1 - 3600 |
| `-r R` | Maksymalna liczba rejsów | 3 | 1 - 100 |
| `-p P` | Liczba pasażerów (wątków) | 15 | 1 - 500 |
| `-h` | Wyświetl pomoc | - | - |


### 3.3 Uruchomienie z parametrami domyślnymi

Program można również uruchomić bez podawania żadnych parametrów:
```bash
./ship_simulation
```
W przypadku nie wskazania parametrów, program użyje wartości domyślnych, które zostały określone
w pliku config.h tj.:

```
#define DOMYSLNA_POJEMNOSC_STATKU       10
#define DOMYSLNA_POJEMNOSC_MOSTKA       3
#define DOMYSLNY_CZAS_ZALADUNKU         10
#define DOMYSLNY_CZAS_REJSU             5
#define DOMYSLNA_MAKS_REJSOW            3
#define DOMYSLNA_LICZBA_PASAZEROW       15 
#define CZAS_PRZEJSCIA_MOSTKA_US        500000  // 0.5 sekundy 
```


### 3.4 Uruchomienie poleceniem make

Program można uruchomic poleceniem `make run` oraz `make run-quick`
```bash
make run        # Kompilacja i uruchomienie z domyślnymi parametrami
make run-quick  # Kompilacja i uruchomienie szybkiej symulacji 
                # - parametry określone w pliku Makefile
```
W przypadu uruchomienia programu poleceniem `make help` wyswietlana jest pomoc. 
Natomiast polecenie `make info` wyświetla informacje o programie.


### 3.5 Uruchomienie testów

```bash
make run-tests       # uruchom testy zdefiniowane w pliku test_suite.c
make run-tests-tsan  # uruchom testy z ThreadSanitizer
```

### Czyszczenie

```bash
make clean      # Usuwa pliki obiektowe (.o)
make distclean  # Usuwa pliki obiektowe + programy (ship_simulation, test_suite)
```

### 3.6 Interaktywne sterowanie

W trakcie symulacji użytkownik może wydawać polecenia jako kapitan portu:

- Wciśnięcie `1` - wysyła sygnał wcześniejszego odpłynięcia
- Wciśnięcie `2` - wysyła sygnał zakończenia rejsów
- Wciśnięcie `s` - wyświetla aktualny stan (ile osób na statku, na mostku, itp.)
- Wciśnięcie `h` - wyświetla pomoc
- Wciśnięcie `q` lub `Ctrl+C` - kończy symulację

**Sygnał1 (wcześniejsze odpłynięcie)**:  
- Statek odpływa natychmiast (nie czeka na upływ czasu T1)  
- Działa tylko podczas fazy załadunku  
- Mostek musi być pusty przed odpłynięciem  

**Sygnał2 (zakończenie rejsów)**:  
- Jeśli statek jest w porcie: pasażerowie schodzą, statek nie wypływa  
- Jeśli statek jest w rejsie: kończy aktualny rejs normalnie, potem kończy działanie  

\clearpage
## 3.7 Przykładowy ekran działania programu

```
./ship_simulation -n 5 -k 2 -t1 1 -t2 2 -r 1 -p 6

========================================================
║        REJS: SYMULACJA STATKU PASAŻERSKIEGO          ║
========================================================

[00:28:30] [INFO] Weryfikacja parametrów symulacji...
[00:28:30] [INFO] Weryfikacja zakończona pomyślnie
[00:28:30] [INFO] Stan współdzielony zainicjalizowany pomyślnie
[00:28:30] [INFO]   Pojemność statku (N): 5
[00:28:30] [INFO]   Pojemność mostka (K): 2
[00:28:30] [INFO]   Czas załadunku (T1): 1 s
[00:28:30] [INFO]   Czas rejsu (T2): 2 s
[00:28:30] [INFO]   Maksymalna liczba rejsów (R): 1
[00:28:30] [INFO]   Liczba pasażerów: 6
[00:28:30] [INFO] Utworzono wątek kapitana statku
[00:28:30] [INFO] KAPITAN STATKU: Rozpoczynam służbę
[00:28:30] [INFO] KAPITAN STATKU: Zaplanowano 1 rejsów
[00:28:30] [INFO] KAPITAN PORTU: Rozpoczynam służbę

============================================================
║              PANEL KONTROLNY KAPITANA PORTU              ║
============================================================
|  Dostępne komendy:                                       |

|  [1] - SYGNAŁ1: Wcześniejszy odpływ statku               |
|        (statek wypływa przed upływem czasu T1)           |
|                                                          |
|  [2] - SYGNAŁ2: Zakończenie rejsów                       |
|        (podczas załadunku: ewakuacja, podczas rejsu:     |
|         zakończenie po powrocie)                         |
|                                                          |
|  [s] - Wyświetl aktualny stan systemu                    |
|  [h] - Wyświetl pomoc                                    |
|  [q] - Zakończ symulację (równoważne z SYGNAŁ2)          |
============================================================

Wprowadź komendę: [00:28:30] [INFO] Utworzono wątek kapitana portu

[00:28:30] [INFO] ========================================
[00:28:30] [INFO] KAPITAN: Rejs 1/1 - ROZPOCZYNAM ZAŁADUNEK
[00:28:30] [INFO] KAPITAN: Czas załadunku: 1 sekund
[00:28:30] [INFO] ========================================
[00:28:30] [INFO] Pasażer 1: rozpoczynam działanie
[00:28:30] [INFO] Pasażer 1: wchodzę na mostek (mostek: 1/2)
[00:28:30] [INFO] Pasażer 2: rozpoczynam działanie
[00:28:30] [INFO] Pasażer 2: wchodzę na mostek (mostek: 2/2)
[00:28:30] [INFO] Pasażer 3: rozpoczynam działanie
[00:28:30] [INFO] Pasażer 4: rozpoczynam działanie
[00:28:30] [INFO] Pasażer 5: rozpoczynam działanie
[00:28:30] [INFO] Utworzono 6 wątków pasażerów
[00:28:30] [INFO] Symulacja rozpoczęta. Wciśnij 'h' aby wyświetlić pomoc.
[00:28:30] [INFO] Oczekiwanie na zakończenie wątków...
[00:28:30] [INFO] Pasażer 6: rozpoczynam działanie
[00:28:31] [INFO] Pasażer 2: wszedłem na statek (statek: 1/5, mostek: 1/2)
[00:28:31] [INFO] Pasażer 3: wchodzę na mostek (mostek: 2/2)
[00:28:31] [INFO] Pasażer 1: wszedłem na statek (statek: 2/5, mostek: 1/2)
[00:28:31] [INFO] Pasażer 4: wchodzę na mostek (mostek: 2/2)

[00:28:31] [INFO] KAPITAN PORTU: >>> SYGNAŁ1 WYSŁANY - Wcześniejszy odpływ! <<<

[00:28:31] [INFO] Wprowadź komendę: KAPITAN: Otrzymano SYGNAŁ1 - wcześniejszy odpływ!
[00:28:31] [INFO] KAPITAN: Zamykam mostek, czekam aż będzie pusty...
[00:28:31] [INFO] Pasażer 3: wszedłem na statek (statek: 3/5, mostek: 1/2)
[00:28:31] [INFO] Pasażer 4: wszedłem na statek (statek: 4/5, mostek: 0/2)
[00:28:31] [INFO] KAPITAN: Mostek pusty, gotowy do odpłynięcia
[00:28:31] [INFO] ========================================
[00:28:31] [INFO] KAPITAN: Rejs 1 - STATEK WYPŁYWA!
[00:28:31] [INFO] KAPITAN: Pasażerów na pokładzie: 4
[00:28:31] [INFO] KAPITAN: Czas rejsu: 2 sekund
[00:28:31] [INFO] ========================================
[00:28:33] [INFO] KAPITAN: Statek wraca do portu...
[00:28:33] [INFO] =============================================
[00:28:33] [INFO] KAPITAN: STATEK W PORCIE - ROZPOCZYNAM ROZŁADUNEK
[00:28:33] [INFO] KAPITAN: Pasażerów do wyładowania: 4
[00:28:33] [INFO] =============================================
[00:28:33] [INFO] Pasażer 3: schodzę ze statku na mostek (statek: 3/5, mostek: 1/2)
[00:28:33] [INFO] Pasażer 4: schodzę ze statku na mostek (statek: 2/5, mostek: 2/2)
[00:28:34] [INFO] Pasażer 3: opuściłem mostek (mostek: 1/2)
[00:28:34] [INFO] Pasażer 3: zakończyłem rejs, szukam kolejnego...
[00:28:34] [INFO] Pasażer 1: schodzę ze statku na mostek (statek: 1/5, mostek: 2/2)
[00:28:34] [INFO] Pasażer 4: opuściłem mostek (mostek: 1/2)
[00:28:34] [INFO] Pasażer 4: zakończyłem rejs, szukam kolejnego...
[00:28:34] [INFO] Pasażer 2: schodzę ze statku na mostek (statek: 0/5, mostek: 2/2)
[00:28:34] [INFO] Pasażer 1: opuściłem mostek (mostek: 1/2)
[00:28:34] [INFO] Pasażer 1: zakończyłem rejs, szukam kolejnego...
[00:28:34] [INFO] Pasażer 2: opuściłem mostek (mostek: 0/2)
[00:28:34] [INFO] Pasażer 2: ostatni pasażer opuścił statek!
[00:28:34] [INFO] Pasażer 2: zakończyłem rejs, szukam kolejnego...
[00:28:34] [INFO] KAPITAN: Wszyscy pasażerowie opuścili statek
[00:28:34] [INFO] KAPITAN: Przerwa przed kolejnym rejsem...
[00:28:35] [INFO] =============================================
[00:28:35] [INFO] KAPITAN: KONIEC DZIAŁALNOŚCI
[00:28:35] [INFO] KAPITAN: Powód: Wykonano wszystkie zaplanowane rejsy
[00:28:35] [INFO] KAPITAN: Wykonano rejsów: 1
[00:28:35] [INFO] =============================================
[00:28:35] [INFO] Pasażer 1: kończę działanie
[00:28:35] [INFO] Pasażer 2: kończę działanie
[00:28:35] [INFO] Pasażer 3: kończę działanie
[00:28:35] [INFO] Wątek kapitana statku zakończony
[00:28:35] [INFO] Pasażer 5: kończę działanie
[00:28:35] [INFO] Pasażer 4: kończę działanie
[00:28:35] [INFO] Pasażer 6: kończę działanie
[00:28:35] [INFO] KAPITAN PORTU: Kończę służbę
[00:28:35] [INFO] Wątek kapitana portu zakończony
[00:28:35] [INFO] Wszystkie wątki pasażerów zakończone
[00:28:35] [INFO] Zwalnianie zasobów...
[00:28:35] [INFO] Zwalnianie zasobów stanu współdzielonego...
[00:28:35] [INFO] Zasoby zwolnione pomyślnie
[00:28:35] [INFO] Wszystkie zasoby zwolnione

============================================================
║           SYMULACJA ZAKOŃCZONA POMYŚLNIE                 ║
============================================================
```
\clearpage
## 4. Opis modułów

Program podzielony jest na następujące moduły:

| Moduł | Funkcjonalność |
|-------|------------------|
| `main` | Inicjalizacja programu, przetwarzanie argumentów, tworzenie wątków |
| `config.h` | Parametry domyślne, limity, typy wyliczeniowe (stany, kody błędów) |
| `shared_state` | Struktura współdzielona, mutexy, semafory, zmienne warunkowe |
| `passenger` | Logika pasażera: wchodzenie na mostek, oczekiwanie, schodzenie |
| `ship_captain` | Zarządzanie rejsami, kontrola załadunku/rozładunku |
| `port_captain` | Interfejs użytkownika, wysyłanie sygnałów sterujących |
| `error_handler` | Walidacja danych, obsługa błędów (perror/errno), logi |
| `makefile` | Reguły kompilacji, uruchamiania, testów |

**Moduł główny (main.c)**  

Zarządza całym programem. Odpowiada za:  
- Odczytanie parametrów od użytkownika  
- Sprawdzenie czy parametry są poprawne  
- Utworzenie wszystkich wątków (pasażerów, kapitanów)  
- Czekanie aż symulacja się zakończy  
- Posprzątanie po zakończeniu (zwolnienie pamięci, zamknięcie zasobów)  

**Moduł stanu współdzielonego (shared_state.c)**  

Przechowuje wszystkie informacje, które muszą być dostępne dla wielu wątków jednocześnie:  
- Ile osób jest aktualnie na statku i na mostku  
- W jakim stanie jest statek (załadunek, rejs, rozładunek)  
- Czy kapitan portu wydał jakieś polecenia  
- Mechanizmy synchronizacji (mutex, zmienne warunkowe, semafory)  

**StanWspoldzielony - struktura**

Struktura `StanWspoldzielony` jest centralnym elementem programu - stanowi pamięć współdzieloną między wszystkimi wątkami. Przechowuje parametry symulacji, liczniki stanu (ile osób na statku/mostku), flagi sygnałów oraz wszystkie mechanizmy synchronizacji (mutex, zmienne warunkowe, semafory). Każdy wątek ma wskaźnik do tej struktury i modyfikuje ją w sposób zsynchronizowany.

\clearpage
```c
typedef struct {
    // Parametry konfiguracyjne
    int pojemnosc_statku;       // N
    int pojemnosc_mostka;       // K
    int czas_zaladunku;         // T1
    int czas_rejsu;             // T2
    int maks_rejsow;            // R
    int liczba_pasazerow;       // P
    
    // Liczniki stanu
    int pasazerow_na_statku;
    int pasazerow_na_mostku;
    int pasazerow_czekajacych;
    int pasazerow_do_rozladunku;
    
    // Stan systemu
    KierunekMostka kierunek_mostka;
    StanStatku stan_statku;
    int aktualny_rejs;
    
    // Sygnały
    int sygnal_wczesniejszy_odplyw;  // Sygnał 1
    int sygnal_zatrzymaj_operacje;   // Sygnał 2
    
    // Flagi kontrolne
    int symulacja_dziala;
    volatile sig_atomic_t sigint_otrzymany;
    
    // Synchronizacja
    pthread_mutex_t mutex;
    pthread_cond_t war_*;            // 7 zmiennych warunkowych
    sem_t sem_pojemnosc_statku;      // Semafor N
    sem_t sem_pojemnosc_mostka;      // Semafor K
} StanWspoldzielony;
```  
\clearpage
**Moduł pasażera (passenger.c)**  
Opisuje zachowanie pojedynczego pasażera. Każdy pasażer wykonuje cyklicznie:  
1. Czeka na swoją kolej do wejścia na mostek.  
2. Przechodzi przez mostek na statek.   
3. Czeka na zakończenie rejsu.  
4. Schodzi ze statku przez mostek.  
5. Wraca na koniec kolejki i powtarza cykl.  

**Moduł kapitana statku (ship_captain.c)**  
Opisuje zachowanie kapitana. Kapitan statku:  
1. Otwiera mostek do wchodzenia (rozpoczyna załadunek).  
2. Czeka określony czas lub na sygnał od kapitana portu.  
3. Zamyka mostek i czeka aż będzie pusty.  
4. Wypływa w rejs.  
5. Po rejsie otwiera mostek do schodzenia.  
6. Czeka aż wszyscy pasażerowie zejdą.  
7. Powtarza cykl lub kończy dzień.  

**Moduł kapitana portu (port_captain.c)**  
Obsługuje interakcję z użytkownikiem. Nasłuchuje na wciśnięcia klawiszy i przekazuje odpowiednie sygnały do reszty systemu.


\clearpage
## 5. Tworzenie i obsługa wątków

### 5.1. Mechanizmy synchronizacji
Program używa trzech mechanizmów synchronizacji:

**Mutexy**  
Tylko jeden wątek może w danym momencie "trzymać" mutex. Np. gdy pasażer chce zmienić licznik osób na mostku, musi najpierw zablokować mutex, dokonać zmiany, i odblokować mutex innym wątkom. Dzięki temu nigdy dwóch pasażerów nie modyfikuje licznika jednocześnie.

```c
pthread_mutex_t mutex;  // Główny mutex chroniący stan współdzielony
```
**Zastosowanie**: Wątki pasażerów, kapitana statku, kapitana portu.


**Zmienne warunkowe (sygnały oczekiwania)**  
Pasażer który nie może wejść (bo mostek jest w trybie schodzenia) "zasypia" na zmiennej warunkowej. Gdy kapitan zmieni kierunek mostka, "budzi" wszystkich czekających.

```c
pthread_cond_t warunek;
pthread_cond_wait(&warunek, &mutex);
pthread_cond_signal(&warunek);
pthread_cond_broadcast(&warunek);
```
**Zastosowanie**: Ochrona stanu współdzielonego, sygnalizacja zdarzeń.


**Semafory (liczniki zasobów)**  
Semafor pojemności mostka zaczyna z wartością K (np. 3). Każdy pasażer wchodzący na mostek zmniejsza semafor o 1. Gdy semafor osiągnie 0, kolejni pasażerowie muszą czekać. Z kolei schodzący ze statku pasażer zwiększa semafor o 1, tym samym umożliwiając kolejnej osobie wejść (gdy nastąpi zmiana kierunku mostka).

| Semafor | Wartość początkowa | Przeznaczenie |
|---------|-------------------|---------------|
| `sem_pojemnosc_statku` | N | Ograniczenie liczby pasażerów na statku |
| `sem_pojemnosc_mostka` | K | Ograniczenie liczby osób na mostku |

**Zastosowanie**: Kontrola pojemności statku (N) i mostka (K).

### 5.2. Obsługa sygnałów
**Sygnały systemowe (signal.h)**  
Program obsługuje sygnał SIGINT (Ctrl+C) aby umożliwić bezpieczne zakończenie symulacji. Funkcja obsługi sygnału ustawia flagę, którą sprawdzają wątki kapitana portu i statku, aby zakończyć działanie.

```c
struct sigaction sa;
sa.sa_handler = obsluga_sigint;
sigaction(SIGINT, &sa, NULL);
```
**Zastosowanie**: Obsługa Ctrl+C, sygnały od kapitana portu.

### 5.3. Obsługa błędów
Moduł `error_handler` implementuje system obsługi błędów i logowania, wykorzystując mechanizmy POSIX (`perror()`, `errno`).

| Kod | Nazwa | Opis |
|-----|-------|------|
| 0 | `BLAD_BRAK` | Brak błędu |
| 1 | `BLAD_NIEPOPRAWNE_ARGS` | Nieprawidłowe argumenty wiersza poleceń |
| 2 | `BLAD_INIT_MUTEX` | Błąd inicjalizacji mutexa |
| 3 | `BLAD_INIT_WARUNEK` | Błąd inicjalizacji zmiennej warunkowej |
| 4 | `BLAD_INIT_SEMAFOR` | Błąd inicjalizacji semafora |
| 5 | `BLAD_TWORZENIE_WATKU` | Błąd tworzenia wątku pthread |
| 6 | `BLAD_ALOKACJA_PAMIECI` | Błąd alokacji pamięci (malloc) |
| 7 | `BLAD_WALIDACJA` | Błąd walidacji danych wejściowych |

```c
void zglos_blad(const char* funkcja, const char* komunikat) {
    fprintf(stderr, "[BŁĄD][%s] %s: ", funkcja, komunikat);
    perror("");
}
```

**Zastosowanie**: Walidacja parametrów, błędy systemowe.


\clearpage
## 6. Testy

### 6.1. Kategorie testów

Program zawiera 31 testów podzielonych na grupy:

| Grupa | Opis | Liczba testów |
|-------|------|---------------|
| A | Inicjalizacja, walidacja i błędy | 7 |
| B | Synchronizacja (mutex, semafory, zmienne warunkowe) | 3 |
| C | Pojemność i mostek | 4 |
| D | Sygnały (sygnał1, sygnał2) | 8 |
| E | Czasy i rejsy (T1, T2, R) | 4 |
| F | Współbieżność (warunki wyścigu) | 2 |
| G | Testy integracyjne | 3 |

### Przykładowe testy

- Test pojemności mostka (max K pasażerów)
- Test pojemności statku (max N pasażerów)
- Test jednokierunkowego ruchu na mostku
- Test wcześniejszego odpłynięcia (Sygnał 1)
- Test zakończenia rejsów (Sygnał 2)
- Test obsługi SIGINT (Ctrl+C)

### 6.2. Lista testów

#### Grupa A:  Inicjalizacja, walidacja i obsługa błędów
**A1. Tworzenie i niszczenie stanu współdzielonego**
> Weryfikuje poprawność tworzenia i niszczenia głównej struktury danych programu (StanWspoldzielony). Test tworzy nowy stan z określonymi parametrami (pojemność statku = 10, pojemność mostka = 3), sprawdza czy wszystkie pola zostały poprawnie zainicjalizowane, a następnie zwalnia pamięć. Upewnia się, że struktura jest gotowa do działania i że nie występują wycieki pamięci.

**Test A2: Walidacja parametrów symulacji**
> Sprawdza czy funkcja walidująca parametry wejściowe prawidłowo akceptuje poprawne wartości i odrzuca nieprawidłowe. Test weryfikuje przypadki graniczne: zbyt małą pojemność statku, mostek większy niż statek (K ≥ N), oraz zerową pojemność mostka. Dzięki temu użytkownik nie może uruchomić symulacji z niespójnymi parametrami.

**Test A3: Tworzenie argumentów pasażera**
> Testuje tworzenie i niszczenie struktury ArgumentyPasazera, która jest przekazywana do każdego wątku pasażera. Sprawdza czy identyfikator pasażera i wskaźnik do stanu współdzielonego są poprawnie zapisane. To krytyczne dla poprawnego działania wątków pasażerów.

**Test A4: Obsługa błędów alokacji pamięci**
> Weryfikuje zachowanie programu w przypadku problemów z pamięcią. Test sprawdza czy funkcje tworzące struktury poprawnie obsługują graniczne wartości parametrów (minimalna pojemność statku i mostka) oraz czy zwracają poprawne wyniki dla prawidłowych danych.

**Test A5: Obsługa błędów tworzenia wątków**
> Testuje funkcję argumenty_pasazera_utworz z nieprawidłowymi argumentami (ujemny ID, NULL jako stan). Sprawdza czy funkcja alokuje pamięć niezależnie od wartości parametrów (walidacja odbywa się w innych miejscach) i czy zwracane struktury można bezpiecznie zniszczyć.

**Test A6: Graniczne wartości parametrów**
> Kompleksowo testuje skrajne wartości wszystkich parametrów symulacji. Sprawdza minima (N=2, K=1, T1=1s, T2=1s, R=1, P=1) oraz większe wartości (N=100, K=50). Weryfikuje też walidację warunku K < N – test upewnia się, że K równe lub większe od N jest odrzucane.

**Test A7: Edge case K=1, N=2 (minimalny mostek)**
> Testuje skrajny scenariusz z najmniejszym możliwym mostkiem (1 osoba) i małym statkiem (2 osoby). Symuluje kolejkowanie pasażerów: wejście jednej osoby na mostek, jej przejście na statek, następnie wejście drugiej osoby. Sprawdza czy semafory i liczniki poprawnie działają przy minimalnych pojemnościach.


**GRUPA B: Synchronizacja (3 testy)**

**Test B1: Synchronizacja mutex**
> Weryfikuje działanie głównego mutexu chroniącego stan współdzielony. Test blokuje mutex, wykonuje operację zapisu (zmiana liczby pasażerów na statku), odczytuje wartość i odblokowuje mutex. Sprawdza czy mutex prawidłowo zapewnia wzajemne wykluczanie i czy operacje lock/unlock zwracają poprawne kody.

**Test B2: Semafory pojemności**
> Testuje działanie semaforów POSIX ograniczających pojemność mostka i statku. Dla mostka K=2 wykonuje dwie operacje sem_wait (zajęcie obu miejsc), sprawdza czy wartość semafora wynosi 0, a następnie wykonuje dwie operacje sem_post i weryfikuje przywrócenie wartości. To kluczowe dla kontroli przepływu pasażerów.

**Test B3: Zmienne warunkowe**
> Testuje mechanizm zmiennych warunkowych używanych do sygnalizacji zdarzeń między wątkami. Tworzy wątek pomocniczy, który czeka na zmiennej warunkowej war_mozna_wchodzic. Wątek główny po krótkim czasie wysyła sygnał (pthread_cond_signal), a test sprawdza czy wątek pomocniczy się obudził. Dodatkowo testuje pthread_cond_broadcast z trzema czekającymi wątkami.

#### GRUPA C: Pojemność i mostek (4 testy)

**Test C1: Ograniczenia pojemności mostka (K)**
> Sprawdza czy system respektuje maksymalną pojemność mostka. Ustawia stan załadunku z mostkiem wypełnionym do maksimum (3 z 3 osób) i weryfikuje czy próba dodania kolejnej osoby jest blokowana przez warunek logiczny. To zapobiega przekroczeniu fizycznej pojemności mostka.

**Test C2: Ograniczenia pojemności statku (N)**
> Analogicznie do poprzedniego, ale dla pojemności statku. Ustawia 5 pasażerów na statku o pojemności 5 i sprawdza czy warunek pasazerow_na_statku < pojemnosc_statku prawidłowo blokuje dodawanie kolejnych osób. To kluczowe dla bezpieczeństwa – statek nie może być przepełniony.

**Test C3: Kierunek mostka - jednokierunkowy**
> Weryfikuje zgodność ze specyfikacją: mostek jest wąski i ruch może odbywać się tylko w jedną stronę. Test przechodzi przez trzy stany: podczas załadunku kierunek = WCHODZENIE (nie można schodzić), podczas rozładunku kierunek = SCHODZENIE (nie można wchodzić), podczas rejsu mostek = NIEAKTYWNY. Sprawdza wzajemne wykluczanie kierunków.

**Test C4: Statek nie odpływa gdy ktoś na mostku**
> Implementuje krytyczne wymaganie bezpieczeństwa: statek może odpłynąć tylko gdy mostek jest całkowicie pusty. Test ustawia 2 osoby na mostku i weryfikuje, że warunek odpłynięcia nie jest spełniony. Po opróżnieniu mostka (pasazerow_na_mostku = 0) sprawdza, że teraz odpłynięcie jest dozwolone.


#### GRUPA D: Sygnały (8 testów)
**Test D1: Sygnał1 - wczesniejsze odpłynięcie statku**
> Testuje obsługę sygnału kapitana portu nakazującego wcześniejsze odpłynięcie (bez czekania na czas T1). Ustawia stan załadunku, wysyła sygnał poprzez ustawienie flagi sygnal_wczesniejszy_odplyw i sygnalizację zmiennej warunkowej. Sprawdza czy flaga została poprawnie ustawiona.

**Test D2: Sygnał1 - ignorowany podczas rejsu**
> Zgodnie ze specyfikacją, sygnał1 ma sens tylko podczas załadunku. Test ustawia statek w stanie W_REJSIE i symuluje próbę wysłania sygnału1 – weryfikuje, że w tym stanie sygnał jest ignorowany (flaga nie zostaje ustawiona). Po zmianie stanu na ZAŁADOWANIE, ten sam sygnał jest już akceptowany.

**Test D3: Sygnał1 - wielokrotny**
> Sprawdza czy wielokrotne wysłanie sygnału1 nie powoduje problemów. W pętli 10 iteracji próbuje ustawić sygnał1, ale implementacja sprawdza czy sygnał już nie jest aktywny. Po pierwszym ustawieniu kolejne próby są ignorowane. To zapobiega wielokrotnemu przetwarzaniu tego samego polecenia.

**Test D4: Sygnał2 - zakończenie operacji**
> Testuje sygnał kapitana portu nakazujący zakończenie wszystkich rejsów. Ustawia flagi sygnal_zatrzymaj_operacje i symulacja_dziala = 0, a następnie wysyła broadcast do wszystkich zmiennych warunkowych, aby obudzić czekające wątki. Sprawdza czy flagi zostały poprawnie ustawione.

**Test D5: Sygnał2 podczas rejsu**
> Weryfikuje zachowanie zgodne ze specyfikacją: gdy sygnał2 dotrze podczas rejsu, statek kończy bieżący rejs normalnie. Test ustawia statek W_REJSIE z pasażerami, wysyła sygnał2 i sprawdza, że statek nadal jest w rejsie (nie przerywa natychmiast). Dopiero po zakończeniu rejsu przechodzi do rozładunku.

**Test D6: Test sygnału 2 podczas załadunku (ewakuacja)**
> Testuje drugi scenariusz ze specyfikacji: gdy sygnał2 dotrze podczas załadunku, statek nie wypływa, a pasażerowie opuszczają pokład. Test ustawia załadunek z 3 pasażerami, wysyła sygnał2 i sprawdza czy statek przeszedł w tryb rozładunku (ewakuacji). Następnie symuluje opuszczenie statku przez pasażerów i zamknięcie.

**Test D7: Sygnał2 między rejsami**
> Testuje sygnał2 gdy statek jest przy nabrzeżu między rejsami (stan ZADOKOWANY). Po wykonaniu 2 z 3 rejsów wysyła sygnał2 i weryfikuje, że symulacja zostaje zatrzymana, a statek pozostaje przy nabrzeżu. Broadcast budzi wszystkie ewentualnie czekające wątki.

**Test D8: Sygnał2 - po R rejsach**
> Sprawdza zachowanie gdy sygnał2 zostanie wysłany po naturalnym zakończeniu symulacji (wykonaniu R rejsów). Test symuluje sytuację gdzie symulacja już się zakończyła (aktualny_rejs = 3, symulacja_dziala = 0) i próbuje wysłać sygnał2. Weryfikuje że nie dochodzi do duplikacji akcji ani błędów.


#### Grupa E: Czasy i rejsy (4 testy)

**Test E1: Odpłynięcie po czasie T1**
> Weryfikuje czy statek odpływa po upływie czasu załadunku T1. Test mierzy rzeczywisty czas oczekiwania (100ms) przy użyciu clock_gettime i sprawdza czy mieści się w tolerancji. Po upływie T1 weryfikuje, że warunek odpłynięcia jest spełniony (mostek pusty, są pasażerowie na statku).

**Test E2: Rejs trwa czas T2**
> Analogicznie testuje czas trwania rejsu T2. Ustawia statek w stanie W_REJSIE, symuluje rejs przez 150ms i mierzy rzeczywisty czas. Sprawdza czy czas mieści się w tolerancji ±20-50ms (uwzględnia niedokładności systemowe). To zapewnia przewidywalność czasową symulacji.

**Test E3: Maksymalna liczba rejsów R**
> Weryfikuje ograniczenie na maksymalną liczbę rejsów dziennie. Symuluje wykonanie R=3 rejsów poprzez inkrementację licznika, a następnie sprawdza czy warunek aktualny_rejs < maks_rejsow prawidłowo blokuje kolejne rejsy. To implementuje wymaganie specyfikacji o limicie rejsów.

**Test E4: Pusty statek nie wypływa**
> Statek nie powinien wypływać bez pasażerów. Test ustawia stan załadunku bez pasażerów i weryfikuje, że warunek odpłynięcia nie jest spełniony. Po dodaniu jednego pasażera sprawdza, że teraz odpłynięcie jest dozwolone. Jeżeli czas T1 upłynął, a statek jest pusty, to statek nie odpływa. Statek pozostaje przy nabrzeżu i czeka na pasażerów w kolejnym cyklu załadunku - licznik rejsów nie jest zwiększany z uwagi na to, że rejs się nie odbył.

#### Grupa F: Współbieżność (2 testy)
**Test F1: Warunki wyścigu między pasażerami**
> To intensywny test wykrywający data race. Uruchamia 10 równoległych wątków, każdy wykonuje 100 iteracji. Wątki symulują wchodzenie na mostek: używają sem_trywait do sprawdzenia miejsca, blokują mutex, modyfikują stan (liczba osób na mostku), sprawdzają asercje integralności danych i zwalniają zasoby. Test wykrywa naruszenia niezmienników przez wielowątkowy dostęp.

**Test F2: Intensywna współbieżność**
> Rozszerzona wersja poprzedniego testu: 20 wątków po 100 iteracji każdy. Po zakończeniu wszystkich wątków sprawdza integralność stanu (liczniki w dozwolonych zakresach) i sumuje statystyki operacji. Raportuje całkowitą liczbę wykonanych operacji. To test obciążeniowy mechanizmów synchronizacji.


#### Grupa G: Testy integracyjne

**Test G1: Pełny cykl statku**
> Symuluje kompletny cykl operacyjny statku: załadunek → rejs → rozładunek. Test przechodzi przez wszystkie stany ręcznie: ustawia ZAŁADOWANIE z kierunkiem WCHODZENIE, dodaje pasażerów, sprawdza warunki odpłynięcia, zmienia stan na W_REJSIE, następnie ROZŁADOWANIE z kierunkiem SCHODZENIE. Weryfikuje poprawność przejść między stanami.

**Test G2: Wątek kapitana statku**
> Testuje działanie wątku kapitana jako całości. Tworzy wątek kapitana (uproszczoną wersję testową), który wykonuje jeden pełny cykl: rozpoczyna załadunek, czeka 50ms, zamyka mostek, wypływa na 50ms rejs, wraca, rozładowuje przez 50ms, zamyka symulację. Test czeka na zakończenie wątku i weryfikuje stan końcowy (ZAMKNIĘTY, symulacja nieaktywna).

**Test G3: Integracja - podstawowy scenariusz z wątkami pasażerów**
> Najbardziej kompleksowy test integracyjny. Tworzy 5 prawdziwych wątków pasażerów używając funkcji pasazer(). Wątki działają przez 200ms w trybie załadunku. Następnie test kończy symulację ustawiając flagi i budząc wszystkie wątki broadcastem. Czeka na zakończenie wszystkich wątków (pthread_join) i sprawdza integralność końcowego stanu. To weryfikuje współpracę wszystkich komponentów.

### 6.3. Uruchomienie testów

Testy można uruchomić poprzez następujące polecenia:

Zwykłe uruchomienie testów:
```bash
make run-tests
```

Wersja z ThreadSanitizer:
```bash
make run-tests-tsan
```
Powyższe polecenia wykonują kompilację i uruchomienie testów zdefiniowanych w pliku `test_suite.c`.  

Alternatywnie testy można uruchomić ręcznie po skompilowaniu test_suite:  
Zwykłe uruchomienie testów:
```bash
make tests && ./test_suite
```
Wersja z ThreadSanitizer:

```bash
make tests-tsan
./test_suite
```

### 7 Github Repository  

Repozytorium projektu znajduje się pod adresem:  
https://github.com/Kopyrd/Projekt_Rejs.git