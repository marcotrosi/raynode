.PHONY: all lib lua tst examples imagemagick ffmpeg install install_lua uninstall cln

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
