CC = gcc
# -MMD -MP: gcc escribe un .d por cada objeto con los headers que usa, así
# cambiar un .h recompila solo los .c que lo incluyen
CFLAGS = -Iinclude -Wall -Wextra -g -MMD -MP

TARGET = bin/server
# 'src/http/request.c' se compila en 'build/src/http/request.o'
OBJS = $(patsubst %.c, build/%.o, $(shell find src -name "*.c"))
# Cada tests/test_*.c es un programa con su propio main()
TESTS = $(patsubst %.c, build/%, $(wildcard tests/test_*.c))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $^ -o $@

build/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

# Un test se enlaza con todo el servidor menos main.o, que tiene otro main()
$(TESTS): %: %.o $(filter-out build/src/main.o, $(OBJS))
	$(CC) $^ -o $@

# Corre los tests desde la raíz del proyecto, porque sus rutas son relativas a
# ella. De un test que pasa muestra solo su resumen; de uno que falla, todo.
test: $(TESTS)
	@failed=0; \
	for test in $(TESTS); do \
		if ./$$test > $$test.out 2>&1; then tail -n 1 $$test.out; else cat $$test.out; failed=1; fi; \
	done; \
	if [ $$failed = 0 ]; then echo "Todos los tests pasaron"; else echo "Algún test falló"; fi; \
	exit $$failed

# Borra solo lo generado: el sitio de ejemplo que vive en bin/ se conserva
clean:
	rm -rf build $(TARGET)

.PHONY: all clean test

-include $(OBJS:.o=.d) $(TESTS:=.d)
