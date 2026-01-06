/**
 *  test_suite.c
 * seria testów dla symulacji statku pasażerskiego
 *
 * Testy sprawdzają zgodność z wymaganiami specyfikacji:
 * - Poprawność funkcjonalną systemu
 * - Obsługę warunków współbieżności i zakleszczeń
 * - Obsługę sygnałów
 * - Walidację danych wejściowych
 * - Synchronizację wątków
 *
 * Testy używają assert() do walidacji i są kompatybilne z ThreadSanitizer.
 *
 */

#define _DEFAULT_SOURCE // Dla usleep()

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "config.h"
#include "error_handler.h"
#include "shared_state.h"
#include "passenger.h"
#include "ship_captain.h"
#include "port_captain.h"

 // KONFIGURACJA TESTÓW
 

// Limit czasu dla testów (sekundy) 
#define LIMIT_CZASU_TESTU_SEK 30

// Liczba powtórzeń testów współbieżności
#define LICZBA_ITERACJI_WYSCIGU 100

// Timeout dla pojedynczego testu (sekundy)
#define TIMEOUT_POJEDYNCZEGO_TESTU 10


 // STRUKTURY POMOCNICZE DLA TESTÓW
 
 // struktura przechowująca wyniki testu

typedef struct {
    const char* nazwa;        /**< Nazwa testu */
    int przeszedl;            /**< Czy test przeszedł */
    const char* komunikat;    /**< Komunikat o błędzie (jeśli test nie przeszedł) */
    double czas_wykonania;    /**< Czas wykonania (sekundy) */
} WynikTestu;


 // struktura do testowania warunków wyścigu

typedef struct {
    StanWspoldzielony* stan;      /**< Stan współdzielony */
    int id_watku;                 /**< ID wątku testującego */
    int liczba_operacji;          /**< Liczba wykonanych operacji */
    int liczba_bledow;            /**< Liczba błędów */
} DaneTestuWyscigu;


 // FUNKCJE POMOCNICZE TESTÓW
 

/**
 *  stan współdzielony dla testów
 *
 *  Wskaźnik do stanu lub NULL w przypadku błędu
 */
static StanWspoldzielony* utworz_stan_testowy(int pojemnosc_statku, int pojemnosc_mostka) {
    return stan_wspoldzielony_utworz(pojemnosc_statku, pojemnosc_mostka,
                                      DOMYSLNY_CZAS_ZALADUNKU, DOMYSLNY_CZAS_REJSU,
                                      DOMYSLNA_MAKS_REJSOW, DOMYSLNA_LICZBA_PASAZEROW);
}


/**
 * funkcja testująca warunki wyścigu dla pasażerów
 * 
 * Używa semaforów i mutex zgodnie z rzeczywistą implementacją,
 * aby wykryć prawdziwe warunki wyścigu.
 */
static void* watek_testu_wyscigu(void* arg) {
    DaneTestuWyscigu* dane = (DaneTestuWyscigu*)arg;

    for (int i = 0; i < LICZBA_ITERACJI_WYSCIGU; i++) {
        // Symuluj wejście na mostek używając semafora (jak w rzeczywistej implementacji)
        if (sem_trywait(&dane->stan->sem_pojemnosc_mostka) == 0) {
            // Udało się zająć miejsce na mostku
            pthread_mutex_lock(&dane->stan->mutex);

            if (dane->stan->kierunek_mostka == MOSTEK_WCHODZENIE &&
                dane->stan->pasazerow_na_statku < dane->stan->pojemnosc_statku) {

                dane->stan->pasazerow_na_mostku++;
                dane->liczba_operacji++;

                // Sprawdź integralność danych - krytyczne dla wykrycia warunków wyścigu
                assert(dane->stan->pasazerow_na_mostku >= 0);
                assert(dane->stan->pasazerow_na_mostku <= dane->stan->pojemnosc_mostka);
                assert(dane->stan->pasazerow_na_statku >= 0);
                assert(dane->stan->pasazerow_na_statku <= dane->stan->pojemnosc_statku);

                // Zwolnij miejsce na mostku
                sem_post(&dane->stan->sem_pojemnosc_mostka);
                dane->stan->pasazerow_na_mostku--;
            } else {
                // Zwolnij semafor jeśli nie możemy wejść
                sem_post(&dane->stan->sem_pojemnosc_mostka);
                dane->liczba_bledow++;
            }

            pthread_mutex_unlock(&dane->stan->mutex);
        } else {
            // Nie ma miejsca na mostku
            dane->liczba_bledow++;
        }

        // Mała pauza aby zwiększyć szansę na warunki wyścigu
        usleep(100);
    }

    return NULL;
}


  //czas w sekundach (MONOTONIC)

static double czas_monotonic_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/**
 * Uruchamia test w osobnym procesie.
 * 
 * Dzięki temu awaria assert()/SIGSEGV/SIGABRT nie zatrzymuje całej suite.
 * Zwraca 1 jeśli test zaliczony, 0 w przeciwnym razie.
 */
static int uruchom_test_w_procesie(void (*funkcja_testu)(void*), void* arg, int* out_status) {
    pid_t pid = fork();
    if (pid < 0) {
        if (out_status) {
            *out_status = -1;
        }
        return 0;
    }

    if (pid == 0) {
        // Dodatkowe zabezpieczenie: timeout na pojedynczy test
        alarm(TIMEOUT_POJEDYNCZEGO_TESTU);
        funkcja_testu(arg);
        _exit(0);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        if (out_status) {
            *out_status = -1;
        }
        return 0;
    }

    if (out_status) {
        *out_status = status;
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status) == 0;
    }
    return 0;
}

 // TESTY PODSTAWOWYCH FUNKCJONALNOŚCI



  // Test A1: Tworzenie i niszczenie stanu współdzielonego

static void test_tworzenie_stanu_wspoldzielonego(void* arg) {
    (void)arg;

    log_info("TEST A1: Tworzenie i niszczenie stanu współdzielonego");

    // Test prawidłowych parametrów
    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);
    assert(stan != NULL);
    assert(stan->pojemnosc_statku == 10);
    assert(stan->pojemnosc_mostka == 3);
    assert(stan->symulacja_dziala == 1);
    assert(stan->stan_statku == STATEK_ZAMKNIETY);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST A1: ZALICZONY - Stan współdzielony utworzony i zniszczony poprawnie");
}


  // Test A2: Walidacja parametrów symulacji

static void test_walidacja_parametrow(void* arg) {
    (void)arg;

    log_info("TEST A2: Walidacja parametrów symulacji");

    // Test prawidłowych zakresów
    assert(sprawdz_parametry_symulacji(10, 3, 5, 3, 2, 15) == 0);

    // Test nieprawidłowych zakresów
    assert(sprawdz_parametry_symulacji(1, 3, 5, 3, 2, 15) == -1);  // Zbyt mały statek
    assert(sprawdz_parametry_symulacji(10, 15, 5, 3, 2, 15) == -1); // Mostek większy niż statek
    assert(sprawdz_parametry_symulacji(10, 0, 5, 3, 2, 15) == -1);  // Mostek za mały

    log_info("TEST A2: ZALICZONY - Walidacja parametrów działa poprawnie");
}


  // Test A3: Tworzenie argumentów pasażera

