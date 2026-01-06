// Makefile projektu "TEMAT 1: REJS


# Kompilator i flagi
CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c11 -D_POSIX_C_SOURCE=200809L
LDFLAGS = -pthread

# Nazwa programu
TARGET = ship_simulation
TEST_TARGET = test_suite

# Pliki źródłowe
SOURCES = main.c \
          error_handler.c \
          shared_state.c \
          passenger.c \
          ship_captain.c \
          port_captain.c

# Pliki nagłówkowe
HEADERS = config.h \
          error_handler.h \
          shared_state.h \
          passenger.h \
          ship_captain.h \
          port_captain.h

# Pliki obiektowe
OBJECTS = $(SOURCES:.c=.o)

# ==============================================================================
# Reguły główne
# ==============================================================================

# Domyślna reguła - kompilacja z optymalizacją
all: CFLAGS += -O2
all: $(TARGET)

# Kompilacja z debugowaniem
debug: CFLAGS += -g -DDEBUG -O0
debug: $(TARGET)

# Kompilacja z ThreadSanitizer dla testów
tsan: CFLAGS += -fsanitize=thread -g -O1
tsan: LDFLAGS += -fsanitize=thread
tsan: $(TARGET)

# Kompilacja testów z ThreadSanitizer
tests-tsan: CFLAGS += -fsanitize=thread -g -O1
tests-tsan: LDFLAGS += -fsanitize=thread
tests-tsan: $(TEST_TARGET)

# Kompilacja testów
tests: CFLAGS += -g -DDEBUG -O0
tests: $(TEST_TARGET)

# Linkowanie programu
$(TARGET): $(OBJECTS)
	@echo "Linkowanie programu..."
	$(CC) $(OBJECTS) -o $(TARGET) $(LDFLAGS)
	@echo "Kompilacja zakończona: $(TARGET)"

# Linkowanie testów
$(TEST_TARGET): test_suite.o $(filter-out main.o, $(OBJECTS))
	@echo "Linkowanie testów..."
	$(CC) test_suite.o $(filter-out main.o, $(OBJECTS)) -o $(TEST_TARGET) $(LDFLAGS)
	@echo "Kompilacja testów zakończona: $(TEST_TARGET)"

# Kompilacja plików źródłowych
%.o: %.c $(HEADERS)
	@echo "Kompilacja: $<"
	$(CC) $(CFLAGS) -c $< -o $@

# ==============================================================================
# Reguły czyszczenia
# ==============================================================================

# Usuń pliki obiektowe i test_suite.o
clean:
	@echo "Usuwanie plików obiektowych..."
	rm -f $(OBJECTS) test_suite.o

# Usuń wszystko (programy i pliki obiektowe)
distclean: clean
	@echo "Usuwanie programów..."
	rm -f $(TARGET) $(TEST_TARGET)

# ==============================================================================
# Reguły pomocnicze
# ==============================================================================

# Uruchomienie programu z domyślnymi parametrami
run: $(TARGET)
	./$(TARGET)

# Uruchomienie programu w trybie debug
run-debug: debug
	DEBUG=1 ./$(TARGET)


# Uruchomienie szybkiego testu
run-quick: $(TARGET)
	./$(TARGET) -n 5 -k 2 -t1 5 -t2 3 -r 2 -p 8

# Uruchomienie testów
run-tests: tests
	./$(TEST_TARGET)

# Uruchomienie testów z ThreadSanitizer
run-tests-tsan: tests-tsan
	@echo "Uruchamianie testów z ThreadSanitizer..."
	./$(TEST_TARGET)

# Wyświetlenie pomocy programu
help: $(TARGET)
	./$(TARGET) -h


# ==============================================================================
# Informacje
# ==============================================================================

# Wyświetlenie informacji o projekcie
info:
	@echo "============================================================"
	@echo "║        REJS: SYMULACJA STATKU PASAŻERSKIEGO              ║"
	@echo "============================================================"
	
	@echo ""
	@echo "Pliki źródłowe: $(SOURCES)"
	@echo "Pliki nagłówkowe: $(HEADERS)"
	@echo "Program wynikowy: $(TARGET)"
	@echo ""
	@echo "Dostępne cele:"
	@echo "  make all           - kompilacja z optymalizacją"
	@echo "  make clean      - usuń pliki obiektowe"
	@echo "  make distclean  - usuń wszystko"
	@echo "  make run        - uruchom program"
	@echo "  make run-quick  - szybkie uruchomienie programu"
	@echo "  make help       - wyświetl pomoc"
	@echo "  make info       - wyświetl informacje"
	@echo "  make run-test   - uruchom testy"
	@echo "  make run-tests-tsan - uruchom testy z ThreadSanitizer"



# Deklaracje PHONY
.PHONY: all debug tsan tests tests-tsan clean distclean run run-debug run-demo run-quick run-tests run-tests-tsan help check format info

