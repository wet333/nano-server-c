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

# Todos los .c dentro de src/, también los de subcarpetas (net/, http/, handlers/)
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

# --- Limpieza ---
# Borra solo lo generado: el sitio de ejemplo que vive en bin/ se conserva
clean:
	@echo "Limpiando archivos generados..."
	rm -rf $(BUILD_DIR) $(TARGET)

# .PHONY evita conflictos si existieran archivos llamados 'clean' o 'all'
.PHONY: all clean

# Dependencias de headers generadas por -MMD. Va al final para que la
# primera regla del Makefile siga siendo 'all'
-include $(DEPS)
