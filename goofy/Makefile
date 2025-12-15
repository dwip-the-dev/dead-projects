CC = gcc
CFLAGS = -Wall -Iinclude

SRC = src/main.c src/interpreter.c src/lexer.c src/util.c
OBJ = $(SRC:.c=.o)

TARGET = goofy

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $(TARGET)

clean:
	rm -f $(OBJ) $(TARGET)

run:
	./goofy examples/test.goofy
