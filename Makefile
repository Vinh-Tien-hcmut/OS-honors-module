CC ?= gcc
CFLAGS ?= -Wall -Wextra -std=c11 -O2
# After TODO skeletons are implemented, switch to strict warnings:
# CFLAGS ?= -Wall -Wextra -Werror -std=c11 -O2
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
	./$(TARGET) data/dataset1_basic.csv logs/sim1.log metrics/metrics1.csv

run_all: all
	mkdir -p logs metrics
	./$(TARGET) data/dataset1_basic.csv               logs/sim1.log     metrics/metrics1.csv
	./$(TARGET) data/dataset2_threeway.csv            logs/sim2.log     metrics/metrics2.csv
	./$(TARGET) data/dataset3_nodeadlock.csv          logs/sim3.log     metrics/metrics3.csv
	./$(TARGET) data/dataset4_fiveway.csv             logs/sim4.log     metrics/metrics4.csv
	./$(TARGET) data/dataset5_cycle10.csv             logs/sim5.log     metrics/metrics5.csv
	./$(TARGET) data/dataset6_multi_cycle20.csv       logs/sim6.log     metrics/metrics6.csv
	./$(TARGET) data/dataset7_mixed20.csv             logs/sim7.log     metrics/metrics7.csv
	./$(TARGET) data/dataset8_cycle15.csv             logs/sim8.log     metrics/metrics8.csv
	./$(TARGET) data/dataset9_cascading20.csv         logs/sim9.log     metrics/metrics9.csv
	./$(TARGET) data/dataset10_cycles30.csv           logs/sim10.log    metrics/metrics10.csv
	./$(TARGET) data/dataset11_heavy30.csv            logs/sim11.log    metrics/metrics11.csv
	./$(TARGET) data/dataset12_random20.csv           logs/sim12.log    metrics/metrics12.csv
	./$(TARGET) data/dataset13_partial8.csv           logs/sim13.log    metrics/metrics13.csv
	./$(TARGET) data/dataset14_star12.csv             logs/sim14.log    metrics/metrics14.csv
	./$(TARGET) data/dataset15_cycles25.csv           logs/sim15.log    metrics/metrics15.csv
	./$(TARGET) data/dataset16_queue20.csv            logs/sim16.log    metrics/metrics16.csv
	./$(TARGET) data/dataset17_chain20.csv            logs/sim17.log    metrics/metrics17.csv
	./$(TARGET) data/dataset18_cycles40.csv           logs/sim18.log    metrics/metrics18.csv
	./$(TARGET) data/dataset19_repeat25.csv           logs/sim19.log    metrics/metrics19.csv
	./$(TARGET) data/dataset20_cycles50.csv           logs/sim20.log    metrics/metrics20.csv

clean:
	rm -rf $(OBJDIR) $(TARGET) logs metrics
