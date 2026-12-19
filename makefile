.PHONY: all dir cln tst tst_imagemagick tst_ffmpeg

CC=clang
CFLAGS=-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL -framework QuartzCore
INC=/opt/homebrew/lib/libraylib.a -I/opt/homebrew/include -Isrc

all: tst tst_imagemagick tst_ffmpeg

dir:
	mkdir -p out

cln:
	rm -r out

# raynode itself, without other programs
tst: dir
	${CC} ${CFLAGS} ${INC} tst/main.c tst/app.c src/raynode.c -o out/test

tst_imagemagick: dir
	${CC} ${CFLAGS} ${INC} tst/main_imagemagick.c tst/app.c src/raynode.c src/command.c src/imagemagick.c -o out/test_imagemagick

tst_ffmpeg: dir
	${CC} ${CFLAGS} ${INC} tst/main_ffmpeg.c tst/app.c src/raynode.c src/command.c src/ffmpeg.c -o out/test_ffmpeg
