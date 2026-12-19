.PHONY: bld dir tst

CC=clang
CFLAGS=-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL -framework QuartzCore

dir:
	mkdir -p out

cln:
	rm -r out

tst: dir
	${CC} ${CFLAGS} /opt/homebrew/lib/libraylib.a -I/opt/homebrew/include -Isrc tst/main.c src/raynode.c src/imagemagick.c -o out/test
