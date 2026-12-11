
opts :=
opts := -DSUPPORT_SINGLE_CORE

ipc-bench: main.c
	$(CC) $(opts) -O2 -lm -lpthread main.c -o ipc-bench

.PHONY: clean
clean:
	rm -f ipc-bench
