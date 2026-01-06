/**
 * error_handler.h
 * Moduł obsługi błędów i wyjątków
 * 
 * Definiuje własne funkcje do zgłaszania i obsługi błędów,
 * wykorzystując perror() i errno
 */

#ifndef ERROR_HANDLER_H
#define ERROR_HANDLER_H

#include "config.h"

/**
 * Inicjalizuje moduł obsługi błędów
 * Ustawia handlery sygnałów i przygotowuje system logowania.
 */
void obsluga_bledow_init(void);

/**
 * Zgłasza błąd systemowy z użyciem perror
 * Wyświetla komunikat błędu wraz z opisem errno.
 * 
 * nazwa_funkcji - nazwa funkcji, w której wystąpił błąd
 * komunikat - dodatkowy opis błędu
 */
void zglos_blad(const char* nazwa_funkcji, const char* komunikat);

/**
 * Zgłasza błąd krytyczny i kończy program
 * Wyświetla komunikat błędu, zwalnia zasoby i kończy program.
 * 
 *  nazwa_funkcji -  Nazwa funkcji, w której wystąpił błąd
 *  komunikat -  Opis błędu
 *  kod_bledu - Kod błędu do zwrócenia
 */
void blad_krytyczny(const char* nazwa_funkcji, const char* komunikat, KodBledu kod_bledu);

/**
 *  Waliduje parametr liczbowy w zakresie
 * 
 *  wartosc Wartość do sprawdzenia
 *  min_wart Minimalna dozwolona wartość
 *  maks_wart Maksymalna dozwolona wartość
 *  nazwa_param Nazwa parametru (do komunikatu błędu)
 *  0 jeśli poprawny, -1 jeśli niepoprawny
 */
int sprawdz_zakres(int wartosc, int min_wart, int maks_wart, const char* nazwa_param);

/**
 *  Waliduje wszystkie parametry symulacji
 * 
 * Sprawdza poprawność N, K, T1, T2, R i liczby pasażerów.
 * 
 *  pojemnosc_statku -  Pojemność statku (N)
 *  pojemnosc_mostka - Pojemność mostka (K)
 *  czas_zaladunku -  Czas załadunku (T1)
 *  czas_rejsu -  Czas rejsu (T2)
 *  maks_rejsow -  Maksymalna liczba rejsów (R)
 *  liczba_pasazerow - Liczba pasażerów
 *  0 jeśli wszystkie parametry poprawne, -1 w przeciwnym razie
 */
int sprawdz_parametry_symulacji(int pojemnosc_statku, int pojemnosc_mostka,
                                 int czas_zaladunku, int czas_rejsu,
                                 int maks_rejsow, int liczba_pasazerow);

/**
 *  Wyświetla informację diagnostyczną
 */
void log_info(const char* format, ...);

/**
 *  Wyświetla ostrzeżenie
 */
void log_ostrzezenie(const char* format, ...);

/**
 *  Wyświetla komunikat debugowania (tylko w trybie DEBUG)
 */
void log_debug(const char* format, ...);

/**
 *  Wypisuje blok tekstu atomowo (synchronizowany z innymi logami)
 *  Używane do wypisywania wieloliniowych paneli/menu bez przerywania przez inne logi.
 * 
 *  tekst - Tekst do wypisania
 */
void log_blok(const char* tekst);

#endif /* ERROR_HANDLER_H */
