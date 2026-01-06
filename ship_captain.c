/**
ship_captain.c
Implementacja procedury KapitanStatku
 
Kapitan statku kontroluje cykl rejsów:
- Załadunek pasażerów (czas T1)
- Rejs (czas T2)
- Rozładunek pasażerów
- Obsługa sygnałów od kapitana portu
 */

#include "ship_captain.h"
#include "error_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>


 // FUNKCJE POMOCNICZE
 

/**
  Rozpoczyna fazę załadunku pasażerów
 
1. Ustaw stan statku na ZADOKOWANY/ZALADOWANIE
2. Ustaw kierunek mostka na WCHODZENIE
3. Sygnalizuj pasażerom że mogą wchodzić

 */
static void rozpocznij_zaladowanie(StanWspoldzielony* stan, int numer_rejsu) {
    pthread_mutex_lock(&stan->mutex);
    
    stan->stan_statku = STATEK_ZALADOWANIE;
    stan->kierunek_mostka = MOSTEK_WCHODZENIE;
    stan->aktualny_rejs = numer_rejsu;
    stan->sygnal_wczesniejszy_odplyw = 0;  // Reset flagi
    
    log_info("========================================");
    log_info("KAPITAN: Rejs %d/%d - ROZPOCZYNAM ZAŁADUNEK", 
               numer_rejsu, stan->maks_rejsow);
    log_info("KAPITAN: Czas załadunku: %d sekund", stan->czas_zaladunku);
    log_info("========================================");
    
    // Obudź wszystkich oczekujących pasażerów
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_poczatek_zaladunku);
    
    pthread_mutex_unlock(&stan->mutex);
}

/**
Czeka na zakończenie załadunku (czas T1) lub sygnał wcześniejszego odpłynięcia

1. Oblicz czas końca załadunku (teraz + T1)
2. Czekaj z timeoutem na sygnał od kapitana portu
3. Zwróć 1 jeśli otrzymano sygnał2 (zakończenie), 0 w przeciwnym razie
 
1 jeśli otrzymano sygnał zakończenia, 0 jeśli normalny przebieg
 */
static int czekaj_na_czas_zaladunku(StanWspoldzielony* stan) {
    struct timespec timeout;
    clock_gettime(CLOCK_REALTIME, &timeout);
    timeout.tv_sec += stan->czas_zaladunku;
    
    pthread_mutex_lock(&stan->mutex);
    
    while (!stan->sygnal_wczesniejszy_odplyw && !stan->sygnal_zatrzymaj_operacje) {
        int rc = pthread_cond_timedwait(&stan->war_sygnal_kapitana, 
                                        &stan->mutex, &timeout);
        if (rc == ETIMEDOUT) {
            log_info("KAPITAN: Czas załadunku (T1) minął");
            break;
        } else if (rc == 0) {
            if (stan->sygnal_wczesniejszy_odplyw) {
                log_info("KAPITAN: Otrzymano SYGNAŁ1 - wcześniejszy odpływ!");
            }
            if (stan->sygnal_zatrzymaj_operacje) {
                log_info("KAPITAN: Otrzymano SYGNAŁ2 - zakończenie operacji!");
            }
            break;
        }
    }
    
    int zatrzymaj = stan->sygnal_zatrzymaj_operacje;
    
    pthread_mutex_unlock(&stan->mutex);
    
    return zatrzymaj;
}

/**
Zamyka mostek i czeka aż będzie pusty przed odpłynięciem
  
    1. Zablokuj wchodzenie (kierunek = NIEAKTYWNY)
    2. Czekaj aż pasazerow_na_mostku == 0
 */
static void zamknij_mostek_i_czekaj(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    log_info("KAPITAN: Zamykam mostek, czekam aż będzie pusty...");
    
    // Zablokuj nowe wejścia
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    
    // Czekaj aż mostek będzie pusty
    while (stan->pasazerow_na_mostku > 0) {
        log_debug("KAPITAN: Na mostku wciąż %d osób, czekam...", 
                    stan->pasazerow_na_mostku);
        pthread_cond_wait(&stan->war_mostek_pusty, &stan->mutex);
    }
    
    log_info("KAPITAN: Mostek pusty, gotowy do odpłynięcia");
    
    pthread_mutex_unlock(&stan->mutex);
}

