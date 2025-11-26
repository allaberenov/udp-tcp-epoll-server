CC := gcc

CFLAGS := -std=c11 -Wall -Wextra -O2 \
          -DPORT=8989 \
          -DBUFFER_SIZE=1024 \
          -DMAX_PENDING_EVENTS_COUNT=64000

SRC := main.c
BIN := server

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(BIN)