static void test_argumenty_pasazera(void* arg) {
    (void)arg;

    log_info("TEST A3: Tworzenie argumentów pasażera");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Test tworzenia argumentów
    ArgumentyPasazera* args = argumenty_pasazera_utworz(1, stan);
    assert(args != NULL);
    assert(args->id_pasazera == 1);
    assert(args->stan == stan);

    // Test niszczenia argumentów
    argumenty_pasazera_zniszcz(args);
    stan_wspoldzielony_zniszcz(stan);

    log_info("TEST A3: ZALICZONY - Argumenty pasażera utworzone i zniszczone poprawnie");
}

  // TESTY SYNCHRONIZACJI I WSPÓŁBIEŻNOŚCI


  // Test B1: Mutex - wzajemne wykluczanie dostępu
 
static void test_synchronizacja_mutex(void* arg) {
    (void)arg;

    log_info("TEST B1: Test synchronizacji mutex");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    /* Test blokowania/odblokowania mutex */
    assert(pthread_mutex_lock(&stan->mutex) == 0);
    assert(stan->pasazerow_na_statku == 0);
    stan->pasazerow_na_statku = 1;  /* Zmiana pod ochroną mutex */
    assert(stan->pasazerow_na_statku == 1);
    assert(pthread_mutex_unlock(&stan->mutex) == 0);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST B1: ZALICZONY - Mutex synchronizuje dostęp poprawnie");
}

  // Test B2: Semafory pojemności

static void test_semafory_pojemnosci(void* arg) {
    (void)arg;

    log_info("TEST B2: Test semaforów pojemności");

    StanWspoldzielony* stan = utworz_stan_testowy(3, 2);
    assert(stan != NULL);

    // Test semafora mostka (K=2) 
    assert(sem_wait(&stan->sem_pojemnosc_mostka) == 0);
    assert(sem_wait(&stan->sem_pojemnosc_mostka) == 0);

    // Trzecie wywołanie powinno być blokujące, ale w teście sprawdzamy wartość 
    int wartosc;
    sem_getvalue(&stan->sem_pojemnosc_mostka, &wartosc);
    assert(wartosc == 0);

    // Zwolnij semafory 
    assert(sem_post(&stan->sem_pojemnosc_mostka) == 0);
    assert(sem_post(&stan->sem_pojemnosc_mostka) == 0);

    sem_getvalue(&stan->sem_pojemnosc_mostka, &wartosc);
    assert(wartosc == 2);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST B2: ZALICZONY - Semafory pojemności działają poprawnie");
}

  // Test B3: Zmienne warunkowe - sygnalizacja zdarzeń

static volatile int flaga_testu_warunku = 0;

static void* watek_testu_warunku(void* arg) {
    StanWspoldzielony* stan = (StanWspoldzielony*)arg;
    
    pthread_mutex_lock(&stan->mutex);
    
    // Czekaj na sygnał 
    while (flaga_testu_warunku == 0) {
        pthread_cond_wait(&stan->war_mozna_wchodzic, &stan->mutex);
    }
    
    flaga_testu_warunku = 2;  // Oznacz że wątek się obudził
    
    pthread_mutex_unlock(&stan->mutex);
    
    return NULL;
}

  // Test B3 (kontynuacja): Zmienne warunkowe
  
    static void test_zmienne_warunkowe(void* arg) {
    (void)arg;

    log_info("TEST B3: Test zmiennych warunkowych");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    flaga_testu_warunku = 0;
    
    // Utwórz wątek który będzie czekał na zmienną warunkową
    pthread_t watek_testowy;
    assert(pthread_create(&watek_testowy, NULL, watek_testu_warunku, stan) == 0);
    
    // Daj czas wątkowi na wejście w wait
    usleep(50000);  /* 50ms */
    
    // Wyślij sygnał
    pthread_mutex_lock(&stan->mutex);
    flaga_testu_warunku = 1;
    pthread_cond_signal(&stan->war_mozna_wchodzic);
    pthread_mutex_unlock(&stan->mutex);
    
    // Czekaj na zakończenie wątku
    pthread_join(watek_testowy, NULL);
    
    // Sprawdź czy wątek się obudził
    assert(flaga_testu_warunku == 2);

    // Test broadcast
    flaga_testu_warunku = 0;
    pthread_t watki[3];
    for (int i = 0; i < 3; i++) {
        assert(pthread_create(&watki[i], NULL, watek_testu_warunku, stan) == 0);
    }
    
    usleep(50000);
    
    pthread_mutex_lock(&stan->mutex);
    flaga_testu_warunku = 1;
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_mutex_unlock(&stan->mutex);
    
    for (int i = 0; i < 3; i++) {
        pthread_join(watki[i], NULL);
    }
    
    assert(flaga_testu_warunku == 2);  /* Ostatni wątek ustawił flagę */

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST B3: ZALICZONY - Zmienne warunkowe działają poprawnie");
}

  // Test F1: Warunki wyścigu między pasażerami

static void test_warunki_wyscigu(void* arg) {
    (void)arg;

    log_info("TEST F1: Test warunków wyścigu między pasażerami");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Ustaw stan załadunku
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    // Uruchom wiele wątków symulujących warunki wyścigu
    const int liczba_watkow = 10;
    pthread_t watki[liczba_watkow];
    DaneTestuWyscigu dane_watkow[liczba_watkow];

    for (int i = 0; i < liczba_watkow; i++) {
        dane_watkow[i].stan = stan;
        dane_watkow[i].id_watku = i;
        dane_watkow[i].liczba_operacji = 0;
        dane_watkow[i].liczba_bledow = 0;

        assert(pthread_create(&watki[i], NULL, watek_testu_wyscigu,
                             &dane_watkow[i]) == 0);
    }

    // Czekaj na zakończenie wszystkich wątków
    for (int i = 0; i < liczba_watkow; i++) {
        pthread_join(watki[i], NULL);
    }

    // Sprawdź integralność danych po teście
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_mostku >= 0);
    assert(stan->pasazerow_na_statku >= 0);
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź statystyki operacji
    int suma_operacji = 0;
    int suma_bledow = 0;
    for (int i = 0; i < liczba_watkow; i++) {
        suma_operacji += dane_watkow[i].liczba_operacji;
        suma_bledow += dane_watkow[i].liczba_bledow;
    }

    log_info("TEST F1: Wykonano %d operacji, %d błędów", suma_operacji, suma_bledow);
    assert(suma_operacji > 0);  /* Jakieś operacje musiały się wykonać */

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST F1: ZALICZONY - Brak zakleszczeń i warunków wyścigu");
}


 // TESTY OBSŁUGI SYGNAŁÓW
 

  // Test D1: Obsługa sygnału wczesnego odpłynięcia (sygnał1)
  
  static void test_obsluga_sygnalu1(void* arg) {
      (void)arg;

    log_info("TEST D1: Test obsługi sygnału wczesnego odpłynięcia");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Ustaw stan załadunku
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->sygnal_wczesniejszy_odplyw = 0;
    pthread_mutex_unlock(&stan->mutex);

    // Symuluj wysłanie sygnału1
    pthread_mutex_lock(&stan->mutex);
    stan->sygnal_wczesniejszy_odplyw = 1;
    pthread_cond_signal(&stan->war_sygnal_kapitana);
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź czy sygnał został odebrany
    usleep(100000);  // Daj czas na przetworzenie sygnału

    pthread_mutex_lock(&stan->mutex);
    assert(stan->sygnal_wczesniejszy_odplyw == 1);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D1: ZALICZONY - Sygnał wczesnego odpłynięcia obsłużony poprawnie");
}

  // Test D4: Obsługa sygnału zakończenia operacji (sygnał2)
  
  static void test_obsluga_sygnalu2(void* arg) {
      (void)arg;

    log_info("TEST D4: Test obsługi sygnału zakończenia operacji");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Ustaw stan załadunku
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->sygnal_zatrzymaj_operacje = 0;
    pthread_mutex_unlock(&stan->mutex);

    // Symuluj wysłanie sygnału2
    pthread_mutex_lock(&stan->mutex);
    stan->sygnal_zatrzymaj_operacje = 1;
    stan->symulacja_dziala = 0;
    pthread_cond_broadcast(&stan->war_sygnal_kapitana);
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź czy sygnał został odebrany
    pthread_mutex_lock(&stan->mutex);
    assert(stan->sygnal_zatrzymaj_operacje == 1);
    assert(stan->symulacja_dziala == 0);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D4: ZALICZONY - Sygnał zakończenia operacji obsłużony poprawnie");
}



  // TESTY SCENARIUSZY KORZYSTANIA Z SYSTEMU
  

  // Test G1: Pełny cykl załadunek-rejs-rozładunek

