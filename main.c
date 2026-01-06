/**
 * file main.c
 * Główny plik programu symulacji statku pasażerskiego
 * 
 * Program symuluje działanie statku pasażerskiego przy nabrzeżu:
 * - Statek o pojemności N pasażerów
 * - Mostek o pojemności K osób (K < N)
 * - Pasażerowie wchodzą/wychodzą przez mostek (przepływ pasazerów jednostronny)
 * - Kapitan statku zarządza rejsami
 * - Kapitan portu wysyła sygnały sterujące
 * 
 * Użycie: ./ship_simulation [opcje]
 *   -n N  Pojemność statku (domyślnie: 10)
 *   -k K  Pojemność mostka (domyślnie: 3)
 *   -t1 T1  Czas załadunku w sekundach (domyślnie: 10)
 *   -t2 T2  Czas rejsu w sekundach (domyślnie: 5)
 *   -r R  Maksymalna liczba rejsów (domyślnie: 3)
 *   -p P  Liczba pasażerów (domyślnie: 15)
 *   -h   Wyświetl pomoc
 * 

 * autor: Łukasz Zaręba
 * nr_indeksu 151946
 * data: 30.12.2025
 * Temat projektu: Rejs
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

#include "config.h"
#include "error_handler.h"
#include "shared_state.h"
#include "passenger.h"
#include "ship_captain.h"
#include "port_captain.h"



//Wskaźnik do stanu współdzielonego (do obsługi sygnałów) 
static StanWspoldzielony* g_stan = NULL;

//Flaga sygnału SIGINT
//static volatile sig_atomic_t g_sigint_otrzymany = 0;

//Tablica wątków pasażerów 
static pthread_t* g_watki_pasazerow = NULL;

//Tablica argumentów pasażerów 
static ArgumentyPasazera** g_argumenty_pasazerow = NULL;

// Wątek kapitana statku 
static pthread_t g_kapitan_statku;

//Wątek kapitana portu 
static pthread_t g_kapitan_portu;

//Argumenty kapitanów 
static ArgumentyKapitanaStatku* g_argumenty_kapitana_statku = NULL;
static ArgumentyKapitanaPortu* g_argumenty_kapitana_portu = NULL;

// Liczba pasażerów 
static int g_liczba_pasazerow = 0;

/*============================================================================
 * FUNKCJE POMOCNICZE
 *============================================================================*/

/**
 *  Wyświetla pomoc programu
 */
static void wyswietl_pomoc(const char* nazwa_programu) {
    printf("\n");
    printf("============================================================\n");
    printf("║        REJS: SYMULACJA STATKU PASAŻERSKIEGO              ║\n");
    printf("============================================================\n");
    printf("\n");
    printf("Użycie: %s [opcje]\n", nazwa_programu);
    printf("\n");
    printf("Opcje:\n");
    printf("  -n N    Pojemność statku (domyślnie: %d, zakres: %d-%d)\n",
           DOMYSLNA_POJEMNOSC_STATKU, MIN_POJEMNOSC_STATKU, MAKS_POJEMNOSC_STATKU);
    printf("  -k K    Pojemność mostka (domyślnie: %d, musi być < N)\n",
           DOMYSLNA_POJEMNOSC_MOSTKA);
    printf("  -t1 T1  Czas załadunku w sekundach (domyślnie: %d)\n",
           DOMYSLNY_CZAS_ZALADUNKU);
    printf("  -t2 T2  Czas rejsu w sekundach (domyślnie: %d)\n",
           DOMYSLNY_CZAS_REJSU);
    printf("  -r R    Maksymalna liczba rejsów (domyślnie: %d)\n",
           DOMYSLNA_MAKS_REJSOW);
    printf("  -p P    Liczba pasażerów/wątków (domyślnie: %d)\n",
           DOMYSLNA_LICZBA_PASAZEROW);
    printf("  -h      Wyświetl pomoc\n");
    printf("\n");
    printf("Przykład:\n");
    printf("  %s -n 20 -k 5 -t1 15 -t2 10 -r 5 -p 30\n", nazwa_programu);
    printf("\n");
    printf("Opis symulacji:\n");
    printf("  Przy nabrzeżu stoi statek o pojemności N pasażerów.\n");
    printf("  Statek jest połączony z lądem mostkiem o pojemności K.\n");
    printf("  Pasażerowie wchodzą na statek przez mostek (max K jednocześnie).\n");
    printf("  Statek co czas T1 wypływa w rejs trwający T2 sekund.\n");
    printf("  Kapitan portu może wysłać sygnał wcześniejszego odpłynięcia\n");
    printf("  lub zakończenia rejsów.\n");
    printf("\n");
}

