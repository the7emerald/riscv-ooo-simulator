# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++17 -Wall

ifeq ($(OS),Windows_NT)
EXE_EXT = .exe
BIN = main$(EXE_EXT)
PYTHON = python
CHMOD_TEST = @echo "Skipping chmod on Windows"
RUN_TESTS = bash run_tests.sh
CLEAN_FILES = if exist "$(BIN)" del /Q /F "$(BIN)" & if exist "output.txt" del /Q /F "output.txt"
else
EXE_EXT =
BIN = main$(EXE_EXT)
PYTHON = python3
CHMOD_TEST = chmod +x run_tests.sh
RUN_TESTS = ./run_tests.sh
CLEAN_FILES = rm -f "$(BIN)" output.txt
endif

.PHONY: compile run clean test

# ==========================================
# make compile FILE=<filename.cpp>
# ==========================================
# This target compiles your files with the provided main file.
compile:
	@echo "Compiling simulator:"
	$(CXX) $(CXXFLAGS) $(FILE) Parser.cpp Processor.cpp ReorderBuffer.cpp ReservationStation.cpp ExecutionUnit.cpp LoadStoreQueue.cpp BranchPredictor.cpp RegisterAliasTable.cpp Basics.cpp -o $(BIN)
	@echo "Build successful, '$(BIN)' created."

# ==========================================
# make run FILE=<filename.s>
# ==========================================
run:
	@echo "Preprocessing $(FILE)..."
	$(PYTHON) compiler.py $(FILE)
	@echo "Preprocessing complete."

# ==========================================
# make test
# ==========================================
# Ensures run_tests.sh is executable (where applicable) and runs it.
test:
	@$(CHMOD_TEST)
	@$(RUN_TESTS)

# ==========================================
# make clean
# ==========================================
# Deletes build output and test output file.
clean:
	@$(CLEAN_FILES)
	@echo "Clean complete."