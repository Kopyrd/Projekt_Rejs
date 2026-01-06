/**
 *  port_captain.c
 *  Implementacja procedury KapitanPortu
 * 
 * Kapitan portu jest wątkiem interaktywnym, który:
 * - Odczytuje polecenia z konsoli (stdin)
 * - Wysyła sygnały do kapitana statku
 * - Może wyświetlić stan systemu
 */

#define _DEFAULT_SOURCE  // Dla usleep() i isatty()

#include "port_captain.h"
#include "error_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <poll.h>

/*============================================================================
 * FUNKCJE POMOCNICZE
 *============================================================================*/

/**
 *  Wysyła sygnał1 (wcześniejszy odpływ) do kapitana statku
 * 
 * Pseudokod:
 *   1. Zablokuj mutex
 *   2. Ustaw flagę sygnal_wczesniejszy_odplyw
 *   3. Sygnalizuj zmienną warunkową war_sygnal_kapitana
 *   4. Odblokuj mutex
 * 
 *  stan Stan współdzielony
 */
static void wyslij_sygnal1(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    if (stan->stan_statku == STATEK_ZALADOWANIE) {
        stan->sygnal_wczesniejszy_odplyw = 1;
        pthread_cond_signal(&stan->war_sygnal_kapitana);
        log_info("KAPITAN PORTU: >>> SYGNAŁ1 WYSŁANY - Wcześniejszy odpływ! <<<");
    } else {
        log_ostrzezenie("KAPITAN PORTU: Sygnał1 ignorowany - statek nie jest w trakcie załadunku");
        log_info("KAPITAN PORTU: Aktualny stan statku: %s", 
                   stan_statku_na_tekst(stan->stan_statku));
    }
    
    pthread_mutex_unlock(&stan->mutex);
}

/**
 *  Wysyła sygnał2 (zakończenie rejsów) do kapitana statku
 * 
 * Pseudokod:
 *   1. Zablokuj mutex
 *   2. Ustaw flagę sygnal_zatrzymaj_operacje
 *   3. Sygnalizuj zmienną warunkową war_sygnal_kapitana
 *   4. Odblokuj mutex
 * 
 *  stan Stan współdzielony
 */
static void wyslij_sygnal2(StanWspoldzielony* stan) {
    pthread_mutex_lock(&stan->mutex);
    
    if (stan->stan_statku != STATEK_ZAMKNIETY) {
        stan->sygnal_zatrzymaj_operacje = 1;
        pthread_cond_signal(&stan->war_sygnal_kapitana);
        log_info("KAPITAN PORTU: >>> SYGNAŁ2 WYSŁANY - Zakończenie rejsów! <<<");
        
        if (stan->stan_statku == STATEK_W_REJSIE) {
            log_info("KAPITAN PORTU: Statek w rejsie - zakończy rejs normalnie");
        } else if (stan->stan_statku == STATEK_ZALADOWANIE) {
            log_info("KAPITAN PORTU: Statek przy nabrzeżu - pasażerowie będą ewakuowani");
        }
    } else {
        log_ostrzezenie("KAPITAN PORTU: Sygnał2 ignorowany - statek już zamknięty");
    }
    
    pthread_mutex_unlock(&stan->mutex);
}

/*============================================================================
 * IMPLEMENTACJA FUNKCJI PUBLICZNYCH
 *============================================================================*/

void kapitan_portu_wyswietl_pomoc(void) {
    log_blok(
        "\n"
        "============================================================\n"
        "║              PANEL KONTROLNY KAPITANA PORTU              ║\n"
        "============================================================\n"
        "|  Dostępne komendy:                                       |\n"
        "|                                                          |\n"
        "|  [1] - SYGNAŁ1: Wcześniejszy odpływ statku               |\n"
        "|        (statek wypływa przed upływem czasu T1)           |\n"
        "|                                                          |\n"
        "|  [2] - SYGNAŁ2: Zakończenie rejsów                       |\n"
        "|        (podczas załadunku: ewakuacja, podczas rejsu:     |\n"
        "|         zakończenie po powrocie)                         |\n"
        "|                                                          |\n"
        "|  [s] - Wyświetl aktualny stan systemu                    |\n"
        "|  [h] - Wyświetl pomoc                                    |\n"
        "|  [q] - Zakończ symulację (równoważne z SYGNAŁ2)          |\n"
        "============================================================\n"
        "\n"
        "Wprowadź komendę: "
    );
}

