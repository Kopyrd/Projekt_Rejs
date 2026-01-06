/**
passenger.c
Implementacja funkcji pasazera

Pasażer wykonuje następujący cykl:
1. WCHODZENIE: Czeka na załadunek -> wchodzi na mostek -> wchodzi na statek
2. REJS: Czeka na zakończenie rejsu
3. WYCHODZENIE: Schodzi na mostek -> opuszcza mostek
4. Powtarza lub kończy jeśli symulacja zakończona
 */

#define _DEFAULT_SOURCE  // Dla usleep()

#include "passenger.h"
#include "error_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>


 // FUNKCJE POMOCNICZE
 

/**
 Pasażer próbuje wejść na mostek (faza wchodzenia)
 

  1. Czekaj aż kierunek = WCHODZENIE i są miejsca na statku
  2. Zajmij miejsce na mostku (semafor K)
  3. Zwiększ licznik osób na mostku
 
  id - ID pasażera
  stan - Stan współdzielony
  0 jeśli sukces, -1 jeśli symulacja zakończona
 */
static int wejdz_na_mostek_wchodzenie(int id, StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    // Czekaj na możliwość wejścia na mostek 
    while (stan->symulacja_dziala &&
           (stan->kierunek_mostka != MOSTEK_WCHODZENIE ||
            stan->pasazerow_na_statku >= stan->pojemnosc_statku)) {
        
        log_debug("Pasażer %d: czekam na możliwość wejścia (statek: %d/%d, mostek: %s)",
                    id, stan->pasazerow_na_statku, stan->pojemnosc_statku,
                    kierunek_mostka_na_tekst(stan->kierunek_mostka));
        
        pthread_cond_wait(&stan->war_mozna_wchodzic, &stan->mutex);
    }
    
    // Sprawdź czy symulacja nadal działa
    if (!stan->symulacja_dziala) {
        pthread_mutex_unlock(&stan->mutex);
        return -1;
    }
    
    pthread_mutex_unlock(&stan->mutex);
    
    // Zajmij miejsce na mostku (semafor ograniczający do K osób)
    if (sem_wait(&stan->sem_pojemnosc_mostka) != 0) {
        zglos_blad("wejdz_na_mostek_wchodzenie", "Błąd sem_wait na mostku");
        return -1;
    }
    
    // Ponownie sprawdź czy możemy wejść (stan mógł się zmienić)
    pthread_mutex_lock(&stan->mutex);
    
    // Jeśli kierunek się zmienił lub symulacja zakończona - zwolnij semafor
    if (!stan->symulacja_dziala || stan->kierunek_mostka != MOSTEK_WCHODZENIE) {
        pthread_mutex_unlock(&stan->mutex);
        sem_post(&stan->sem_pojemnosc_mostka);
        return -1;
    }
    
    // wejście na mostek
    stan->pasazerow_na_mostku++;
    log_info("Pasażer %d: wchodzę na mostek (mostek: %d/%d)",
               id, stan->pasazerow_na_mostku, stan->pojemnosc_mostka);
    
    pthread_mutex_unlock(&stan->mutex);
    
    return 0;
}

/**
  Pasażer przechodzi przez mostek i wchodzi na statek
 
  1. Symuluj przejście przez mostek (usleep)
  2. Spróbuj zająć miejsce na statku (z timeout)
  3. Jeśli statek pełny i mostek zamknięty - wycofaj się
  4. Zmniejsz licznik osób na mostku
  5. Zwiększ licznik pasażerów na statku
  6. Zwolnij miejsce na mostku (semafor K)
  7. Jeśli mostek pusty - sygnalizuj
 

  0 jeśli sukces, -1 jeśli wycofanie, -2 w przypadku błędu
 */
