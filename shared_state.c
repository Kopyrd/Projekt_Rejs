/**
 *  shared_state.c
 *  Implementacja modułu stanu współdzielonego
 * 
 * Implementuje tworzenie, niszczenie i bezpieczny dostęp
 * do stanu współdzielonego między wątkami.
 */

#include "shared_state.h"
#include "error_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>


 // FUNKCJE ZARZĄDZANIA STANEM


StanWspoldzielony* stan_wspoldzielony_utworz(int pojemnosc_statku, int pojemnosc_mostka,
                                              int czas_zaladunku, int czas_rejsu,
                                              int maks_rejsow, int liczba_pasazerow) {
    /* Alokacja pamięci */
    StanWspoldzielony* stan = (StanWspoldzielony*)malloc(sizeof(StanWspoldzielony));
    if (stan == NULL) {
        zglos_blad("stan_wspoldzielony_utworz", "Nie można zaalokować pamięci");
        return NULL;
    }
    
    /* Zerowanie struktury */
    memset(stan, 0, sizeof(StanWspoldzielony));
    
    /* Ustawienie parametrów konfiguracyjnych */
    stan->pojemnosc_statku = pojemnosc_statku;
    stan->pojemnosc_mostka = pojemnosc_mostka;
    stan->czas_zaladunku = czas_zaladunku;
    stan->czas_rejsu = czas_rejsu;
    stan->maks_rejsow = maks_rejsow;
    stan->liczba_pasazerow = liczba_pasazerow;
    
    /* Inicjalizacja liczników */
    stan->pasazerow_na_statku = 0;
    stan->pasazerow_na_mostku = 0;
    stan->pasazerow_czekajacych = liczba_pasazerow;
    stan->pasazerow_do_rozladunku = 0;
    
    /* Inicjalizacja stanu */
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    stan->stan_statku = STATEK_ZAMKNIETY;
    stan->aktualny_rejs = 0;
    
    /* Inicjalizacja sygnałów */
    stan->sygnal_wczesniejszy_odplyw = 0;
    stan->sygnal_zatrzymaj_operacje = 0;
    
    /* Flaga działania */
    stan->symulacja_dziala = 1;
    stan->sigint_otrzymany = 0;
    
    /* Inicjalizacja mutex */
    if (pthread_mutex_init(&stan->mutex, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji mutex");
        free(stan);
        return NULL;
    }
    
    // inicjalizacja zmiennych warunkowych 
    int blad_war = 0;
    
    if (pthread_cond_init(&stan->war_poczatek_zaladunku, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_poczatek_zaladunku");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_mozna_wchodzic, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_mozna_wchodzic");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_mozna_schodzic, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_mozna_schodzic");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_mostek_pusty, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_mostek_pusty");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_statek_pusty, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_statek_pusty");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_koniec_rejsu, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_koniec_rejsu");
        blad_war = 1;
    }
    if (!blad_war && pthread_cond_init(&stan->war_sygnal_kapitana, NULL) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji war_sygnal_kapitana");
        blad_war = 1;
    }
    
    if (blad_war) {
        pthread_mutex_destroy(&stan->mutex);
        free(stan);
        return NULL;
    }
    
    /* Inicjalizacja semaforów */
    if (sem_init(&stan->sem_pojemnosc_statku, 0, pojemnosc_statku) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji semafora statku");
        pthread_mutex_destroy(&stan->mutex);
        pthread_cond_destroy(&stan->war_poczatek_zaladunku);
        pthread_cond_destroy(&stan->war_mozna_wchodzic);
        pthread_cond_destroy(&stan->war_mozna_schodzic);
        pthread_cond_destroy(&stan->war_mostek_pusty);
        pthread_cond_destroy(&stan->war_statek_pusty);
        pthread_cond_destroy(&stan->war_koniec_rejsu);
        pthread_cond_destroy(&stan->war_sygnal_kapitana);
        free(stan);
        return NULL;
    }
    
    if (sem_init(&stan->sem_pojemnosc_mostka, 0, pojemnosc_mostka) != 0) {
        zglos_blad("stan_wspoldzielony_utworz", "Błąd inicjalizacji semafora mostka");
        sem_destroy(&stan->sem_pojemnosc_statku);
        pthread_mutex_destroy(&stan->mutex);
        pthread_cond_destroy(&stan->war_poczatek_zaladunku);
        pthread_cond_destroy(&stan->war_mozna_wchodzic);
        pthread_cond_destroy(&stan->war_mozna_schodzic);
        pthread_cond_destroy(&stan->war_mostek_pusty);
        pthread_cond_destroy(&stan->war_statek_pusty);
        pthread_cond_destroy(&stan->war_koniec_rejsu);
        pthread_cond_destroy(&stan->war_sygnal_kapitana);
        free(stan);
        return NULL;
    }
    
    log_info("Stan współdzielony zainicjalizowany pomyślnie");
    log_info("  Pojemność statku (N): %d", pojemnosc_statku);
    log_info("  Pojemność mostka (K): %d", pojemnosc_mostka);
    log_info("  Czas załadunku (T1): %d s", czas_zaladunku);
    log_info("  Czas rejsu (T2): %d s", czas_rejsu);
    log_info("  Maksymalna liczba rejsów (R): %d", maks_rejsow);
    log_info("  Liczba pasażerów: %d", liczba_pasazerow);
    
    return stan;
}

