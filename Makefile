# Makefile multiplataforma

PROG = bvhviewer

# Compilador
CC = gcc

# Flags gerais
CFLAGS = -Iinclude -g -O3 -DGL_SILENCE_DEPRECATION
LDFLAGS =
LIBS =

# Detecta SO e ajusta flags, libs e extensao se necessario
ifeq ($(OS),Windows_NT)
    # Windows (MinGW)
    EXEEXT  = .exe
    CFLAGS += -DFREEGLUT_STATIC
    OSNAME  = Windows

    # Detecta se o compilador GCC gera binarios 64-bit ou 32-bit
    WIN_MACHINE := $(shell $(CC) -dumpmachine 2>nul)
    ifeq ($(findstring x86_64,$(WIN_MACHINE)),x86_64)
        WIN_ARCH = 64-bit
        LDFLAGS += -Llib/x64
    else
        WIN_ARCH = 32-bit
        LDFLAGS += -Llib
    endif

    LIBS    += -lfreeglut_static -lopengl32 -lglu32 -lgdi32 -lwinmm -lm
else
    UNAME_S := $(shell uname -s)
    EXEEXT  =
    ifeq ($(UNAME_S),Linux)
        OSNAME  = Linux
        LIBS    += -lGL -lGLU -lglut -lm
    endif
    ifeq ($(UNAME_S),Darwin)
        OSNAME  = macOS
        CFLAGS  += -Wno-deprecated
        LIBS    += -framework OpenGL -framework Cocoa -framework GLUT -lm
    endif
endif

# Fontes e objetos
FONTES = main.c opengl.c
OBJ = $(FONTES:.c=.o)

# Target executavel
TARGET = $(PROG)$(EXEEXT)

# Regras
all: $(TARGET)
	@echo "Build completado para $(OSNAME). Saida: $(TARGET)"

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $@ $(LDFLAGS) $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
ifeq ($(OS),Windows_NT)
	del /Q $(subst /,\,$(OBJ)) $(TARGET) 2>nul || true
else
	rm -f $(OBJ) $(TARGET)
endif

# Mostra informacoes do ambiente detectado
info:
	@echo "SO detectado: $(OSNAME)"
ifeq ($(OS),Windows_NT)
	@echo "Arch Windows: $(WIN_ARCH) ($(WIN_MACHINE))"
endif
	@echo "Compilador:   $(CC)"
	@echo "CFLAGS:       $(CFLAGS)"
	@echo "LDFLAGS:      $(LDFLAGS)"
	@echo "LIBS:         $(LIBS)"
	@echo "Target:       $(TARGET)"

.PHONY: all clean info
