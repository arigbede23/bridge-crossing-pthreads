CC = gcc
CFLAGS = -Wall -Wextra -g
LDFLAGS = -pthread

TARGET = bridge_crossing
SRC = bridge_crossing.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)