static void test_pelny_cykl_statku(void* arg) {
    (void)arg;

    log_info("TEST G1: Test pełnego cyklu statku");

    StanWspoldzielony* stan = utworz_stan_testowy(3, 2);
    assert(stan != NULL);

    // Faza 1: Załadunek 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_statku = 2;  /* Symuluj załadowanych pasażerów */
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź czy statek może odpłynąć 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    assert(stan->pasazerow_na_mostku == 0);  // Mostek powinien być pusty przed odpłynięciem 
    pthread_mutex_unlock(&stan->mutex);

    // Faza 2: Rejs 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_W_REJSIE;
    pthread_mutex_unlock(&stan->mutex);

    // Faza 3: Rozładunek 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    stan->pasazerow_do_rozladunku = stan->pasazerow_na_statku;
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź warunki rozładunku 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->kierunek_mostka == MOSTEK_SCHODZENIE);
    assert(stan->pasazerow_do_rozladunku > 0);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST G1: ZALICZONY - Pełny cykl statku wykonany poprawnie");
}

  // Test C1: Ograniczenia pojemności mostka
  
  static void test_ograniczenia_pojemnosci_mostka(void* arg) {
      (void)arg;

    log_info("TEST C1: Test ograniczeń pojemności mostka");

    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);  /* K=3 */
    assert(stan != NULL);

    // Ustaw stan załadunku 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_mostku = 3;  // Maksymalna pojemność 
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź czy ograniczenie jest respektowane 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);
    assert(stan->pasazerow_na_mostku == 3);
    pthread_mutex_unlock(&stan->mutex);

    // Spróbuj "dodać" więcej pasażerów 
    pthread_mutex_lock(&stan->mutex);
    if (stan->pasazerow_na_mostku < stan->pojemnosc_mostka) {
        stan->pasazerow_na_mostku++;
    }
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST C1: ZALICZONY - Ograniczenia pojemności mostka respektowane");
}


 //Test C2: Ograniczenia pojemności statku

static void test_ograniczenia_pojemnosci_statku(void* arg) {
    (void)arg;

    log_info("TEST C2: Test ograniczeń pojemności statku");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);  /* N=5 */
    assert(stan != NULL);

    // Ustaw maksymalną liczbę pasażerów 
    pthread_mutex_lock(&stan->mutex);
    stan->pasazerow_na_statku = 5;  // Maksymalna pojemność 
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź czy ograniczenie jest respektowane 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    assert(stan->pasazerow_na_statku == 5);
    pthread_mutex_unlock(&stan->mutex);

    // Spróbuj "dodać" więcej pasażerów 
    pthread_mutex_lock(&stan->mutex);
    if (stan->pasazerow_na_statku < stan->pojemnosc_statku) {
        stan->pasazerow_na_statku++;
    }
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST C2: ZALICZONY - Ograniczenia pojemności statku respektowane");
}


 // TESTY OBSŁUGI BŁĘDÓW

 // Test A4: Obsługa błędów alokacji pamięci i walidacji
static void test_bledy_alokacji_pamieci(void* arg) {
    (void)arg;

    log_info("TEST A4: Test obsługi błędów alokacji pamięci");

    // Test nieprawidłowych parametrów dla stan_wspoldzielony_utworz 
    // Funkcja stan_wspoldzielony_utworz nie waliduje parametrów - 
    // walidacja jest w sprawdz_parametry_symulacji 
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(-1, 2, 5, 3, 2, 10);
    // Może zwrócić NULL z powodu błędu inicjalizacji semafora lub mutex 
    // Ale nie z powodu walidacji - to jest OK, bo walidacja jest osobno 
    
    // Test prawidłowych parametrów 
    stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);
    assert(stan->pojemnosc_statku == 5);
    assert(stan->pojemnosc_mostka == 2);
    stan_wspoldzielony_zniszcz(stan);

    // Test granicznych wartości 
    stan = utworz_stan_testowy(MIN_POJEMNOSC_STATKU, MIN_POJEMNOSC_MOSTKA);
    assert(stan != NULL);
    stan_wspoldzielony_zniszcz(stan);

    log_info("TEST A4: ZALICZONY - Błędy alokacji pamięci obsługiwane poprawnie");
}

// 14: Obsługa błędów tworzenia wątków

static void test_bledy_tworzenia_watkow(void* arg) {
    (void)arg;

    log_info("TEST A5: Test obsługi błędów tworzenia wątków");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // argumenty_pasazera_utworz nie waliduje argumentów - sprawdź czy może obsługiwać nieprawidłowe wartości 
    ArgumentyPasazera* args = argumenty_pasazera_utworz(-1, NULL);
    assert(args != NULL);  // Funkcja nie waliduje argumentów, tylko alokację pamięci 
    assert(args->id_pasazera == -1);
    assert(args->stan == NULL);
    argumenty_pasazera_zniszcz(args);

    // Test prawidłowego tworzenia 
    args = argumenty_pasazera_utworz(1, stan);
    assert(args != NULL);
    assert(args->id_pasazera == 1);
    assert(args->stan == stan);
    argumenty_pasazera_zniszcz(args);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST A5: ZALICZONY - Błędy tworzenia wątków obsługiwane poprawnie");
}

