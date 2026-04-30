CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

BINDIR = bin
SRC    = src

.PHONY: all approach1 approach2 clean

all: approach1 approach2

approach1: $(BINDIR)/approach1

approach2: $(BINDIR)/approach2

$(BINDIR):
	mkdir -p $(BINDIR)

$(BINDIR)/approach1: $(SRC)/approach1.cpp | $(BINDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

$(BINDIR)/approach2: $(SRC)/approach2.cpp | $(BINDIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -rf $(BINDIR)
