/**
   passenger.h
   Moduł procedury Pasażer
  
Definiuje strukturę argumentów i funkcję wątku pasażera.

 Algorytm pasażera:
 1. Czekaj na możliwość wejścia (kierunek=WCHODZENIE, miejsca na statku)
 2. Zajmij miejsce na mostku (max K osób)
 3. Przejdź przez mostek
 4. Zajmij miejsce na statku
 5. Zwolnij mostek
 6. Czekaj na koniec rejsu
 7. Zajmij miejsce na mostku (wychodzenie)
 8. Opuść statek
 9. Zwolnij mostek
 10. Powtórz lub zakończ
 */

#ifndef PASSENGER_H
#define PASSENGER_H

#include "shared_state.h"

/**
 *  Argumenty przekazywane do wątku pasażera
 */
typedef struct {
    int id_pasazera;                
    StanWspoldzielony* stan;        
} ArgumentyPasazera;

/**
Funkcja wątku pasażera
  
Implementuje:
 - Wchodzenie na statek przez mostek
 - Oczekiwanie na rejs
 - Schodzenie ze statku przez mostek
 
 Pasażer może wykonać wiele rejsów jeśli symulacja trwa.
 
arg - Wskaźnik do struktury ArgumentyPasazera
 
 */
void* pasazer(void* arg);

/**
 Tworzy argumenty dla wątku pasażera
  
Alokuje i inicjalizuje strukturę ArgumentyPasazera.
Zwraca wskaźnik do utworzonych argumentów lub NULL w przypadku błędu
 */
ArgumentyPasazera* argumenty_pasazera_utworz(int id_pasazera, StanWspoldzielony* stan);


//Zwalnia argumenty wątku pasażera

void argumenty_pasazera_zniszcz(ArgumentyPasazera* args);

#endif /* PASSENGER_H */