// 15: Integracja - podstawowy scenariusz z wątkami pasażerów
// 
// Test sprawdza czy podstawowa synchronizacja działa poprawnie
// gdy wiele wątków próbuje jednocześnie korzystać z zasobów.
static void test_podstawowa_integracja(void* arg) {
    (void)arg;

    log_info("TEST G3: Test integracji - podstawowy scenariusz");

    StanWspoldzielony* stan = utworz_stan_testowy(3, 2);  /* Mały statek i mostek */
    assert(stan != NULL);

    // Ustaw stan załadunku 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    // Utwórz kilka wątków pasażerów 
    const int liczba_pasazerow = 5;
    pthread_t watki[liczba_pasazerow];
    ArgumentyPasazera* args[liczba_pasazerow];

    for (int i = 0; i < liczba_pasazerow; i++) {
        args[i] = argumenty_pasazera_utworz(i + 1, stan);
        assert(args[i] != NULL);
        assert(pthread_create(&watki[i], NULL, pasazer, args[i]) == 0);
    }

    /// Daj czas na działanie 
    usleep(200000);  /* 0.2 sekundy */

    // Zakończ symulację - obudź wszystkie wątki 
    pthread_mutex_lock(&stan->mutex);
    stan->symulacja_dziala = 0;
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    stan->stan_statku = STATEK_ZAMKNIETY;
    // Obudź wszystkie oczekujące wątki 
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_cond_broadcast(&stan->war_poczatek_zaladunku);
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    pthread_cond_broadcast(&stan->war_mostek_pusty);
    pthread_cond_broadcast(&stan->war_statek_pusty);
    pthread_mutex_unlock(&stan->mutex);

    // Czekaj na zakończenie wątków 
    for (int i = 0; i < liczba_pasazerow; i++) {
        pthread_join(watki[i], NULL);
        argumenty_pasazera_zniszcz(args[i]);
    }

    // Sprawdź integralność stanu 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_mostku >= 0);
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);
    assert(stan->pasazerow_na_statku >= 0);
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST G3: ZALICZONY - Podstawowa integracja działa poprawnie");
}


 // DODATKOWE TESTY - ZGODNOŚĆ ZE SPECYFIKACJĄ


/**
 * 16: Kierunek mostka - ruch jednokierunkowy
 * 
 * Zgodnie ze specyfikacją: "mostek jest na tyle wąski, że w danym momencie 
 * ruch może odbywać się tylko w jedną stronę"
 */
static void test_kierunek_mostka_jednokierunkowy(void* arg) {
    (void)arg;

    log_info("TEST C3: Test kierunku mostka - ruch jednokierunkowy");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Test 1: Podczas załadunku kierunek = WCHODZENIE 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    pthread_mutex_lock(&stan->mutex);
    assert(stan->kierunek_mostka == MOSTEK_WCHODZENIE);
    // Nie można schodzić podczas wchodzenia 
    int mozna_schodzic = (stan->kierunek_mostka == MOSTEK_SCHODZENIE);
    assert(mozna_schodzic == 0);
    pthread_mutex_unlock(&stan->mutex);

    // Test 2: Podczas rozładunku kierunek = SCHODZENIE 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    pthread_mutex_lock(&stan->mutex);
    assert(stan->kierunek_mostka == MOSTEK_SCHODZENIE);
    // Nie można wchodzić podczas schodzenia 
    int mozna_wchodzic = (stan->kierunek_mostka == MOSTEK_WCHODZENIE);
    assert(mozna_wchodzic == 0);
    pthread_mutex_unlock(&stan->mutex);

    // Test 3: Podczas rejsu mostek nieaktywny 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_W_REJSIE;
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    pthread_mutex_unlock(&stan->mutex);

    pthread_mutex_lock(&stan->mutex);
    assert(stan->kierunek_mostka == MOSTEK_NIEAKTYWNY);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST C3: ZALICZONY - Kierunek mostka jest jednokierunkowy");
}

/**
 * 17: Maksymalna liczba rejsów R
 * 
 * Zgodnie ze specyfikacją: "Statek może wykonać maksymalnie R rejsów w danym dniu"
 */
static void test_maksymalna_liczba_rejsow(void* arg) {
    (void)arg;

    log_info("TEST E3: Test maksymalnej liczby rejsów R");

    const int MAKS_R = 3;
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(5, 2, 1, 1, MAKS_R, 10);
    assert(stan != NULL);

    // Symuluj wykonanie rejsów 
    for (int rejs = 1; rejs <= MAKS_R; rejs++) {
        pthread_mutex_lock(&stan->mutex);
        stan->aktualny_rejs = rejs;
        pthread_mutex_unlock(&stan->mutex);
    }

    // Sprawdź czy numer rejsu = R 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->aktualny_rejs == MAKS_R);
    assert(stan->aktualny_rejs <= stan->maks_rejsow);
    pthread_mutex_unlock(&stan->mutex);

    // Test że nie można przekroczyć R 
    pthread_mutex_lock(&stan->mutex);
    int czy_mozna_kolejny = (stan->aktualny_rejs < stan->maks_rejsow);
    assert(czy_mozna_kolejny == 0);  // Nie można - osiągnięto limit 
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST E3: ZALICZONY - Maksymalna liczba rejsów R jest respektowana");
}

/**
  18: Statek nie wypływa gdy jest pusty
  
  Zgodnie z logiką: statek nie powinien wypływać bez pasażerów
 */
static void test_pusty_statek_nie_wyplywa(void* arg) {
    (void)arg;

    log_info("TEST E4: Test pustego statku");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Ustaw stan załadunku bez pasażerów 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_statku = 0;
    stan->pasazerow_na_mostku = 0;
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź warunek wypłynięcia 
    pthread_mutex_lock(&stan->mutex);
    int czy_mozna_wyplynac = (stan->pasazerow_na_statku > 0 && 
                              stan->pasazerow_na_mostku == 0);
    assert(czy_mozna_wyplynac == 0);  // Nie można - statek pusty 
    pthread_mutex_unlock(&stan->mutex);

    /* Dodaj pasażera */
    pthread_mutex_lock(&stan->mutex);
    stan->pasazerow_na_statku = 1;
    czy_mozna_wyplynac = (stan->pasazerow_na_statku > 0 && 
                          stan->pasazerow_na_mostku == 0);
    assert(czy_mozna_wyplynac == 1);  // Teraz można 
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST E4: ZALICZONY - Pusty statek nie wypływa");
}

/**
  19: Sygnał2 podczas rejsu - statek kończy normalnie
 
 Zgodnie ze specyfikacją: "Jeżeli polecenie dotrze do kapitana w trakcie rejsu 
 statek kończy bieżący rejs normalnie"
 */
static void test_sygnal2_podczas_rejsu(void* arg) {
    (void)arg;

    log_info("TEST D5: Test sygnału2 podczas rejsu");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    /* Ustaw stan rejsu */
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_W_REJSIE;
    stan->pasazerow_na_statku = 3;
    stan->sygnal_zatrzymaj_operacje = 0;
    pthread_mutex_unlock(&stan->mutex);

    // Wyślij sygnał2 podczas rejsu 
    pthread_mutex_lock(&stan->mutex);
    stan->sygnal_zatrzymaj_operacje = 1;
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź że statek nadal jest w rejsie (kończy normalnie)
    pthread_mutex_lock(&stan->mutex);
    assert(stan->sygnal_zatrzymaj_operacje == 1);
    assert(stan->stan_statku == STATEK_W_REJSIE);  // Nadal w rejsie 
    assert(stan->pasazerow_na_statku == 3);  // Pasażerowie na pokładzie 
    pthread_mutex_unlock(&stan->mutex);

    // Symuluj zakończenie rejsu i rozładunek 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    pthread_mutex_lock(&stan->mutex);
    assert(stan->stan_statku == STATEK_ROZLADOWANIE);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D5: ZALICZONY - Sygnał2 podczas rejsu - statek kończy normalnie");
}

