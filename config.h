/**
 *  config.h
 *  Plik konfiguracyjny z parametrami symulacji statku pasażerskiego
 * 
 * Zawiera stałe określające:
 * - Pojemność statku i mostka
 * - Czasy rejsu i załadunku
 * - Limity operacyjne
 */

#ifndef CONFIG_H
#define CONFIG_H


 // PARAMETRY DOMYŚLNE SYMULACJI
 

// Maksymalna pojemność statku (liczba pasażerów) 
#define DOMYSLNA_POJEMNOSC_STATKU       10

// Maksymalna pojemność mostka (K < N) 
#define DOMYSLNA_POJEMNOSC_MOSTKA       3

// Czas załadunku przed odpłynięciem w sekundach (T1) 
#define DOMYSLNY_CZAS_ZALADUNKU         10

// Czas trwania rejsu w sekundach (T2) 
#define DOMYSLNY_CZAS_REJSU             5

// Maksymalna liczba rejsów w ciągu dnia (R) 
#define DOMYSLNA_MAKS_REJSOW            3

/** Domyślna liczba pasażerów (wątków pasażerów) */
#define DOMYSLNA_LICZBA_PASAZEROW       15

// Czas przejścia przez mostek w mikrosekundach 
#define CZAS_PRZEJSCIA_MOSTKA_US        500000  // 0.5 sekundy


 // LIMITY WALIDACJI


// Minimalna pojemność statku
#define MIN_POJEMNOSC_STATKU            2

// Maksymalna pojemność statku
#define MAKS_POJEMNOSC_STATKU           1000

// Minimalna pojemność mostka
#define MIN_POJEMNOSC_MOSTKA            1

// Minimalny czas w sekundach
#define MIN_CZAS_SEKUND                 1

// Maksymalny czas w sekundach
#define MAKS_CZAS_SEKUND                3600

// Minimalna liczba rejsów
#define MIN_REJSOW                      1

// Maksymalna liczba rejsów
#define MAKS_REJSOW                     100

// Minimalna liczba pasażerów
#define MIN_PASAZEROW                   1

// Maksymalna liczba pasażerów (wątków)
#define MAKS_PASAZEROW                  500


// STANY SYSTEMU
 

// Kierunek ruchu na mostku */
typedef enum {
    MOSTEK_NIEAKTYWNY = 0,      // Mostek zamknięty/nieaktywny 
    MOSTEK_WCHODZENIE,          // Pasażerowie wchodzą na statek 
    MOSTEK_SCHODZENIE           // Pasażerowie schodzą ze statku 
} KierunekMostka;

// Stan statku 
typedef enum {
    STATEK_ZAMKNIETY = 0,       // Statek zamknięty (koniec dnia) 
    STATEK_ZADOKOWANY,          // Statek przy nabrzeżu, gotowy do załadunku 
    STATEK_ZALADOWANIE,         // Trwa załadunek pasażerów 
    STATEK_W_REJSIE,            // Statek w rejsie 
    STATEK_ROZLADOWANIE         // Trwa rozładunek pasażerów 
} StanStatku;

// Kody błędów aplikacji 
typedef enum {
    BLAD_BRAK = 0,              // Brak błędu 
    BLAD_NIEPOPRAWNE_ARGS,      // Nieprawidłowe argumenty 
    BLAD_INIT_MUTEX,            // Błąd inicjalizacji mutex 
    BLAD_INIT_WARUNEK,          // Błąd inicjalizacji zmiennej warunkowej 
    BLAD_INIT_SEMAFOR,          // Błąd inicjalizacji semafora 
    BLAD_TWORZENIE_WATKU,       // Błąd tworzenia wątku 
    BLAD_ALOKACJA_PAMIECI,      // Błąd alokacji pamięci 
    BLAD_WALIDACJA              // Błąd walidacji danych 
} KodBledu;

#endif /* CONFIG_H */
