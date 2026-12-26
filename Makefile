TARGET = trashbhuwan
CFLAGS = -g -Wall

ifeq ($(OS),Windows_NT)
	CC = gcc
	LDFLAGS =
	PLATFORM = windows
	CFLAGS += -I./src/windows -I./src/common
	SRC = src/windows/utils.c src/windows/trash.c src/common/utils.c trashbhuwan.c
	LIBS += -lole32 -lshell32 -lshlwapi -luuid
	CLEAN_CMD = cmd /C "del /Q /F $(subst /,\,$(OBJ)) $(subst /,\,$(TARGET)) trashbhuwan.exe 2>nul || exit /B 0"
else
	CC = musl-gcc
	LDFLAGS = -static
	PLATFORM = linux
	CFLAGS += -I./src/linux -I./src/common
	SRC = src/linux/utils.c src/linux/trash.c src/common/utils.c trashbhuwan.c
	CLEAN_CMD = rm -rf $(OBJ) $(TARGET)
endif

OBJ = $(SRC:.c=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJ) $(LIBS)

clean:
	$(CLEAN_CMD)