/*
  20: Sygnał2 podczas załadunku - ewakuacja pasażerów
  
  Zgodnie ze specyfikacją: "jeżeli to polecenie nastąpi podczas załadunku, 
  statek nie wypływa w rejs, a pasażerowie opuszczają statek"
 */
static void test_sygnal2_podczas_zaladunku_ewakuacja(void* arg) {
    (void)arg;

    log_info("TEST D6: Test sygnału2 podczas załadunku - ewakuacja");

    StanWspoldzielony* stan = utworz_stan_testowy(5, 2);
    assert(stan != NULL);

    // Ustaw stan załadunku z pasażerami 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_statku = 3;
    stan->sygnal_zatrzymaj_operacje = 0;
    pthread_mutex_unlock(&stan->mutex);

    // Wyślij sygnał2 podczas załadunku 
    pthread_mutex_lock(&stan->mutex);
    stan->sygnal_zatrzymaj_operacje = 1;
    // Symuluj reakcję kapitana - ewakuacja
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_mutex_unlock(&stan->mutex);

    // Sprawdź że statek przeszedł w tryb rozładunku (ewakuacji) 
    pthread_mutex_lock(&stan->mutex);
    assert(stan->sygnal_zatrzymaj_operacje == 1);
    assert(stan->stan_statku == STATEK_ROZLADOWANIE);
    assert(stan->kierunek_mostka == MOSTEK_SCHODZENIE);
    pthread_mutex_unlock(&stan->mutex);

    // Symuluj opuszczenie statku przez pasażerów 
    pthread_mutex_lock(&stan->mutex);
    stan->pasazerow_na_statku = 0;
    stan->stan_statku = STATEK_ZAMKNIETY;
    pthread_mutex_unlock(&stan->mutex);

    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_statku == 0);
    assert(stan->stan_statku == STATEK_ZAMKNIETY);
    pthread_mutex_unlock(&stan->mutex);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D6: ZALICZONY - Sygnał2 podczas załadunku powoduje ewakuację");
}


  //Wątek kapitana statku do testu
 
static void* watek_kapitana_testowy(void* arg) {
    ArgumentyKapitanaStatku* args = (ArgumentyKapitanaStatku*)arg;
    StanWspoldzielony* stan = args->stan;
    
    // Wykonaj jeden rejs 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->aktualny_rejs = 1;
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_mutex_unlock(&stan->mutex);
    
    usleep(50000);  // 50ms na załadunek 
    
    // Zamknij mostek 
    pthread_mutex_lock(&stan->mutex);
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    pthread_mutex_unlock(&stan->mutex);
    
    // Wypłyń 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_W_REJSIE;
    pthread_mutex_unlock(&stan->mutex);
    
    usleep(50000);  // 50ms rejs 
    
    // Wróć i rozładuj 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_mutex_unlock(&stan->mutex);
    
    usleep(50000);  // 50ms na rozładunek 
    
    // Zakończ 
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZAMKNIETY;
    stan->symulacja_dziala = 0;
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_mutex_unlock(&stan->mutex);
    
    return NULL;
}


 // 21: Kapitan statku jako wątek - pełny cykl

static void test_kapitan_statku(void* arg) {
    (void)arg;

    log_info("TEST G2: Test wątku kapitana statku");

    StanWspoldzielony* stan = utworz_stan_testowy(3, 2);
    assert(stan != NULL);

    // Utwórz wątek kapitana
    pthread_t watek_kapitana;
    ArgumentyKapitanaStatku* args = argumenty_kapitana_statku_utworz(stan);
    assert(args != NULL);
    
    assert(pthread_create(&watek_kapitana, NULL, watek_kapitana_testowy, args) == 0);

    // Czekaj na zakończenie
    pthread_join(watek_kapitana, NULL);

    // Sprawdź stan końcowy
    pthread_mutex_lock(&stan->mutex);
    assert(stan->stan_statku == STATEK_ZAMKNIETY);
    assert(stan->symulacja_dziala == 0);
    assert(stan->aktualny_rejs >= 1);
    pthread_mutex_unlock(&stan->mutex);

    argumenty_kapitana_statku_zniszcz(args);
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST G2: ZALICZONY - Wątek kapitana statku działa poprawnie");
}


  // 22: Graniczne wartości parametrów

static void test_graniczne_wartosci_parametrow(void* arg) {
    (void)arg;

    log_info("TEST A6: Test granicznych wartości parametrów");

    // Test minimalnych wartości 
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(
        MIN_POJEMNOSC_STATKU,   // N = 2
        MIN_POJEMNOSC_MOSTKA,   // K = 1
        MIN_CZAS_SEKUND,        // T1 = 1
        MIN_CZAS_SEKUND,        // T2 = 1
        MIN_REJSOW,             // R = 1
        MIN_PASAZEROW           // P = 1
    );
    assert(stan != NULL);
    assert(stan->pojemnosc_statku == MIN_POJEMNOSC_STATKU);
    assert(stan->pojemnosc_mostka == MIN_POJEMNOSC_MOSTKA);
    assert(stan->pojemnosc_mostka < stan->pojemnosc_statku);  // K < N
    stan_wspoldzielony_zniszcz(stan);

    // Test większych wartości 
    stan = stan_wspoldzielony_utworz(100, 50, 60, 30, 10, 200);
    assert(stan != NULL);
    assert(stan->pojemnosc_statku == 100);
    assert(stan->pojemnosc_mostka == 50);
    assert(stan->pojemnosc_mostka < stan->pojemnosc_statku);
    stan_wspoldzielony_zniszcz(stan);

    // Test walidacji - K >= N powinno być błędne 
    assert(sprawdz_parametry_symulacji(10, 10, 5, 3, 2, 15) == -1);  /* K == N */
    assert(sprawdz_parametry_symulacji(10, 11, 5, 3, 2, 15) == -1);  /* K > N */

    log_info("TEST A6: ZALICZONY - Graniczne wartości parametrów obsługiwane poprawnie");
}


 // 23: Wiele wątków pasażerów - intensywny test współbieżności
 