void* kapitan_portu(void* arg) {
    ArgumentyKapitanaPortu* args = (ArgumentyKapitanaPortu*)arg;
    StanWspoldzielony* stan = args->stan;
    
    log_info("KAPITAN PORTU: Rozpoczynam służbę");
    
    // Sprawdź czy stdin jest terminalem (tryb interaktywny)
    int interaktywny = isatty(STDIN_FILENO);
    
    if (interaktywny) {
        // Wyświetl pomoc na początku
        kapitan_portu_wyswietl_pomoc();
    } else {
        log_info("KAPITAN PORTU: Tryb nieinteraktywny - oczekuję na zakończenie symulacji");
    }
    
    // Przygotuj polling na stdin
    struct pollfd fds[1];
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    
    // Główna pętla odczytu poleceń
    while (czy_symulacja_dziala(stan)) {
        // Sprawdź czy są dane do odczytu (timeout 500ms)
        int ret = poll(fds, 1, 500);
        
        if (ret < 0) {
            // W trybie nieinteraktywnym błąd poll jest normalny
            if (!interaktywny) {
                // Tylko czekaj na zakończenie symulacji
                usleep(500000);
                continue;
            }
            zglos_blad("kapitan_portu", "Błąd poll()");
            break;
        }
        
        if (ret == 0) {
            /* Timeout - sprawdź czy otrzymano SIGINT */
            if (stan->sigint_otrzymany) {
                log_info("KAPITAN PORTU: Otrzymano sygnał SIGINT - kończenie symulacji...");
                wyslij_sygnal2(stan);
                
                /* Obudź wszystkie wątki */
                pthread_mutex_lock(&stan->mutex);
                pthread_cond_broadcast(&stan->war_poczatek_zaladunku);
                pthread_cond_broadcast(&stan->war_mostek_pusty);
                pthread_cond_broadcast(&stan->war_statek_pusty);
                pthread_mutex_unlock(&stan->mutex);
                break;
            }
            continue;
        }
        
        if (fds[0].revents & POLLIN) {
            char cmd;
            ssize_t odczytano = read(STDIN_FILENO, &cmd, 1);
            if (odczytano <= 0) {
                if (!interaktywny) {
                    /* W trybie nieinteraktywnym koniec stdin jest normalny */
                    usleep(500000);
                    continue;
                }
                break;
            }
            
            /* Ignoruj białe znaki */
            if (isspace(cmd)) {
                continue;
            }
            
            switch (cmd) {
                case '1':
                    /* Sygnał1 - wcześniejszy odpływ */
                    wyslij_sygnal1(stan);
                    break;
                    
                case '2':
                    /* Sygnał2 - zakończenie rejsów */
                    wyslij_sygnal2(stan);
                    break;
                    
                case 's':
                case 'S':
                    /* Wyświetl stan systemu */
                    wyswietl_stan(stan);
                    break;
                    
                case 'h':
                case 'H':
                case '?':
                    /* Pomoc */
                    kapitan_portu_wyswietl_pomoc();
                    break;
                    
                case 'q':
                case 'Q':
                    /* Wyjście (równoważne sygnałowi 2) */
                    log_info("KAPITAN PORTU: Otrzymano polecenie zakończenia");
                    wyslij_sygnal2(stan);
                    break;
                    
                default:
                    if (interaktywny) {
                        printf("Nieznana komenda '%c'. Wpisz 'h' aby wyświetlić pomoc.\n", cmd);
                    }
                    break;
            }
            
            /* Prompt dla następnej komendy */
            if (interaktywny && czy_symulacja_dziala(stan)) {
                printf("\nWprowadź komendę: ");
                fflush(stdout);
            }
        }
    }
    
    log_info("KAPITAN PORTU: Kończę służbę");
    
    return NULL;
}

ArgumentyKapitanaPortu* argumenty_kapitana_portu_utworz(StanWspoldzielony* stan) {
    ArgumentyKapitanaPortu* args = (ArgumentyKapitanaPortu*)malloc(sizeof(ArgumentyKapitanaPortu));
    if (args == NULL) {
        zglos_blad("argumenty_kapitana_portu_utworz", "Nie można zaalokować pamięci");
        return NULL;
    }
    
    args->stan = stan;
    
    return args;
}

void argumenty_kapitana_portu_zniszcz(ArgumentyKapitanaPortu* args) {
    if (args != NULL) {
        free(args);
    }
}
