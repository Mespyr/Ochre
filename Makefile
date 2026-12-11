# config
VERSION=0.2.1
CPP=clang++
PREFIX = /usr/local
BINDIR = $(PREFIX)/bin

CPPFLAGS=-DOCHRE_VERSION=\"$(VERSION)\" -Wall -Wextra -pedantic -std=c++23
DEPFLAGS=-MMD -MP
LDFLAGS=

SRC_DIRS=src src/lexer src/parser src/type_checker src/compiler src/assembly src/include
SRC_FILES=$(foreach dir, $(SRC_DIRS), $(wildcard $(dir)/*.cpp))
HEADERS=$(foreach dir, $(SRC_DIRS), $(wildcard $(dir)/*.h))

OBJ_DIR=obj
OBJ_FILES=$(foreach dir, $(SRC_DIRS), \
  $(patsubst $(dir)/%.cpp, $(OBJ_DIR)/%.o, $(wildcard $(dir)/*.cpp)))
TARGET=ochre

define compile_dir
$(OBJ_DIR)/%.o: $(1)/%.cpp | $(OBJ_DIR)
	$(CPP) $(CPPFLAGS) $(DEPFLAGS) -c $$< -o $$@
endef
$(foreach dir, $(SRC_DIRS), $(eval $(call compile_dir, $(dir))))


all: $(TARGET)
$(TARGET): $(OBJ_FILES)
	$(CPP) $(OBJ_FILES) -o $@

$(OBJ_DIR):
	mkdir -p $@

clean:
	$(RM) -r $(OBJ_DIR) $(TARGET)

-include $(OBJ_FILES:.o=.d)

format: $(SRC_FILES) $(HEADERS)
	echo $(HEADERS)
	clang-format -i $(SRC_FILES) $(HEADERS) -style=file

test: all
	python3 run_tests.py

# Install
.PHONY: install
install: all
	mkdir -p $(DESTDIR)$(BINDIR)
	install -m 755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

# Uninstall
.PHONY: uninstall
uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)