void stan_wspoldzielony_zniszcz(StanWspoldzielony* stan) {
    if (stan == NULL) {
        return;
    }
    
    log_info("Zwalnianie zasobów stanu współdzielonego...");
    
    /* Zniszczenie semaforów */
    if (sem_destroy(&stan->sem_pojemnosc_statku) != 0) {
        zglos_blad("stan_wspoldzielony_zniszcz", "Błąd niszczenia semafora statku");
    }
    if (sem_destroy(&stan->sem_pojemnosc_mostka) != 0) {
        zglos_blad("stan_wspoldzielony_zniszcz", "Błąd niszczenia semafora mostka");
    }
    
    /* Zniszczenie zmiennych warunkowych */
    pthread_cond_destroy(&stan->war_poczatek_zaladunku);
    pthread_cond_destroy(&stan->war_mozna_wchodzic);
    pthread_cond_destroy(&stan->war_mozna_schodzic);
    pthread_cond_destroy(&stan->war_mostek_pusty);
    pthread_cond_destroy(&stan->war_statek_pusty);
    pthread_cond_destroy(&stan->war_koniec_rejsu);
    pthread_cond_destroy(&stan->war_sygnal_kapitana);
    
    /* Zniszczenie mutex */
    pthread_mutex_destroy(&stan->mutex);
    
    /* Zwolnienie pamięci */
    free(stan);
    
    log_info("Zasoby zwolnione pomyślnie");
}


 //IMPLEMENTACJA FUNKCJI DOSTĘPU DO STANU
 

StanStatku pobierz_stan_statku(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    StanStatku wynik = stan->stan_statku;
    pthread_mutex_unlock(&stan->mutex);
    return wynik;
}

void ustaw_stan_statku(StanWspoldzielony* stan, StanStatku nowy_stan) {
    pthread_mutex_lock(&stan->mutex);
    stan->stan_statku = nowy_stan;
    pthread_mutex_unlock(&stan->mutex);
}

KierunekMostka pobierz_kierunek_mostka(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    KierunekMostka wynik = stan->kierunek_mostka;
    pthread_mutex_unlock(&stan->mutex);
    return wynik;
}

void ustaw_kierunek_mostka(StanWspoldzielony* stan, KierunekMostka kierunek) {
    pthread_mutex_lock(&stan->mutex);
    stan->kierunek_mostka = kierunek;
    pthread_mutex_unlock(&stan->mutex);
}

int pobierz_pasazerow_na_statku(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    int wynik = stan->pasazerow_na_statku;
    pthread_mutex_unlock(&stan->mutex);
    return wynik;
}

int pobierz_pasazerow_na_mostku(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    int wynik = stan->pasazerow_na_mostku;
    pthread_mutex_unlock(&stan->mutex);
    return wynik;
}

int czy_symulacja_dziala(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    int wynik = stan->symulacja_dziala;
    pthread_mutex_unlock(&stan->mutex);
    return wynik;
}

void wyswietl_stan(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    printf("\n========== STAN SYSTEMU ==========\n");
    printf("Statek: %s\n", stan_statku_na_tekst(stan->stan_statku));
    printf("Mostek: %s\n", kierunek_mostka_na_tekst(stan->kierunek_mostka));
    printf("Rejs: %d/%d\n", stan->aktualny_rejs, stan->maks_rejsow);
    printf("Pasażerowie na statku: %d/%d\n", 
           stan->pasazerow_na_statku, stan->pojemnosc_statku);
    printf("Osoby na mostku: %d/%d\n", 
           stan->pasazerow_na_mostku, stan->pojemnosc_mostka);
    printf("Sygnał1 (wcześniejszy odpływ): %s\n", 
           stan->sygnal_wczesniejszy_odplyw ? "TAK" : "NIE");
    printf("Sygnał2 (zakończenie): %s\n", 
           stan->sygnal_zatrzymaj_operacje ? "TAK" : "NIE");
    printf("==================================\n\n");
    
    pthread_mutex_unlock(&stan->mutex);
}


 //IMPLEMENTACJA KONWERSJI NA TEKST
 

const char* stan_statku_na_tekst(StanStatku stan_statku) {
    switch (stan_statku) {
        case STATEK_ZAMKNIETY:      return "ZAMKNIĘTY";
        case STATEK_ZADOKOWANY:     return "PRZY NABRZEŻU";
        case STATEK_ZALADOWANIE:    return "ZAŁADUNEK";
        case STATEK_W_REJSIE:       return "W REJSIE";
        case STATEK_ROZLADOWANIE:   return "ROZŁADUNEK";
        default:                    return "NIEZNANY";
    }
}

const char* kierunek_mostka_na_tekst(KierunekMostka kierunek) {
    switch (kierunek) {
        case MOSTEK_NIEAKTYWNY:     return "ZAMKNIĘTY";
        case MOSTEK_WCHODZENIE:     return "WCHODZENIE";
        case MOSTEK_SCHODZENIE:     return "WYCHODZENIE";
        default:                    return "NIEZNANY";
    }
}
