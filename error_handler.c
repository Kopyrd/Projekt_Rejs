/**
 *  error_handler.c
 *  Implementacja modułu obsługi błędów
 * 
 * Implementuje funkcje zgłaszania błędów z użyciem perror() i errno,
 * walidację danych wejściowych oraz logi komunikatów.
 */

#include "error_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include <time.h>
#include <pthread.h>

/** Mutex do synchronizacji logow konsoli */
static pthread_mutex_t mutex_logowania = PTHREAD_MUTEX_INITIALIZER;

/** Flaga trybu debug */
static int tryb_debug = 0;

/*============================================================================
     FUNKCJE POMOCNICZE
*============================================================================*/

//Pobiera aktualny znacznik czasu w formacie HH:MM:SS

static void pobierz_znacznik_czasu(char* bufor, size_t rozmiar) {
    time_t teraz = time(NULL);
    struct tm info_czasu;
    localtime_r(&teraz, &info_czasu);  /* wersja thread-safe  */
    strftime(bufor, rozmiar, "%H:%M:%S", &info_czasu);
}


 //Wypisuje sformatowany komunikat ze znacznikiem czasu

static void wypisz_komunikat(const char* poziom, const char* format, va_list args) {
    char znacznik_czasu[16];
    pobierz_znacznik_czasu(znacznik_czasu, sizeof(znacznik_czasu));
    
    pthread_mutex_lock(&mutex_logowania);
    
    fprintf(stderr, "[%s] [%s] ", znacznik_czasu, poziom);
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    fflush(stderr);
    
    pthread_mutex_unlock(&mutex_logowania);
}


 // IMPLEMENTACJA FUNKCJI GLOWNYCH


void obsluga_bledow_init(void) {
    /* Sprawdź zmienną środowiskową DEBUG */
    const char* debug_env = getenv("DEBUG");
    if (debug_env != NULL && strcmp(debug_env, "1") == 0) {
        tryb_debug = 1;
        log_info("Tryb debugowania włączony");
    }
}

void zglos_blad(const char* nazwa_funkcji, const char* komunikat) {
    char znacznik_czasu[16];
    pobierz_znacznik_czasu(znacznik_czasu, sizeof(znacznik_czasu));
    
    pthread_mutex_lock(&mutex_logowania);
    
    fprintf(stderr, "[%s] [ERROR] %s: %s", znacznik_czasu, nazwa_funkcji, komunikat);
    
    //Użyj perror jeśli errno jest ustawione 
    if (errno != 0) {
        fprintf(stderr, " - ");
        perror("");
        errno = 0;  /* Reset errno */
    } else {
        fprintf(stderr, "\n");
    }
    
    fflush(stderr);
    pthread_mutex_unlock(&mutex_logowania);
}

void blad_krytyczny(const char* nazwa_funkcji, const char* komunikat, KodBledu kod_bledu) {
    char znacznik_czasu[16];
    pobierz_znacznik_czasu(znacznik_czasu, sizeof(znacznik_czasu));
    
    pthread_mutex_lock(&mutex_logowania);
    
    fprintf(stderr, "[%s] [FATAL] %s: %s (kod: %d)", 
            znacznik_czasu, nazwa_funkcji, komunikat, kod_bledu);
    
    if (errno != 0) {
        fprintf(stderr, " - ");
        perror("");
    } else {
        fprintf(stderr, "\n");
    }
    
    fflush(stderr);
    pthread_mutex_unlock(&mutex_logowania);
    
    // Zakończ program z kodem błędu 
    exit(kod_bledu);
}

int sprawdz_zakres(int wartosc, int min_wart, int maks_wart, const char* nazwa_param) {
    if (wartosc < min_wart || wartosc > maks_wart) {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Wartość %d poza zakresem [%d, %d] dla parametru '%s'",
                 wartosc, min_wart, maks_wart, nazwa_param);
        zglos_blad("sprawdz_zakres", msg);
        return -1;
    }
    return 0;
}

int sprawdz_parametry_symulacji(int pojemnosc_statku, int pojemnosc_mostka,
                                 int czas_zaladunku, int czas_rejsu,
                                 int maks_rejsow, int liczba_pasazerow) {
    int bledy = 0;
    
    log_info("Weryfikacja parametrów symulacji...");
    
    /* Kontrola pojemności statku (N) */
    if (sprawdz_zakres(pojemnosc_statku, MIN_POJEMNOSC_STATKU, MAKS_POJEMNOSC_STATKU, 
                       "pojemność statku (N)") != 0) {
        bledy++;
    }
    
    /* Kontrola pojemności mostka (K) */
    if (sprawdz_zakres(pojemnosc_mostka, MIN_POJEMNOSC_MOSTKA, pojemnosc_statku - 1,
                       "pojemność mostka (K)") != 0) {
        bledy++;
    }
    
    /* Dodatkowe sprawdzenie: K < N */
    if (pojemnosc_mostka >= pojemnosc_statku) {
        zglos_blad("sprawdz_parametry_symulacji", 
                    "Pojemność mostka (K) musi być mniejsza niż pojemność statku (N)");
        bledy++;
    }
    
    /* Kontrola czasu załadunku (T1) */
    if (sprawdz_zakres(czas_zaladunku, MIN_CZAS_SEKUND, MAKS_CZAS_SEKUND,
                       "czas załadunku (T1)") != 0) {
        bledy++;
    }
    
    /* Kontrola czasu rejsu (T2) */
    if (sprawdz_zakres(czas_rejsu, MIN_CZAS_SEKUND, MAKS_CZAS_SEKUND,
                       "czas rejsu (T2)") != 0) {
        bledy++;
    }
    
    /* Kontrola liczby rejsów (R) */
    if (sprawdz_zakres(maks_rejsow, MIN_REJSOW, MAKS_REJSOW,
                       "maksymalna liczba rejsów (R)") != 0) {
        bledy++;
    }
    
    /* Kontrola liczby pasażerów */
    if (sprawdz_zakres(liczba_pasazerow, MIN_PASAZEROW, MAKS_PASAZEROW,
                       "liczba pasażerów") != 0) {
        bledy++;
    }
    
    if (bledy > 0) {
        zglos_blad("sprawdz_parametry_symulacji", 
                    "Wykryto błędy walidacji. Sprawdź parametry.");
        return -1;
    }
    
    log_info("Weryfikacja zakończona pomyślnie");
    return 0;
}

void log_info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    wypisz_komunikat("INFO", format, args);
    va_end(args);
}

void log_ostrzezenie(const char* format, ...) {
    va_list args;
    va_start(args, format);
    wypisz_komunikat("WARN", format, args);
    va_end(args);
}

void log_debug(const char* format, ...) {
    if (!tryb_debug) {
        return;
    }
    
    va_list args;
    va_start(args, format);
    wypisz_komunikat("DEBUG", format, args);
    va_end(args);
}

void log_blok(const char* tekst) {
    pthread_mutex_lock(&mutex_logowania);
    
    fprintf(stdout, "%s", tekst);
    fflush(stdout);
    
    pthread_mutex_unlock(&mutex_logowania);
}
