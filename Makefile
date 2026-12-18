# --- Variables de Directorios ---
SRC_DIR = src
INCLUDE_DIR = include
BUILD_DIR = build
BIN_DIR = bin

# --- Configuración del Compilador ---
CC = gcc
CFLAGS = -I$(INCLUDE_DIR) -Wall -Wextra -g

# -MMD -MP: gcc escribe un build/*.d por cada objeto con los headers que usa,
# así cambiar un .h recompila solo los .c que lo incluyen
DEPFLAGS = -MMD -MP

# --- Archivos y Rutas ---
# Nombre final del ejecutable
TARGET = $(BIN_DIR)/server

# Todos los .c dentro de src/, también los de subcarpetas (net/, http/, handlers/, server/, util/)
SRCS = $(shell find $(SRC_DIR) -type f -name "*.c")

# Convertimos 'src/http/request.c' en 'build/http/request.o'
OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SRCS))
DEPS = $(OBJS:.o=.d)

# --- Regla Principal (Por defecto) ---
all: $(TARGET)

# --- Fase de Linkeo (Crear el ejecutable) ---
$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	@echo "Enlazando el ejecutable: $@"
	$(CC) $(OBJS) -o $@

# --- Fase de Compilación (Crear los objetos) ---
# Esta regla dice: Para hacer build/%.o, busca src/%.c
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	@echo "Compilando: $<"
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

# --- Tests ---
# Cada tests/test_*.c es un programa con su propio main(). Se enlaza con todos
# los objetos del servidor menos main.o, que tiene el main() del servidor
TEST_DIR = tests
TEST_SRCS = $(wildcard $(TEST_DIR)/test_*.c)
TEST_OBJS = $(patsubst $(TEST_DIR)/%.c, $(BUILD_DIR)/$(TEST_DIR)/%.o, $(TEST_SRCS))
TEST_BINS = $(TEST_OBJS:.o=)
SERVER_OBJS = $(filter-out $(BUILD_DIR)/main.o, $(OBJS))

$(TEST_OBJS): $(BUILD_DIR)/$(TEST_DIR)/%.o: $(TEST_DIR)/%.c
	@mkdir -p $(dir $@)
	@echo "Compilando el test: $<"
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(TEST_BINS): %: %.o $(SERVER_OBJS)
	$(CC) $^ -o $@

# Corre cada test desde la raíz del proyecto, porque las rutas de
# tests/fixtures son relativas a ella. De un test que pasa muestra solo su
# resumen; de uno que falla, todo lo que escribió, logs incluidos. Si alguno
# falla, 'make test' termina con error.
test: $(TEST_BINS)
	@failed=0; \
	for test in $(TEST_BINS); do \
		if ./$$test > $$test.out 2>&1; then \
			tail -n 1 $$test.out; \
		else \
			cat $$test.out; \
			failed=1; \
		fi; \
	done; \
	if [ $$failed = 0 ]; then echo "Todos los tests pasaron"; else echo "Algún test falló"; fi; \
	exit $$failed

# --- Limpieza ---
# Borra solo lo generado: el sitio de ejemplo que vive en bin/ se conserva
clean:
	@echo "Limpiando archivos generados..."
	rm -rf $(BUILD_DIR) $(TARGET)

# .PHONY evita conflictos si existieran archivos llamados 'all', 'clean' o 'test'
.PHONY: all clean test

# Dependencias de headers generadas por -MMD. Va al final para que la
# primera regla del Makefile siga siendo 'all'
-include $(DEPS) $(TEST_OBJS:.o=.d)
