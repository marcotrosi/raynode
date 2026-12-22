.PHONY: all lib lua tst examples imagemagick ffmpeg test test_lua install install_lua uninstall cln

# where "make install" copies the library, e.g. make install PREFIX=/path/to/folder
PREFIX?=/usr/local

CC=clang
AR=ar
CFLAGS=-O2
RAYLIB_INC=/opt/homebrew/include
RAYLIB_LIB=/opt/homebrew/lib/libraylib.a
LUA_INC=/opt/homebrew/include/lua

# where "make install_lua" copies the Lua module, has to be in the package.cpath of Lua
LUA_DIR?=${PREFIX}/lib

LDFLAGS=-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL -framework QuartzCore

LIB=out/libraynode.a
OBJ=out/raynode.o out/raynode_app.o out/raynode_command.o
HDR=src/raynode.h src/raynode_app.h src/raynode_command.h

all: lib lua tst examples

# library
lib: ${LIB}

${LIB}: ${OBJ}
	${AR} rcs $@ ${OBJ}

out/%.o: src/%.c ${HDR} src/raynode_font.h
	@mkdir -p out
	${CC} ${CFLAGS} -Isrc -I${RAYLIB_INC} -c $< -o $@

# Lua module, contains raynode and raylib, the functions of Lua come from the program that loads it
lua: out/raynode.so

out/raynode.so: src/raynode_lua.c ${LIB}
	${CC} ${CFLAGS} -bundle -undefined dynamic_lookup -Isrc -I${RAYLIB_INC} -I${LUA_INC} src/raynode_lua.c ${LIB} ${RAYLIB_LIB} ${LDFLAGS} -o $@

# raynode itself, without other programs
tst: ${LIB}
	${CC} ${CFLAGS} -Isrc -I${RAYLIB_INC} tst/main.c ${LIB} ${RAYLIB_LIB} ${LDFLAGS} -o out/test

# the examples have their own makefiles, here they use the library from this folder instead of an installed one
examples: imagemagick ffmpeg

imagemagick ffmpeg: ${LIB}
	${MAKE} -C examples/$@ OUT=../../out RAYNODE_INC=../../src RAYNODE_LIB=../../${LIB}

# automated tests, see tst/auto, the ones for the examples are skipped if the programs are not installed
TEST_FLAGS=-g -fsanitize=address,undefined -Isrc -Iexamples/imagemagick -Iexamples/ffmpeg -I${RAYLIB_INC}
TESTS=links types run commands previews files input imagemagick ffmpeg

test:
	@mkdir -p out/tests
	@for t in ${TESTS}; do ${CC} ${TEST_FLAGS} tst/auto/test_$$t.c ${RAYLIB_LIB} ${LDFLAGS} -o out/tests/test_$$t || exit 1; done
	@failed=0; for t in ${TESTS}; do out/tests/test_$$t || failed=1; done; exit $$failed

# the Lua module with hooks that press Cmd+R and close the window, opens a few windows at the same time
test_lua:
	@mkdir -p out/tests
	${CC} -g -Isrc -I${RAYLIB_INC} -include tst/auto/lua/app_hook.h -c src/raynode_app.c -o out/tests/raynode_app.o
	${CC} -g -Isrc -I${RAYLIB_INC} -include tst/auto/lua/escape_hook.h -c src/raynode.c -o out/tests/raynode.o
	${CC} -g -Isrc -I${RAYLIB_INC} -c src/raynode_command.c -o out/tests/raynode_command.o
	${CC} -g -bundle -undefined dynamic_lookup -Isrc -I${RAYLIB_INC} -I${LUA_INC} src/raynode_lua.c out/tests/raynode_app.o out/tests/raynode.o out/tests/raynode_command.o ${RAYLIB_LIB} ${LDFLAGS} -o out/tests/raynode.so
	@LUA_CPATH="out/tests/?.so" lua tst/auto/lua/mistakes.lua && LUA_CPATH="out/tests/?.so" lua tst/auto/lua/run.lua

install: ${LIB}
	mkdir -p "${PREFIX}/lib" "${PREFIX}/include"
	cp ${LIB} "${PREFIX}/lib/"
	cp ${HDR} "${PREFIX}/include/"

install_lua: out/raynode.so
	mkdir -p "${LUA_DIR}"
	cp out/raynode.so "${LUA_DIR}/"

uninstall:
	rm -f "${LUA_DIR}/raynode.so" "${PREFIX}/lib/libraynode.a" "${PREFIX}/include/raynode.h" "${PREFIX}/include/raynode_app.h" "${PREFIX}/include/raynode_command.h"

cln:
	rm -rf out
