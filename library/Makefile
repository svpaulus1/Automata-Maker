# Automata library -- build the tests, the demo and the manual.
#
#   make            build tests and examples
#   make test       build and run all tests
#   make demo       build and run the demo
#   make doc        build doc/manual.pdf (needs pdflatex)
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic
INCLUDES  = -Iinclude
BUILD     = build

HEADERS   = $(wildcard include/*.h)
TESTS     = test_STL_util test_DFA test_NFA test_Regex test_CFG test_PDA test_TM
EXAMPLES  = demo

.PHONY: all tests examples test demo doc clean

all: tests examples

tests: $(addprefix $(BUILD)/,$(TESTS))

examples: $(addprefix $(BUILD)/,$(EXAMPLES))

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_%: tests/test_%.cpp tests/test.h $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< -o $@

$(BUILD)/%: examples/%.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< -o $@

test: tests
	@status=0; for t in $(TESTS); do ./$(BUILD)/$$t || status=1; done; exit $$status

demo: $(BUILD)/demo
	./$(BUILD)/demo

doc: doc/manual.pdf

doc/manual.pdf: doc/manual.tex
	cd doc && pdflatex -interaction=nonstopmode manual.tex > /dev/null \
	       && pdflatex -interaction=nonstopmode manual.tex > /dev/null

clean:
	rm -rf $(BUILD)
	rm -f doc/*.aux doc/*.log doc/*.toc doc/*.out
