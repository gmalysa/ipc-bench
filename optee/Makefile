SRCS :=  bench.c
OBJS := $(SRCS:.c=.o)
CFLAGS := $(CFLAGS) -I$(OPTEE_CLIENT_EXPORT)/include
LDFLAGS := $(LDFLAGS) -lteec
DEBUG := -ggdb

all: optee-bench

$(OBJS): %.o : %.c
	$(CC) $(DEBUG) -fPIC $(CFLAGS) -c $< -o $@

optee-bench: bench.o
	$(CC) $(DEBUG) -o $@ $+ $(LDFLAGS)

clean:
	rm -rf $(OBJS) optee-bench
