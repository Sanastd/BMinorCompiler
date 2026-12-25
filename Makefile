CXX ?= clang++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
INCLUDES ?= -Iinclude

SRCS = src/Diagnostics.cpp \
       src/Token.cpp \
       src/Lexer.cpp \
       src/AST.cpp \
       src/ASTPrinter.cpp \
       src/Parser.cpp \
       src/SyntaxHighlighter.cpp \
       src/ANSIRenderer.cpp \
       src/HTMLRenderer.cpp \
       src/main.cpp \
       src/TypeInfo.cpp \
       src/SymbolTable.cpp \
       src/SemanticAnalyzer.cpp \
       src/IntelliSenseEngine.cpp

OBJS = $(SRCS:.cpp=.o)
TARGET = bminor_cc

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

test: $(TARGET)
	@./tests/run_tests.sh

clean:
	rm -f $(OBJS) $(TARGET)
