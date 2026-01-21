CC = gcc

INCLUDES = -Isrc \
           -Isrc/tasks \
           -Isrc/readwrite \
           -Isrc/pipereadwrite \
           -Isrc/fork \
           -Isrc/types \
           -Isrc/signals

CFLAGS = -Wall -Wextra -std=gnu99 -O2 $(INCLUDES)

ERRAID_SRC = \
	src/erraid/erraid.c \
	src/tasks/tasks.c \
	src/readwrite/readwrite.c \
	src/fork/fork.c \
	src/signals/signals.c \
	src/pipereadwrite/pipereadwrite.c

ERRAID_OBJ = $(ERRAID_SRC:.c=.o)

TADMOR_SRC = \
	src/tadmor/tadmor.c \
	src/readwrite/readwrite.c \
	src/pipereadwrite/pipereadwrite.c

TADMOR_OBJ = $(TADMOR_SRC:.c=.o)

all: erraid tadmor

erraid: $(ERRAID_OBJ)
	$(CC) $(CFLAGS) -o erraid $(ERRAID_OBJ)

tadmor: $(TADMOR_OBJ)
	$(CC) $(CFLAGS) -o tadmor $(TADMOR_OBJ)


%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@


clean:
	rm -f $(ERRAID_OBJ) $(TADMOR_OBJ)

distclean: clean
	rm -f erraid tadmor
