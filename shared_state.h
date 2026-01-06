/**
 *  shared_state.h
 *  Moduł stanu współdzielonego i synchronizacji
 * 
 * Definiuje strukturę stanu współdzielonego między wątkami
 * oraz funkcje do bezpiecznego dostępu i modyfikacji.
 * 
 * Mechanizmy synchronizacji:
 * - pthread_mutex_t - wzajemne wykluczanie
 * - pthread_cond_t - zmienne warunkowe do sygnalizacji zdarzeń
 * - sem_t - semafory POSIX do ograniczenia pojemności
 */

#ifndef SHARED_STATE_H
#define SHARED_STATE_H

#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include "config.h"

/**
 *  Struktura stanu współdzielonego między wątkami
 * 
 * Zawiera wszystkie dane współdzielone oraz mechanizmy synchronizacji.
 * Dostęp do pól powinien być chroniony przez mutex.
 */
typedef struct {
    // PARAMETRY KONFIGURACYJNE (do odczytu przy inicjalizacji)
    int pojemnosc_statku;       /**< Pojemność statku N */
    int pojemnosc_mostka;       /**< Pojemność mostka K */
    int czas_zaladunku;         /**< Czas załadunku T1 (sekundy) */
    int czas_rejsu;             /**< Czas rejsu T2 (sekundy) */
    int maks_rejsow;            /**< Maksymalna liczba rejsów R */
    int liczba_pasazerow;       /**< Liczba pasażerów (wątków) */
    
    
    
    // LICZNIKI STANU (chronione przez mutex)
   
    int pasazerow_na_statku;        /**< Aktualna liczba pasażerów na statku */
    int pasazerow_na_mostku;        /**< Aktualna liczba osób na mostku */
    int pasazerow_czekajacych;      /**< Liczba pasażerów czekających na wejście */
    int pasazerow_do_rozladunku;    /**< Liczba pasażerów do wyładowania */
    
    
    // STAN SYSTEMU (chronione przez mutex)
    
    KierunekMostka kierunek_mostka;     /**< Kierunek ruchu na mostku */
    StanStatku stan_statku;             /**< Aktualny stan statku */
    int aktualny_rejs;                  /**< Numer aktualnego rejsu (1..R) */
    
    
     // SYGNAŁY OD KAPITANA PORTU (chronione przez mutex)
     
    int sygnal_wczesniejszy_odplyw;     // Sygnał1
    int sygnal_zatrzymaj_operacje;      // Sygnał2 - zakończ rejsy 
    
    
     // FLAGI KONTROLNE

    int symulacja_dziala;               
    volatile sig_atomic_t sigint_otrzymany;  
    
    
     // MECHANIZMY SYNCHRONIZACJI
     
    pthread_mutex_t mutex;              // Główny mutex dostępu do stanu 
    
    // Zmienne warunkowe 
    pthread_cond_t war_poczatek_zaladunku;  // Sygnał rozpoczęcia załadunku 
    pthread_cond_t war_mozna_wchodzic;      // 
    pthread_cond_t war_mozna_schodzic;      
    pthread_cond_t war_mostek_pusty;        // 
    pthread_cond_t war_statek_pusty;        // 
    pthread_cond_t war_koniec_rejsu;        // Sygnał końca rejsu 
    pthread_cond_t war_sygnal_kapitana;     // Sygnał od kapitana portu 
    
    // Semafory pojemności
    sem_t sem_pojemnosc_statku;     // Semafor pojemności statku (N) 
    sem_t sem_pojemnosc_mostka;     // Semafor pojemności mostka (K) 
    
} StanWspoldzielony;


 // FUNKCJE ZARZĄDZANIA STANEM

/**
 *  Tworzy i inicjalizuje stan współdzielony
 * 
 * Alokuje pamięć, inicjalizuje mutex, zmienne warunkowe i semafory.
 * Zwraca wskaźnik do utworzonego stanu lub NULL w przypadku błędu
 * 
 *  pojemnosc_statku - Pojemność statku (N)
 *  pojemnosc_mostka - Pojemność mostka (K)
 *  czas_zaladunku - Czas załadunku (T1)
 *  czas_rejsu - Czas rejsu (T2)
 *  maks_rejsow - Maksymalna liczba rejsów (R)
 *  liczba_pasazerow - Liczba pasażerów (wątków)
 */
StanWspoldzielony* stan_wspoldzielony_utworz(int pojemnosc_statku, int pojemnosc_mostka,
                                              int czas_zaladunku, int czas_rejsu,
                                              int maks_rejsow, int liczba_pasazerow);

/**
 *  Zwalnia zasoby stanu współdzielonego
 *  Niszczy mutex, zmienne warunkowe, semafory i zwalnia pamięć.
 *  stan - Wskaźnik do stanu który ma być zwolniony
 */
void stan_wspoldzielony_zniszcz(StanWspoldzielony* stan);


 // FUNKCJE DOSTĘPU DO STANU
/**
 *  Pobiera aktualny stan statku
 *  stan - Wskaźnik do stanu współdzielonego
 *  Aktualny stan statku
 */
StanStatku pobierz_stan_statku(StanWspoldzielony* stan);

/**
 *  Ustawia stan statku
 *  stan - Wskaźnik do stanu współdzielonego
 *  nowy_stan - Nowy stan statku
 */
void ustaw_stan_statku(StanWspoldzielony* stan, StanStatku nowy_stan);

/**
 *  Pobiera kierunek ruchu na mostku
 *  stan -  Wskaźnik do stanu współdzielonego
 */
KierunekMostka pobierz_kierunek_mostka(StanWspoldzielony* stan);

/**
 *  Ustawia kierunek ruchu na mostku

 *  kierunek - Nowy kierunek ruchu
 */
void ustaw_kierunek_mostka(StanWspoldzielony* stan, KierunekMostka kierunek);

 //Pobiera liczbę pasażerów na statku
int pobierz_pasazerow_na_statku(StanWspoldzielony* stan);

  //Pobiera liczbę osób na mostku

int pobierz_pasazerow_na_mostku(StanWspoldzielony* stan);


 //Sprawdza czy symulacja nadal działa
 // 1 jeśli działa, 0 jeśli zakończona
 
int czy_symulacja_dziala(StanWspoldzielony* stan);


 //Wyświetla aktualny stan systemu (do debugowania)
void wyswietl_stan(StanWspoldzielony* stan);


 // KONWERSJA STANÓW NA TEKST

const char* stan_statku_na_tekst(StanStatku stan_statku);

const char* kierunek_mostka_na_tekst(KierunekMostka kierunek);

#endif /* SHARED_STATE_H */