/**
 *  Wykonuje ewakuację pasażerów (przy sygnale2 podczas załadunku)
 *  stan Stan współdzielony
 */

static void ewakuuj_pasazerow(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    log_info("KAPITAN: EWAKUACJA - pasażerowie opuszczają statek!");
    
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    
    // Obudź pasażerów do wyjścia
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    
    // Czekaj aż statek będzie pusty
    while (stan->pasazerow_na_statku > 0 || stan->pasazerow_na_mostku > 0) {
        pthread_cond_wait(&stan->war_statek_pusty, &stan->mutex);
    }
    
    log_info("KAPITAN: Ewakuacja zakończona, statek pusty");
    
    pthread_mutex_unlock(&stan->mutex);
}


  //  Statek wypływa w rejs

static void wyplyniecie(StanWspoldzielony* stan, int numer_rejsu) {
    pthread_mutex_lock(&stan->mutex);
    
    stan->stan_statku = STATEK_W_REJSIE;
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    stan->pasazerow_do_rozladunku = stan->pasazerow_na_statku;
    
    log_info("========================================");
    log_info("KAPITAN: Rejs %d - STATEK WYPŁYWA!", numer_rejsu);
    log_info("KAPITAN: Pasażerów na pokładzie: %d", stan->pasazerow_na_statku);
    log_info("KAPITAN: Czas rejsu: %d sekund", stan->czas_rejsu);
    log_info("========================================");
    
    pthread_mutex_unlock(&stan->mutex);
}

/**
 Symuluje rejs (czeka czas T2)
 
 Podczas rejsu sprawdza sygnał2 - jeśli otrzymany, kończy rejs normalnie.
 1 jeśli otrzymano sygnał2, 0 w przeciwnym razie
 */
static int wykonaj_rejs(StanWspoldzielony* stan) {
    int zatrzymaj_po = 0;
    
    // Rejs trwa T2 sekund 
    for (int i = 0; i < stan->czas_rejsu; i++) {
        sleep(1);
        
        pthread_mutex_lock(&stan->mutex);
        if (stan->sygnal_zatrzymaj_operacje) {
            log_info("KAPITAN: Otrzymano SYGNAŁ2 podczas rejsu - kończę normalnie");
            zatrzymaj_po = 1;
        }
        pthread_mutex_unlock(&stan->mutex);
    }
    
    log_info("KAPITAN: Statek wraca do portu...");
    
    return zatrzymaj_po;
}

  //  Rozpoczyna rozładunek pasażerów po rejsie

static void rozpocznij_rozladowanie(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    log_info("=============================================");
    log_info("KAPITAN: STATEK W PORCIE - ROZPOCZYNAM ROZŁADUNEK");
    log_info("KAPITAN: Pasażerów do wyładowania: %d", stan->pasazerow_na_statku);
    log_info("=============================================");
    
    stan->stan_statku = STATEK_ROZLADOWANIE;
    stan->kierunek_mostka = MOSTEK_SCHODZENIE;
    
    // Obudź pasażerów do wyjścia
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    
    pthread_mutex_unlock(&stan->mutex);
}


  //  Czeka aż wszyscy pasażerowie opuszcza statek


static void czekaj_na_rozladowanie(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    while (stan->pasazerow_na_statku > 0 || stan->pasazerow_na_mostku > 0) {
        log_debug("KAPITAN: Czekam na rozładunek (statek: %d, mostek: %d)",
                    stan->pasazerow_na_statku, stan->pasazerow_na_mostku);
        pthread_cond_wait(&stan->war_statek_pusty, &stan->mutex);
    }
    
    log_info("KAPITAN: Wszyscy pasażerowie opuścili statek");
    
    pthread_mutex_unlock(&stan->mutex);
}

/**
 Kończy działalność statku
 powod -  Powód zakończenia
 */