/**
 Parsuje argumenty linii poleceń
 
  argc - Liczba argumentów
  argv - Tablica argumentów
  pojemnosc_statku - Wskaźnik na pojemność statku
  pojemnosc_mostka - Wskaźnik na pojemność mostka
  czas_zaladunku - Wskaźnik na czas załadunku
  czas_rejsu - Wskaźnik na czas rejsu
  maks_rejsow - Wskaźnik na liczbę rejsów
  liczba_pasazerow - Wskaźnik na liczbę pasażerów
  0 jeśli sukces, -1 w przypadku błędu
 */
static int parsuj_argumenty(int argc, char* argv[],
                            int* pojemnosc_statku, int* pojemnosc_mostka,
                            int* czas_zaladunku, int* czas_rejsu,
                            int* maks_rejsow, int* liczba_pasazerow) {
    /* Ustaw wartości domyślne */
    *pojemnosc_statku = DOMYSLNA_POJEMNOSC_STATKU;
    *pojemnosc_mostka = DOMYSLNA_POJEMNOSC_MOSTKA;
    *czas_zaladunku = DOMYSLNY_CZAS_ZALADUNKU;
    *czas_rejsu = DOMYSLNY_CZAS_REJSU;
    *maks_rejsow = DOMYSLNA_MAKS_REJSOW;
    *liczba_pasazerow = DOMYSLNA_LICZBA_PASAZEROW;
    
    /* Parsuj argumenty */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            wyswietl_pomoc(argv[0]);
            exit(0);
        }
        else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            *pojemnosc_statku = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-k") == 0 && i + 1 < argc) {
            *pojemnosc_mostka = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-t1") == 0 && i + 1 < argc) {
            *czas_zaladunku = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-t2") == 0 && i + 1 < argc) {
            *czas_rejsu = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-r") == 0 && i + 1 < argc) {
            *maks_rejsow = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            *liczba_pasazerow = atoi(argv[++i]);
        }
        else {
            fprintf(stderr, "Nieznana opcja: %s\n", argv[i]);
            wyswietl_pomoc(argv[0]);
            return -1;
        }
    }
    
    return 0;
}

/**
Obsługa sygnału SIGINT (Ctrl+C)

 UWAGA: Handler sygnału może być wywołany w dowolnym momencie.
 Wątek kapitana portu sprawdza tę flagę i kończy symulację.
 */
static void obsluga_sigint(int sig) {
    (void)sig;
    if (g_stan != NULL) {
        g_stan->sigint_otrzymany = 1;  
    }
    //g_sigint_otrzymany = 1;
}



  //Rejestruje handlery sygnałów

static void ustaw_obsluge_sygnalow(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = obsluga_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    
    if (sigaction(SIGINT, &sa, NULL) != 0) {
        zglos_blad("ustaw_obsluge_sygnalow", "Błąd rejestracji handlera SIGINT");
    }
    
    /* Ignoruj SIGPIPE */
    signal(SIGPIPE, SIG_IGN);
}

/**
 Tworzy wątki pasażerów

 0 jeśli sukces, -1 w przypadku błędu
 */