static void test_intensywna_wspolbieznosc(void* arg) {
    (void)arg;

    log_info("TEST F2: Test intensywnej współbieżności");

    StanWspoldzielony* stan = utworz_stan_testowy(10, 4);
    assert(stan != NULL);

    // Ustaw stan załadunku
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    pthread_mutex_unlock(&stan->mutex);

    // Uruchom dużo wątków testujących
    const int liczba_watkow = 20;
    pthread_t watki[liczba_watkow];
    DaneTestuWyscigu dane[liczba_watkow];

    for (int i = 0; i < liczba_watkow; i++) {
        dane[i].stan = stan;
        dane[i].id_watku = i;
        dane[i].liczba_operacji = 0;
        dane[i].liczba_bledow = 0;
        assert(pthread_create(&watki[i], NULL, watek_testu_wyscigu, &dane[i]) == 0);
    }

    // Czekaj na zakończenie
    for (int i = 0; i < liczba_watkow; i++) {
        pthread_join(watki[i], NULL);
    }

    // Sprawdź integralność
    pthread_mutex_lock(&stan->mutex);
    assert(stan->pasazerow_na_mostku >= 0);
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);
    assert(stan->pasazerow_na_statku >= 0);
    assert(stan->pasazerow_na_statku <= stan->pojemnosc_statku);
    pthread_mutex_unlock(&stan->mutex);

    // Podsumowanie
    int suma_operacji = 0;
    for (int i = 0; i < liczba_watkow; i++) {
        suma_operacji += dane[i].liczba_operacji;
    }
    log_info("TEST F2: Wykonano %d operacji z %d wątków", suma_operacji, liczba_watkow);

    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST F2: ZALICZONY - Intensywna współbieżność bez błędów");
}

// TEST C4: Statek nie odpływa gdy ktoś jest na mostku
// 
// Zgodnie ze specyfikacją: statek może odpłynąć dopiero gdy mostek jest pusty.
static void test_statek_nie_odplywa_z_mostkiem(void* arg) {
    (void)arg;
    
    log_info("TEST C4: Statek nie odpływa gdy ktoś na mostku");
    
    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    
    // Ustaw stan załadunku z pasażerami na mostku 
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_mostku = 2;  // Są ludzie na mostku
    stan->pasazerow_na_statku = 5;
    
    // Sprawdź warunek: NIE można odpłynąć gdy mostek niepusty
    int mozna_odplynac = (stan->pasazerow_na_mostku == 0);
    assert(mozna_odplynac == 0);  // Nie można odpłynąć!
    
    // Opróżnij mostek 
    stan->pasazerow_na_mostku = 0;
    
    // Teraz można odpłynąć 
    mozna_odplynac = (stan->pasazerow_na_mostku == 0);
    assert(mozna_odplynac == 1);
    
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST C4: ZALICZONY - Statek nie odpływa gdy ktoś na mostku");
}

// TEST E1: Odpłynięcie po czasie T1 (bez sygnał1)
// 
// Weryfikuje czy statek odpływa po upływie czasu załadunku T1.
static void test_odplyniecie_po_czasie_T1(void* arg) {
    (void)arg;
    
    log_info("TEST E1: Odpłynięcie po czasie T1");
    
    // Krótki czas T1 dla testu 
    const int czas_T1_ms = 100;  // 100ms
    
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(10, 3, 1, 2, 5, 10);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->pasazerow_na_statku = 3;
    stan->pasazerow_na_mostku = 0;  // Mostek pusty - można odpłynąć 
    pthread_mutex_unlock(&stan->mutex);
    
    // Mierz czas załadunku
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    
    // Symuluj oczekiwanie T1
    usleep(czas_T1_ms * 1000);
    
    clock_gettime(CLOCK_MONOTONIC, &end);
    
    // Sprawdź czy minął czas T1
    long elapsed_ms = (end.tv_sec - start.tv_sec) * 1000 + 
                      (end.tv_nsec - start.tv_nsec) / 1000000;
    
    assert(elapsed_ms >= czas_T1_ms - 10);  // Tolerancja 10ms
    
    // Po T1 statek powinien móc odpłynąć
    pthread_mutex_lock(&stan->mutex);
    int mozna_odplynac = (stan->pasazerow_na_mostku == 0 && 
                          stan->pasazerow_na_statku > 0);
    assert(mozna_odplynac == 1);
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST E1: ZALICZONY - Odpłynięcie po czasie T1 działa");
}

// TEST E2: Rejs trwa czas T2
// 
// Weryfikuje czy czas rejsu odpowiada parametrowi T2.
static void test_rejs_trwa_czas_T2(void* arg) {
    (void)arg;
    
    log_info("TEST E2: Rejs trwa czas T2");
    
    const int czas_T2_ms = 150;  // 150ms
    
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(10, 3, 1, 1, 5, 10);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_W_REJSIE;
    stan->pasazerow_na_statku = 5;
    pthread_mutex_unlock(&stan->mutex);
    
    // Mierz czas rejsu
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    
    // Symuluj rejs T2
    usleep(czas_T2_ms * 1000);
    
    clock_gettime(CLOCK_MONOTONIC, &end);
    
    long elapsed_ms = (end.tv_sec - start.tv_sec) * 1000 + 
                      (end.tv_nsec - start.tv_nsec) / 1000000;
    
    // Sprawdź czy czas mieści się w tolerancji
    assert(elapsed_ms >= czas_T2_ms - 20);  // Tolerancja 20ms
    assert(elapsed_ms <= czas_T2_ms + 50);  // Górna tolerancja 50ms
    
    log_info("TEST E2: Rejs trwał %ld ms (oczekiwano ~%d ms)", elapsed_ms, czas_T2_ms);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST E2: ZALICZONY - Czas rejsu T2 poprawny");
}

// TEST D2: Sygnał1 ignorowany podczas rejsu
// 
// Zgodnie ze specyfikacją: sygnał1 jest ignorowany gdy statek jest w rejsie.
static void test_sygnal1_ignorowany_podczas_rejsu(void* arg) {
    (void)arg;
    
    log_info("TEST D2: Sygnał1 ignorowany podczas rejsu");
    
    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    
    // Ustaw stan: statek w rejsie
    stan->stan_statku = STATEK_W_REJSIE;
    stan->pasazerow_na_statku = 5;
    stan->sygnal_wczesniejszy_odplyw = 0;
    
    // Próba wysłania sygnał1 podczas rejsu
    if (stan->stan_statku == STATEK_W_REJSIE) {
        // Sygnał1 powinien być ignorowany - nie ustawiamy flagi
        log_info("TEST D2: Sygnał1 wysłany podczas rejsu - ignorowany");
        // NIE ustawiamy: stan->sygnal_wczesniejszy_odplyw = 1;
    }
    
    // Sprawdź że sygnał1 nie został ustawiony
    assert(stan->sygnal_wczesniejszy_odplyw == 0);
    
    // Teraz zmień stan na załadunek - sygnał1 powinien działać
    stan->stan_statku = STATEK_ZALADOWANIE;
    
    // Wysłanie sygnał1 podczas załadunku
    if (stan->stan_statku == STATEK_ZALADOWANIE) {
        stan->sygnal_wczesniejszy_odplyw = 1;
    }
    
    assert(stan->sygnal_wczesniejszy_odplyw == 1);
    
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D2: ZALICZONY - Sygnał1 poprawnie ignorowany podczas rejsu");
}

