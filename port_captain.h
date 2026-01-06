/**
 *  port_captain.h
 *  Moduł procedury KapitanPortu
 * 
 * Kapitan portu może wysyłać sygnały do kapitana statku:
 * - Sygnał1: Wcześniejszy odpływ (statek wypływa przed upływem T1)
 * - Sygnał2: Zakończenie rejsów (statek kończy działalność)
 * 
 * Kapitan portu odczytuje polecenia z konsoli (stdin).
 */

#ifndef PORT_CAPTAIN_H
#define PORT_CAPTAIN_H

#include "shared_state.h"

/**
 *  Argumenty przekazywane do wątku kapitana portu
 */
typedef struct {
    StanWspoldzielony* stan;    /**< Wskaźnik do stanu współdzielonego */
} ArgumentyKapitanaPortu;

/**
 *  Funkcja wątku kapitana portu
 * 
 * Odczytuje polecenia z konsoli i wysyła sygnały do kapitana statku:
 * - '1' - Sygnał1 (wcześniejszy odpływ)
 * - '2' - Sygnał2 (zakończenie rejsów)
 * - 's' - Wyświetl stan systemu
 * - 'q' - Wyjdź (równoważne sygnałowi 2)
 * 
 *  arg Wskaźnik do struktury ArgumentyKapitanaPortu
 *  NULL
 */
void* kapitan_portu(void* arg);

/**
 *  Tworzy argumenty dla wątku kapitana portu
 * 
 *  stan Wskaźnik do stanu współdzielonego
 *  Wskaźnik do utworzonych argumentów lub NULL w przypadku błędu
 */
ArgumentyKapitanaPortu* argumenty_kapitana_portu_utworz(StanWspoldzielony* stan);

/**
 *  Zwalnia argumenty wątku kapitana portu
 * 
 *  args Wskaźnik do argumentów do zwolnienia
 */
void argumenty_kapitana_portu_zniszcz(ArgumentyKapitanaPortu* args);

/**
 *  Wyświetla pomoc dla kapitana portu
 */
void kapitan_portu_wyswietl_pomoc(void);

#endif /* PORT_CAPTAIN_H */
