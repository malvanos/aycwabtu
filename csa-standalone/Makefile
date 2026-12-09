# Standalone extraction of the DVB CSA cipher for compilation and testing.
# No dependency on libdvbcsa, OpenCL, SIMD headers or the main project.

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99

OBJS = csa_block.o csa_stream.o csa_packet.o

all: test_csa

test_csa: test_csa.c $(OBJS)
	$(CC) $(CFLAGS) -o $@ test_csa.c $(OBJS)

test: test_csa
	./test_csa

clean:
	rm -f test_csa $(OBJS)

.PHONY: all test clean
