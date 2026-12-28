ifneq (,$(findstring /,$(SHELL)))
MKDIR := mkdir -p build
RMDIR := rm -rf build
else
MKDIR := cmd /C "if not exist build mkdir build"
RMDIR := cmd /C "if exist build rmdir /S /Q build"
endif

all: build/main.exe

build/main.exe: $(wildcard src/*.c) $(wildcard src/*.h)
	@$(MKDIR)
	clang -g -O0 -Wall -Wextra $(wildcard src/*.c) -o $@

clean:
	@$(RMDIR)
