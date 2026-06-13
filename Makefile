CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2
TARGET = deadlock_sim
SRCDIR = src
OBJDIR = obj

SRCS = $(wildcard $(SRCDIR)/*.c)
OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(SRCS))

.PHONY: all clean run run_all

all: $(OBJDIR) $(TARGET)

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(OBJDIR)/%.o: $(SRCDIR)/%.c $(SRCDIR)/deadlock.h
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	mkdir -p logs metrics
	./$(TARGET) data/dataset1_basic.csv logs/sim1.log metrics/metrics1.csv configs/dataset1_priorities.csv
	test -s logs/sim1.log
	test -s metrics/metrics1.csv

run_all: all
	bash ./run.sh

clean:
	rm -rf $(OBJDIR) $(TARGET) logs metrics
