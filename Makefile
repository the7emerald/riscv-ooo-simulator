# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++17 -Wall
FILE ?= main.cpp
SOURCES = $(wildcard src/*.cpp)
.DEFAULT_GOAL := compile

ifeq ($(OS),Windows_NT)
EXE_EXT = .exe
BIN = main$(EXE_EXT)
RUN_TESTS = bash tests/run_tests.sh
CLEAN_FILES = if exist "$(BIN)" del /Q /F "$(BIN)" & if exist "output.txt" del /Q /F "output.txt"
else
EXE_EXT =
BIN = main$(EXE_EXT)
RUN_TESTS = bash tests/run_tests.sh
CLEAN_FILES = rm -f "$(BIN)" output.txt
endif

.PHONY: compile run clean test

# ==========================================
# make compile FILE=<filename.cpp>
# ==========================================
# This target compiles your files with the provided main file.
compile:
	@echo "Compiling simulator:"
	$(CXX) $(CPPFLAGS) -Iinclude $(CXXFLAGS) $(FILE) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $(BIN)
	@echo "Build successful, '$(BIN)' created."

# ==========================================
# make run FILE=<filename.s> (validate input; parsed directly by C++)
# ==========================================
run:
	@$(if $(wildcard $(FILE)),echo "Input found: $(FILE). Labels and comments are parsed by the simulator; no preprocessing needed.",$(error Input file not found: $(FILE)))

# ==========================================
# make test
# ==========================================
# Build the simulator and compare supplied reference outputs.
test: compile
	@$(RUN_TESTS)

# ==========================================
# make clean
# ==========================================
# Deletes build output and test output file.
clean:
	@$(CLEAN_FILES)
	@echo "Clean complete."