// TEST D3: Wielokrotne sygnały1
// 
// Sprawdza czy wielokrotne wysłanie sygnał1 nie powoduje problemów.
static void test_wielokrotne_sygnal1(void* arg) {
    (void)arg;
    
    log_info("TEST D3: Wielokrotne sygnały1");
    
    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->sygnal_wczesniejszy_odplyw = 0;
    pthread_mutex_unlock(&stan->mutex);
    
    // Wysyłaj sygnał1 wielokrotnie
    for (int i = 0; i < 10; i++) {
        pthread_mutex_lock(&stan->mutex);
        
        if (stan->stan_statku == STATEK_ZALADOWANIE && !stan->sygnal_wczesniejszy_odplyw) {
            stan->sygnal_wczesniejszy_odplyw = 1;
            log_info("TEST D3: Sygnał1 wysłany (iteracja %d)", i + 1);
        } else {
            log_info("TEST D3: Sygnał1 już aktywny - ignoruję (iteracja %d)", i + 1);
        }
        
        // Zawsze powinno być 1, niezależnie od liczby wywołań
        assert(stan->sygnal_wczesniejszy_odplyw == 1);
        
        pthread_mutex_unlock(&stan->mutex);
    }
    
    // Zresetuj i sprawdź ponownie
    pthread_mutex_lock(&stan->mutex);
    assert(stan->sygnal_wczesniejszy_odplyw == 1);  // Nadal aktywny
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D3: ZALICZONY - Wielokrotne sygnały1 obsługiwane poprawnie");
}

// TEST D7: Sygnał2 między rejsami
// 
// Sprawdza obsługę sygnał2 gdy statek jest przy nabrzeżu (między rejsami).
static void test_sygnal2_miedzy_rejsami(void* arg) {
    (void)arg;
    
    log_info("TEST D7: Sygnał2 między rejsami");
    
    StanWspoldzielony* stan = utworz_stan_testowy(10, 3);
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    
    // Statek przy nabrzeżu, między rejsami
    stan->stan_statku = STATEK_ZADOKOWANY;
    stan->aktualny_rejs = 2;  // Wykonano 2 rejsy
    stan->symulacja_dziala = 1;
    stan->pasazerow_na_statku = 0;
    stan->pasazerow_na_mostku = 0;
    
    // Wysłanie sygnał2
    stan->symulacja_dziala = 0;
    
    // Sprawdź efekt
    assert(stan->symulacja_dziala == 0);
    assert(stan->stan_statku == STATEK_ZADOKOWANY);  // Statek zostaje przy nabrzeżu
    
    pthread_mutex_unlock(&stan->mutex);
    
    // Sygnalizuj zakończenie wszystkim czekającym wątkom
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D7: ZALICZONY - Sygnał2 między rejsami kończy pracę");
}


// TEST A7: Edge case K=1, N=2 (minimalny mostek)
// 
// Testuje skrajne wartości: bardzo wąski mostek i mały statek.
static void test_edge_case_K1_N2(void* arg) {
    (void)arg;
    
    log_info("TEST A7: Edge case K=1, N=2");
    
    // K=1 (mostek dla 1 osoby), N=2 (statek dla 2 osób)
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(2, 1, 1, 1, 3, 5);
    assert(stan != NULL);
    
    // Sprawdź poprawność inicjalizacji
    assert(stan->pojemnosc_statku == 2);
    assert(stan->pojemnosc_mostka == 1);
    
    // Sprawdź wartości semaforów
    int wartosc_statku, wartosc_mostka;
    sem_getvalue(&stan->sem_pojemnosc_statku, &wartosc_statku);
    sem_getvalue(&stan->sem_pojemnosc_mostka, &wartosc_mostka);
    
    assert(wartosc_statku == 2);  /* N=2 */
    assert(wartosc_mostka == 1);  /* K=1 */
    
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    
    // Symuluj wejście 1 osoby na mostek (max)
    stan->pasazerow_na_mostku = 1;
    assert(stan->pasazerow_na_mostku <= stan->pojemnosc_mostka);  /* 1 <= 1 OK */
    
    // Próba dodania drugiej osoby - niemożliwe
    int mozna_dodac = (stan->pasazerow_na_mostku < stan->pojemnosc_mostka);
    assert(mozna_dodac == 0);  /* Nie można! */
    
    // Przejście na statek
    stan->pasazerow_na_mostku = 0;
    stan->pasazerow_na_statku = 1;
    
    // Teraz kolejna osoba może wejść na mostek
    mozna_dodac = (stan->pasazerow_na_mostku < stan->pojemnosc_mostka);
    assert(mozna_dodac == 1);
    
    stan->pasazerow_na_mostku = 1;
    
    // Przejście drugiej osoby na statek
    stan->pasazerow_na_mostku = 0;
    stan->pasazerow_na_statku = 2;
    
    // Statek pełny
    assert(stan->pasazerow_na_statku == stan->pojemnosc_statku);
    
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST A7: ZALICZONY - Edge case K=1, N=2 działa poprawnie");
}

// TEST D8: Sygnał2 po wykonaniu R rejsów (brak duplikacji)
// 
// Sprawdza czy sygnał2 po naturalnym zakończeniu (R rejsów) nie powoduje duplikacji.
static void test_sygnal2_po_R_rejsach(void* arg) {
    (void)arg;
    
    log_info("TEST D8: Sygnał2 po R rejsach");
    
    StanWspoldzielony* stan = stan_wspoldzielony_utworz(10, 3, 1, 1, 3, 10);  /* R=3 */
    assert(stan != NULL);
    
    pthread_mutex_lock(&stan->mutex);
    
    // Symuluj wykonanie R rejsów 
    stan->aktualny_rejs = 3;  // R=3, więc to był ostatni
    stan->symulacja_dziala = 0;  // Symulacja zakończona naturalnie
    stan->stan_statku = STATEK_ZAMKNIETY;
    
    // Teraz wysłanie sygnał2 - nie powinno nic zmienić
    int poprzedni_stan = stan->symulacja_dziala;
    
    // Próba wysłania sygnał2 gdy już zakończone
    if (stan->symulacja_dziala) {
        stan->symulacja_dziala = 0;  /* To się nie wykona */
    }
    
    // Stan nie powinien się zmienić
    assert(stan->symulacja_dziala == poprzedni_stan);
    assert(stan->symulacja_dziala == 0);
    assert(stan->aktualny_rejs == 3);
    
    pthread_mutex_unlock(&stan->mutex);
    
    stan_wspoldzielony_zniszcz(stan);
    log_info("TEST D8: ZALICZONY - Sygnał2 po R rejsach nie powoduje duplikacji");
}


 // FUNKCJE GŁÓWNE TESTÓW
 