static int utworz_watki_pasazerow(StanWspoldzielony* stan, int liczba) {
    /* Alokacja tablicy wątków */
    g_watki_pasazerow = (pthread_t*)malloc(liczba * sizeof(pthread_t));
    if (g_watki_pasazerow == NULL) {
        zglos_blad("utworz_watki_pasazerow", "Nie można zaalokować tablicy wątków");
        return -1;
    }
    
    /* Alokacja tablicy argumentów */
    g_argumenty_pasazerow = (ArgumentyPasazera**)malloc(liczba * sizeof(ArgumentyPasazera*));
    if (g_argumenty_pasazerow == NULL) {
        zglos_blad("utworz_watki_pasazerow", "Nie można zaalokować tablicy argumentów");
        free(g_watki_pasazerow);
        return -1;
    }
    
    g_liczba_pasazerow = liczba;
    
    /* Tworzenie wątków pasażerów */
    for (int i = 0; i < liczba; i++) {
        g_argumenty_pasazerow[i] = argumenty_pasazera_utworz(i + 1, stan);
        if (g_argumenty_pasazerow[i] == NULL) {
            zglos_blad("utworz_watki_pasazerow", "Nie można utworzyć argumentów pasażera");
            return -1;
        }
        
        if (pthread_create(&g_watki_pasazerow[i], NULL, 
                          pasazer, g_argumenty_pasazerow[i]) != 0) {
            zglos_blad("utworz_watki_pasazerow", "Nie można utworzyć wątku pasażera");
            return -1;
        }
    }
    
    log_info("Utworzono %d wątków pasażerów", liczba);
    
    return 0;
}

/**
  Tworzy wątek kapitana statku

 
  0 jeśli sukces, -1 w przypadku bledu
 */
static int utworz_kapitan_statku(StanWspoldzielony* stan) {
    g_argumenty_kapitana_statku = argumenty_kapitana_statku_utworz(stan);
    if (g_argumenty_kapitana_statku == NULL) {
        return -1;
    }
    
    if (pthread_create(&g_kapitan_statku, NULL,
                       kapitan_statku, g_argumenty_kapitana_statku) != 0) {
        zglos_blad("utworz_kapitan_statku", "Nie można utworzyć wątku kapitana statku");
        return -1;
    }
    
    log_info("Utworzono wątek kapitana statku");
    
    return 0;
}

/**
 Tworzy wątek kapitana portu
 
  stan Stan współdzielony
  0 jeśli sukces, -1 w przypadku błędu
 */
static int utworz_watek_kapitana_portu(StanWspoldzielony* stan) {
    g_argumenty_kapitana_portu = argumenty_kapitana_portu_utworz(stan);
    if (g_argumenty_kapitana_portu == NULL) {
        return -1;
    }
    
    if (pthread_create(&g_kapitan_portu, NULL,
                       kapitan_portu, g_argumenty_kapitana_portu) != 0) {
        zglos_blad("utworz_watek_kapitana_portu", "Nie można utworzyć wątku kapitana portu");
        return -1;
    }
    
    log_info("Utworzono wątek kapitana portu\n");
    
    return 0;
}


  //Oczekuje na zakończenie wszystkich wątków
static void czekaj_na_watki(void) {
    log_info("Oczekiwanie na zakończenie wątków...");
    
    // Czekaj na kapitana statku */
    pthread_join(g_kapitan_statku, NULL);
    log_info("Wątek kapitana statku zakończony");
    
    // Czekaj na kapitana portu */
    pthread_join(g_kapitan_portu, NULL);
    log_info("Wątek kapitana portu zakończony");
    
    // Czekaj na pasażerów */
    for (int i = 0; i < g_liczba_pasazerow; i++) {
        pthread_join(g_watki_pasazerow[i], NULL);
    }
    log_info("Wszystkie wątki pasażerów zakończone");
}


//  Zwalnia wszystkie zasoby