static void zakoncz_operacje(StanWspoldzielony* stan, const char* powod) {
    pthread_mutex_lock(&stan->mutex);
    
    log_info("=============================================");
    log_info("KAPITAN: KONIEC DZIAŁALNOŚCI");
    log_info("KAPITAN: Powód: %s", powod);
    log_info("KAPITAN: Wykonano rejsów: %d", stan->aktualny_rejs);
    log_info("=============================================");
    
    stan->stan_statku = STATEK_ZAMKNIETY;
    stan->kierunek_mostka = MOSTEK_NIEAKTYWNY;
    stan->symulacja_dziala = 0;
    
    /* Obudź wszystkie oczekujące wątki */
    pthread_cond_broadcast(&stan->war_mozna_wchodzic);
    pthread_cond_broadcast(&stan->war_mozna_schodzic);
    pthread_cond_broadcast(&stan->war_koniec_rejsu);
    pthread_cond_broadcast(&stan->war_poczatek_zaladunku);
    pthread_cond_broadcast(&stan->war_statek_pusty);
    pthread_cond_broadcast(&stan->war_mostek_pusty);
    
    pthread_mutex_unlock(&stan->mutex);
}


  //  FUNKCJE GLOWNE
 

void* kapitan_statku(void* arg) {
    ArgumentyKapitanaStatku* args = (ArgumentyKapitanaStatku*)arg;
    StanWspoldzielony* stan = args->stan;
    
    log_info("KAPITAN STATKU: Rozpoczynam służbę");
    log_info("KAPITAN STATKU: Zaplanowano %d rejsów", stan->maks_rejsow);
    
     //Główna pętla rejsów
    for (int rejs = 1; rejs <= stan->maks_rejsow; rejs++) {
        
        // FAZA 1: Załadunek 
        rozpocznij_zaladowanie(stan, rejs);
        
        // FAZA 2: Czekaj T1 lub na sygnał 
        int zatrzymaj_teraz = czekaj_na_czas_zaladunku(stan);
        
        // dzialanie jeżeli został podany sygnał2 podczas załadunku
        if (zatrzymaj_teraz) {
            // Ewakuuj pasażerów i zakończ
            ewakuuj_pasazerow(stan);
            zakoncz_operacje(stan, "Otrzymano sygnał zakończenia (podczas załadunku)");
            return NULL;
        }
        
        // FAZA 3: Zamknij mostek przed odpłynięciem 
        zamknij_mostek_i_czekaj(stan);
        
        // Sprawdź ponownie sygnał2 po zamknięciu mostka 
        pthread_mutex_lock(&stan->mutex);
        int sprawdz_zatrzymanie = stan->sygnal_zatrzymaj_operacje;
        int pasazerow = stan->pasazerow_na_statku;
        pthread_mutex_unlock(&stan->mutex);
        
        if (sprawdz_zatrzymanie) {
            zakoncz_operacje(stan, "Otrzymano sygnał zakończenia (przed odpłynięciem)");
            return NULL;
        }
        
        // Jeśli statek pusty, poczekaj chwilę i kontynuuj 
        if (pasazerow == 0) {
            log_ostrzezenie("KAPITAN: Brak pasażerów, statek nie wypływa w ten rejs");
            continue;
        }
        
        //FAZA 4: Wypłyń w rejs 
        wyplyniecie(stan, rejs);
        
        // FAZA 5: Rejs (czas T2) 
        int zatrzymaj_po_rejsie = wykonaj_rejs(stan);
        
        // FAZA 6: Rozładunek 
        rozpocznij_rozladowanie(stan);
        czekaj_na_rozladowanie(stan);
        
        // Sprawdź czy to był ostatni rejs 
        if (zatrzymaj_po_rejsie) {
            zakoncz_operacje(stan, "Otrzymano sygnał zakończenia (po rejsie)");
            return NULL;
        }
        
        // Krótka przerwa przed kolejnym rejsem 
        log_info("KAPITAN: Przerwa przed kolejnym rejsem...");
        sleep(1);
    }
    
    // Wykonano wszystkie zaplanowane rejsy 
    zakoncz_operacje(stan, "Wykonano wszystkie zaplanowane rejsy");
    
    return NULL;
}

ArgumentyKapitanaStatku* argumenty_kapitana_statku_utworz(StanWspoldzielony* stan) {
    ArgumentyKapitanaStatku* args = (ArgumentyKapitanaStatku*)malloc(sizeof(ArgumentyKapitanaStatku));
    if (args == NULL) {
        zglos_blad("argumenty_kapitana_statku_utworz", "Nie można zaalokować pamięci");
        return NULL;
    }
    
    args->stan = stan;
    
    return args;
}

void argumenty_kapitana_statku_zniszcz(ArgumentyKapitanaStatku* args) {
    if (args != NULL) {
        free(args);
    }
}
