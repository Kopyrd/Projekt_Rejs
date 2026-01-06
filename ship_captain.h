/**
   ship_captain.h
   Moduł procedury KapitanStatku
  
 Kapitan statku zarządza cyklem rejsów:
 1. Otwiera załadunek (mostek w kierunku WCHODZENIE)
 2. Czeka czas T1 lub na sygnał1 (wcześniejszy odpływ)
 3. Zamyka mostek i czeka aż będzie pusty
 4. Wypływa w rejs (czas T2)
 5. Wraca i otwiera rozładunek (mostek w kierunku SCHODZENIE)
 6. Czeka aż statek będzie pusty
 7. Powtarza do R rejsów lub do sygnału2
 */

#ifndef SHIP_CAPTAIN_H
#define SHIP_CAPTAIN_H

#include "shared_state.h"


  //Argumenty przekazywane do wątku kapitana statku

typedef struct {
    StanWspoldzielony* stan;    
} ArgumentyKapitanaStatku;

/**
Funkcja wątku kapitana statku
 
 Implementuje pełny cykl zarządzania rejsami:
  - Kontrola załadunku i rozładunku
  - Obsługa sygnałów od kapitana portu
  - Przestrzeganie limitów (R rejsów)
  
  arg - wskaźnik do struktury ArgumentyKapitanaStatku
  NULL
 */
void* kapitan_statku(void* arg);


  // Tworzy argumenty dla wątku kapitana statku
ArgumentyKapitanaStatku* argumenty_kapitana_statku_utworz(StanWspoldzielony* stan);

/**
 Zwalnia argumenty wątku kapitana statku
 
 args - Wskaźnik do argumentów do zwolnienia
 */
void argumenty_kapitana_statku_zniszcz(ArgumentyKapitanaStatku* args);

#endif /* SHIP_CAPTAIN_H */