static void zwolnij_zasoby(void) {
    log_info("Zwalnianie zasobów...");
    
    // Zwolnij argumenty pasażerów
    if (g_argumenty_pasazerow != NULL) {
        for (int i = 0; i < g_liczba_pasazerow; i++) {
            argumenty_pasazera_zniszcz(g_argumenty_pasazerow[i]);
        }
        free(g_argumenty_pasazerow);
    }
    
    // Zwolnij tablicę wątków pasażerów
    if (g_watki_pasazerow != NULL) {
        free(g_watki_pasazerow);
    }
    
    // Zwolnij argumenty kapitanów
    argumenty_kapitana_statku_zniszcz(g_argumenty_kapitana_statku);
    argumenty_kapitana_portu_zniszcz(g_argumenty_kapitana_portu);
    
    // Zwolnij stan współdzielony
    if (g_stan != NULL) {
        stan_wspoldzielony_zniszcz(g_stan);
    }
    
    log_info("Wszystkie zasoby zwolnione");
}


//FUNKCJA GŁÓWNA


int main(int argc, char* argv[]) {
    int pojemnosc_statku, pojemnosc_mostka;
    int czas_zaladunku, czas_rejsu;
    int maks_rejsow, liczba_pasazerow;
    
    /* Inicjalizacja obsługi błędów */
    obsluga_bledow_init();
    
    printf("\n");
    printf("========================================================\n");
    printf("║        REJS: SYMULACJA STATKU PASAŻERSKIEGO          ║\n");
    printf("========================================================\n");
    printf("\n");
    
    /* Przetwarzanie argumentów */
    if (parsuj_argumenty(argc, argv, &pojemnosc_statku, &pojemnosc_mostka,
                         &czas_zaladunku, &czas_rejsu, &maks_rejsow,
                         &liczba_pasazerow) != 0) {
        return BLAD_NIEPOPRAWNE_ARGS;
    }
    
    // Weryfikacja parametrów
    if (sprawdz_parametry_symulacji(pojemnosc_statku, pojemnosc_mostka,
                                     czas_zaladunku, czas_rejsu,
                                     maks_rejsow, liczba_pasazerow) != 0) {
        return BLAD_WALIDACJA;
    }
    
    // Rejestracja handlerów sygnałów
    ustaw_obsluge_sygnalow();
    
    // Utworzenie stanu współdzielonego
    g_stan = stan_wspoldzielony_utworz(pojemnosc_statku, pojemnosc_mostka,
                                        czas_zaladunku, czas_rejsu,
                                        maks_rejsow, liczba_pasazerow);
    if (g_stan == NULL) {
        blad_krytyczny("main", "Nie można utworzyć stanu współdzielonego", BLAD_ALOKACJA_PAMIECI);
    }
    
    /* Utworzenie wątków */
    if (utworz_kapitan_statku(g_stan) != 0) {
        zwolnij_zasoby();
        blad_krytyczny("main", "Nie można utworzyć wątku kapitana statku", BLAD_TWORZENIE_WATKU);
    }
    
    if (utworz_watek_kapitana_portu(g_stan) != 0) {
        zwolnij_zasoby();
        blad_krytyczny("main", "Nie można utworzyć wątku kapitana portu", BLAD_TWORZENIE_WATKU);
    }
    
    if (utworz_watki_pasazerow(g_stan, liczba_pasazerow) != 0) {
        zwolnij_zasoby();
        blad_krytyczny("main", "Nie można utworzyć wątków pasażerów", BLAD_TWORZENIE_WATKU);
    }
    
    log_info("Symulacja rozpoczęta. Wciśnij 'h' aby wyświetlić pomoc.");
    
    // Oczekiwanie na zakończenie wątków
    czekaj_na_watki();
    
    // Zwalnianie zasobów
    zwolnij_zasoby();
    
    printf("\n");
    printf("============================================================\n");
    printf("║           SYMULACJA ZAKOŃCZONA POMYŚLNIE                 ║\n");
    printf("============================================================\n");
    printf("\n");
    
    return BLAD_BRAK;
}