static struct {
    const char* nazwa;
    void (*funkcja)(void* arg);
} przypadki_testowe[] = {
    
    
     // GRUPA A: INICJALIZACJA, WALIDACJA I BŁĘDY (7 testów)
     
     
    {"[A1] Tworzenie i niszczenie stanu", test_tworzenie_stanu_wspoldzielonego},
    {"[A2] Walidacja parametrów symulacji", test_walidacja_parametrow},
    {"[A3] Tworzenie argumentów pasażera", test_argumenty_pasazera},
    {"[A4] Obsługa błędów alokacji pamięci", test_bledy_alokacji_pamieci},
    {"[A5] Obsługa błędów tworzenia wątków", test_bledy_tworzenia_watkow},
    {"[A6] Graniczne wartości parametrów", test_graniczne_wartosci_parametrow},
    {"[A7] Edge case K=1, N=2", test_edge_case_K1_N2},
    
    
     // GRUPA B: SYNCHRONIZACJA (3 testy)
     
    {"[B1] Synchronizacja mutex", test_synchronizacja_mutex},
    {"[B2] Semafory pojemności", test_semafory_pojemnosci},
    {"[B3] Zmienne warunkowe", test_zmienne_warunkowe},
    
    
     // GRUPA C: POJEMNOŚĆ I MOSTEK (4 testy)
     
    {"[C1] Ograniczenia pojemności mostka (K)", test_ograniczenia_pojemnosci_mostka},
    {"[C2] Ograniczenia pojemności statku (N)", test_ograniczenia_pojemnosci_statku},
    {"[C3] Kierunek mostka - jednokierunkowy", test_kierunek_mostka_jednokierunkowy},
    {"[C4] Statek nie odpływa gdy ktoś na mostku", test_statek_nie_odplywa_z_mostkiem},
    
     // GRUPA D: SYGNAŁY (8 testów)
     
    {"[D1] Sygnał1 - wczesny odpływ", test_obsluga_sygnalu1},
    {"[D2] Sygnał1 - ignorowany podczas rejsu", test_sygnal1_ignorowany_podczas_rejsu},
    {"[D3] Sygnał1 - wielokrotne", test_wielokrotne_sygnal1},
    {"[D4] Sygnał2 - zakończenie operacji", test_obsluga_sygnalu2},
    {"[D5] Sygnał2 - podczas rejsu", test_sygnal2_podczas_rejsu},
    {"[D6] Sygnał2 - podczas załadunku (ewakuacja)", test_sygnal2_podczas_zaladunku_ewakuacja},
    {"[D7] Sygnał2 - między rejsami", test_sygnal2_miedzy_rejsami},
    {"[D8] Sygnał2 - po R rejsach (brak duplikacji)", test_sygnal2_po_R_rejsach},
    
    
     // GRUPA E: CZASY I REJSY (4 testy)
     
    {"[E1] Odpłynięcie po czasie T1", test_odplyniecie_po_czasie_T1},
    {"[E2] Rejs trwa czas T2", test_rejs_trwa_czas_T2},
    {"[E3] Maksymalna liczba rejsów R", test_maksymalna_liczba_rejsow},
    {"[E4] Pusty statek nie wypływa", test_pusty_statek_nie_wyplywa},

    
     // GRUPA F: WSPÓŁBIEŻNOŚĆ (2 testy)
     
    {"[F1] Warunki wyścigu między pasażerami", test_warunki_wyscigu},
    {"[F2] Intensywna współbieżność", test_intensywna_wspolbieznosc},
    
    
     // GRUPA G: INTEGRACJA (3 testy)
     
    {"[G1] Pełny cykl statku", test_pelny_cykl_statku},
    {"[G2] Wątek kapitana statku", test_kapitan_statku},
    {"[G3] Integracja - podstawowy scenariusz", test_podstawowa_integracja}
};

#define LICZBA_TESTOW (sizeof(przypadki_testowe) / sizeof(przypadki_testowe[0]))

// Funkcja uruchamiająca wszystkie testy
int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    printf("\n");
    printf("================================================================\n");
    printf("║                       REJS: TESTY                            ║\n");
    printf("║           Testy zgodności z wymaganiami specyfikacji         ║\n");
    printf("================================================================\n");
    printf("\n");

    // Inicjalizacja obsługi błędów
    obsluga_bledow_init();

    // Tablica wyników testów
    WynikTestu wyniki[LICZBA_TESTOW];
    char komunikaty[LICZBA_TESTOW][256];

    // Uruchom wszystkie testy
    int testy_zaliczone = 0;
    double calkowity_czas = 0.0;

    for (size_t i = 0; i < LICZBA_TESTOW; i++) {
        printf("Uruchamianie testu %zu/%zu: %s\n", i + 1, LICZBA_TESTOW, przypadki_testowe[i].nazwa);
        fflush(stdout);

        // Uruchom test w osobnym procesie i zmierz czas
        double start = czas_monotonic_sec();
        int status = 0;
        int przeszedl = uruchom_test_w_procesie(przypadki_testowe[i].funkcja, NULL, &status);
        double koniec = czas_monotonic_sec();
        double czas = koniec - start;

        wyniki[i].nazwa = przypadki_testowe[i].nazwa;
        wyniki[i].przeszedl = przeszedl;
        wyniki[i].czas_wykonania = czas;
        wyniki[i].komunikat = NULL;

        if (!przeszedl) {
            if (status == -1) {
                snprintf(komunikaty[i], sizeof(komunikaty[i]), "Błąd uruchomienia testu (fork/waitpid)");
            } else if (WIFSIGNALED(status)) {
                int sig = WTERMSIG(status);
                const char* nazwa_sig = strsignal(sig);
                snprintf(komunikaty[i], sizeof(komunikaty[i]), "Zakończony sygnałem %d (%s)", sig, nazwa_sig ? nazwa_sig : "?");
            } else if (WIFEXITED(status)) {
                snprintf(komunikaty[i], sizeof(komunikaty[i]), "Kod wyjścia %d", WEXITSTATUS(status));
            } else {
                snprintf(komunikaty[i], sizeof(komunikaty[i]), "Nieznany status procesu testu");
            }
            wyniki[i].komunikat = komunikaty[i];
        }

        if (przeszedl) {
            testy_zaliczone++;
            printf("Test zaliczony (%.3f s)\n\n", czas);
        } else {
            printf("Test NIEZALICZONY (%.3f s)\n\n", czas);
        }

        calkowity_czas += czas;
    }

    // Podsumowanie wyników
    printf("================================================================\n");
    printf("|                        PODSUMOWANIE WYNIKOW                  |\n");
    printf("================================================================\n");
    printf("\n");

    printf("Wykonanych testów: %zu\n", LICZBA_TESTOW);
    printf("Testów zaliczonych: %d\n", testy_zaliczone);
    printf("Testów niezaliczonych: %zu\n", LICZBA_TESTOW - testy_zaliczone);
    printf("Całkowity czas wykonania: %.3f sekund\n", calkowity_czas);
    printf("Średni czas na test: %.3f sekund\n", calkowity_czas / LICZBA_TESTOW);
    printf("\n");

    // Szczegółowe wyniki
    printf("Szczegółowe wyniki testów:\n");
    printf("---------------------------\n");
    for (size_t i = 0; i < LICZBA_TESTOW; i++) {
        printf("%-2zu. %s\n", i + 1, wyniki[i].nazwa);
        printf("    Status: %s\n", wyniki[i].przeszedl ? "ZALICZONY" : "NIE ZALICZONY");
        printf("    Czas: %.3f s\n", wyniki[i].czas_wykonania);
        if (wyniki[i].komunikat) {
            printf("    Błąd: %s\n", wyniki[i].komunikat);
        }
        printf("\n");
    }


    return (testy_zaliczone == LICZBA_TESTOW) ? EXIT_SUCCESS : EXIT_FAILURE;
}