static int przejdz_mostek_na_statek(int id, StanWspoldzielony* stan) {
    // Symulacja przejścia przez mostek
    usleep(CZAS_PRZEJSCIA_MOSTKA_US);
    
    // Próbuj zająć miejsce na statku z timeout
    struct timespec ts;
    int zajeto_miejsce = 0;
    
    while (!zajeto_miejsce) {
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 100000000;  // 100ms timeout 
        if (ts.tv_nsec >= 1000000000) {
            ts.tv_sec += 1;
            ts.tv_nsec -= 1000000000;
        }
        
        int rc = sem_timedwait(&stan->sem_pojemnosc_statku, &ts);
        
        if (rc == 0) {
            zajeto_miejsce = 1;
        } else if (errno == ETIMEDOUT) {
            // Sprawdź czy możemy kontynuować
            pthread_mutex_lock(&stan->mutex);
            
            // Jeśli mostek zamknięty i statek pełny - wycofaj się
            if (stan->kierunek_mostka != MOSTEK_WCHODZENIE || 
                !stan->symulacja_dziala) {
                
                log_info("Pasażer %d: wycofuję się z mostka (statek pełny)", id);
                stan->pasazerow_na_mostku--;
                
                // Zwolnij miejsce na mostku
                sem_post(&stan->sem_pojemnosc_mostka);
                
                // Sygnalizuj jeśli mostek pusty
                if (stan->pasazerow_na_mostku == 0) {
                    pthread_cond_signal(&stan->war_mostek_pusty);
                }
                
                pthread_mutex_unlock(&stan->mutex);
                return -1;  // Wycofanie
            }
            
            pthread_mutex_unlock(&stan->mutex);
            // Kontynuuj czekanie
        } else {
            zglos_blad("przejdz_mostek_na_statek", "Błąd sem_timedwait na statku");
            return -2;
        }
    }
    
    pthread_mutex_lock(&stan->mutex);
    
    // zejście z mostka, wejście na statek 
    stan->pasazerow_na_mostku--;
    stan->pasazerow_na_statku++;
    
    log_info("Pasażer %d: wszedłem na statek (statek: %d/%d, mostek: %d/%d)",
               id, stan->pasazerow_na_statku, stan->pojemnosc_statku,
               stan->pasazerow_na_mostku, stan->pojemnosc_mostka);
    
    //Zwolnij miejsce na mostku */
    sem_post(&stan->sem_pojemnosc_mostka);
    
    // Sygnalizuj jeśli mostek pusty 
    if (stan->pasazerow_na_mostku == 0) {
        pthread_cond_signal(&stan->war_mostek_pusty);
    }
    
    // Sygnalizuj że jest wolne miejsce do wejścia 
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    
    pthread_mutex_unlock(&stan->mutex);
    
    return 0;
}

/**
  Pasażer czeka na zakończenie rejsu
 
 id ID pasażera
 stan Stan współdzielony
  0 jeśli rejs zakończony, -1 jeśli symulacja przerwana
 */
static int czekaj_na_koniec_rejsu(int id, StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    log_debug("Pasażer %d: czekam na koniec rejsu", id);
    
    /* Czekaj aż statek wróci (stan = ROZLADOWANIE) */
    while (stan->symulacja_dziala &&
           stan->stan_statku != STATEK_ROZLADOWANIE) {
        pthread_cond_wait(&stan->war_koniec_rejsu, &stan->mutex);
    }
    
    if (!stan->symulacja_dziala && stan->stan_statku != STATEK_ROZLADOWANIE) {
        pthread_mutex_unlock(&stan->mutex);
        return -1;
    }
    
    pthread_mutex_unlock(&stan->mutex);
    
    return 0;
}

/**
  Pasażer wchodzi na mostek aby opuścić statek

  1. Czekaj aż kierunek = SCHODZENIE
  2. Zajmij miejsce na mostku (semafor K)
  3. Zmniejsz licznik pasażerów na statku
  4. Zwiększ licznik osób na mostku
  5. Zwolnij miejsce na statku (semafor N)
 
  id ID pasażera
  stan Stan współdzielony
  0 jeśli sukces, -1 w przypadku błędu
 */
static int wejdz_na_mostek_schodzenie(int id, StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    // Czekaj na możliwość wyjścia LUB zakończenie symulacji 
    while (stan->symulacja_dziala && 
           stan->kierunek_mostka != MOSTEK_SCHODZENIE) {
        pthread_cond_wait(&stan->war_mozna_schodzic, &stan->mutex);
    }
    
    // Sprawdź czy symulacja zakończona 
    if (!stan->symulacja_dziala) {
        // Zwolnij miejsce na statku (pasażer "znika") 
        stan->pasazerow_na_statku--;
        sem_post(&stan->sem_pojemnosc_statku);
        log_debug("Pasażer %d: symulacja zakończona, opuszczam statek awaryjnie", id);
        pthread_mutex_unlock(&stan->mutex);
        return -1;
    }
    
    pthread_mutex_unlock(&stan->mutex);
    
    // Zajmij miejsce na mostku 
    if (sem_wait(&stan->sem_pojemnosc_mostka) != 0) {
        zglos_blad("wejdz_na_mostek_schodzenie", "Błąd sem_wait na mostku");
        return -1;
    }
    
    pthread_mutex_lock(&stan->mutex);
    
    // Schodzimy ze statku na mostek 
    stan->pasazerow_na_statku--;
    stan->pasazerow_na_mostku++;
    
    // Zwolnij miejsce na statku 
    sem_post(&stan->sem_pojemnosc_statku);
    
    log_info("Pasażer %d: schodzę ze statku na mostek (statek: %d/%d, mostek: %d/%d)",
               id, stan->pasazerow_na_statku, stan->pojemnosc_statku,
               stan->pasazerow_na_mostku, stan->pojemnosc_mostka);
    
    pthread_mutex_unlock(&stan->mutex);
    
    return 0;
}

