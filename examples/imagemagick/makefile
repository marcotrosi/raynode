.PHONY: all cln

# where raynode is installed, e.g. make PREFIX=/path/to/folder
PREFIX?=/usr/local

CC=clang
CFLAGS=-O2
RAYNODE_INC=${PREFIX}/include
RAYNODE_LIB=${PREFIX}/lib/libraynode.a
RAYLIB_INC=/opt/homebrew/include
RAYLIB_LIB=/opt/homebrew/lib/libraylib.a
LDFLAGS=-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL -framework QuartzCore

OUT=out

all:
	mkdir -p ${OUT}
	${CC} ${CFLAGS} -I"${RAYNODE_INC}" -I${RAYLIB_INC} main.c imagemagick.c "${RAYNODE_LIB}" ${RAYLIB_LIB} ${LDFLAGS} -o ${OUT}/imagemagick

cln:
	rm -rf out
