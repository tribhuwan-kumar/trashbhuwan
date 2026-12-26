TARGET = trashbhuwan
CFLAGS = -g -Wall

ifeq ($(OS),Windows_NT)
	CC = gcc
	LDFLAGS =
	PLATFORM = windows
	CFLAGS += -I./src/windows -I./src/common
	SRC = src/windows/utils.c src/windows/trash.c src/common/utils.c trashbhuwan.c
	LIBS += -lole32 -lshell32 -lshlwapi -luuid
else
	CC = musl-gcc
	LDFLAGS = -static
	PLATFORM = linux
	CFLAGS += -I./src/linux -I./src/common
	SRC = src/linux/utils.c src/linux/trash.c src/common/utils.c trashbhuwan.c
endif

OBJ = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJ) $(LIBS)

clean:
	ifeq ($(OS),Windows_NT)
		del /Q $(subst /,\,$(OBJ)) $(subst /,\,$(TARGET)) trashbhuwan.exe
	else
		rm -rf $(OBJ) $(TARGET)
	endif