/**
 *  Pasażer opuszcza mostek (kończy wychodzenie)
 

  1. Symuluj przejście przez mostek
  2. Zmniejsz licznik osób na mostku
  3. Zwolnij miejsce na mostku (semafor K)
  4. Jeśli mostek i statek puste - sygnalizuj
 
 *  0 jeśli sukces
 */
static int opusc_mostek(int id, StanWspoldzielony* stan) {
    /* Symulacja przejścia przez mostek */
    usleep(CZAS_PRZEJSCIA_MOSTKA_US);
    
    pthread_mutex_lock(&stan->mutex);
    
    stan->pasazerow_na_mostku--;
    
    log_info("Pasażer %d: opuściłem mostek (mostek: %d/%d)",
               id, stan->pasazerow_na_mostku, stan->pojemnosc_mostka);
    
    // Zwolnij miejsce na mostku 
    sem_post(&stan->sem_pojemnosc_mostka);
    
    // Sygnalizuj jeśli mostek i statek puste 
    if (stan->pasazerow_na_mostku == 0) {
        pthread_cond_signal(&stan->war_mostek_pusty);
        
        if (stan->pasazerow_na_statku == 0) {
            log_info("Pasażer %d: ostatni pasażer opuścił statek!", id);
            pthread_cond_signal(&stan->war_statek_pusty);
        }
    }
    
    pthread_mutex_unlock(&stan->mutex);
    
    return 0;
}


//FUNKCJE GLOWNE

void* pasazer(void* arg) {
    ArgumentyPasazera* args = (ArgumentyPasazera*)arg;
    int id = args->id_pasazera;
    StanWspoldzielony* stan = args->stan;
    
    log_info("Pasażer %d: rozpoczynam działanie", id);
    
    // Główna pętla pasażera - może wykonać wiele rejsów 
    while (czy_symulacja_dziala(stan)) {
        
        // FAZA 1: Wchodzenie na mostek 
        if (wejdz_na_mostek_wchodzenie(id, stan) != 0) {
            /* Nie udało się wejść - sprawdź czy symulacja działa */
            if (!czy_symulacja_dziala(stan)) {
                log_debug("Pasażer %d: symulacja zakończona, kończę", id);
                break;
            }
            /* Symulacja działa, ale nie można teraz wejść - spróbuj później */
            log_debug("Pasażer %d: nie mogę wejść na mostek, czekam...", id);
            usleep(100000);  /* 0.1 sekundy przerwy */
            continue;
        }
        
        // FAZA 2: Przejście przez mostek i wejście na statek 
        int wynik_przejscia = przejdz_mostek_na_statek(id, stan);
        if (wynik_przejscia == -1) {
            /* Wycofanie - pasażer nie wszedł na statek, próbuj ponownie */
            log_info("Pasażer %d: wycofałem się, czekam na następną okazję", id);
            usleep(200000);  /* 0.2 sekundy przerwy */
            continue;
        } else if (wynik_przejscia == -2) {
            log_ostrzezenie("Pasażer %d: błąd podczas wchodzenia na statek", id);
            break;
        }
        
        // FAZA 3: Oczekiwanie na rejs i powrót 
        if (czekaj_na_koniec_rejsu(id, stan) != 0) {
            log_debug("Pasażer %d: symulacja zakończona podczas oczekiwania", id);
            // Nadal musimy opuścić statek 
        }
        
        // FAZA 4: Wchodzenie na mostek (wychodzenie ze statku) 
        if (wejdz_na_mostek_schodzenie(id, stan) != 0) {
            log_ostrzezenie("Pasażer %d: błąd podczas schodzenia ze statku", id);
            break;
        }
        
        // FAZA 5: Opuszczenie mostka 
        if (opusc_mostek(id, stan) != 0) {
            log_ostrzezenie("Pasażer %d: błąd podczas opuszczania mostka", id);
            break;
        }
        
        log_info("Pasażer %d: zakończyłem rejs, szukam kolejnego...", id);
        
        /* Krótka przerwa przed następnym rejsem */
        usleep(100000);  /* 0.1 sekundy */
    }
    
    log_info("Pasażer %d: kończę działanie", id);
    
    return NULL;
}

ArgumentyPasazera* argumenty_pasazera_utworz(int id_pasazera, StanWspoldzielony* stan) {
    ArgumentyPasazera* args = (ArgumentyPasazera*)malloc(sizeof(ArgumentyPasazera));
    if (args == NULL) {
        zglos_blad("argumenty_pasazera_utworz", "Nie można zaalokować pamięci");
        return NULL;
    }
    
    args->id_pasazera = id_pasazera;
    args->stan = stan;
    
    return args;
}

void argumenty_pasazera_zniszcz(ArgumentyPasazera* args) {
    if (args != NULL) {
        free(args);
    }
}
