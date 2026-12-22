![raynode](./doc/raynode.jpg)

# raynode

Build your own node editor in C.

> **Version 0.1.0: raynode is young, everything can break.** Names, functions and the graph file format can change with any release before 1.0.0. Pin the version you use, and see [CHANGELOG.md](CHANGELOG.md) for what changed.

raynode is a small library based on [raylib](https://www.raylib.com), inspired by the nodes in Blender. You describe your nodes and what they do, raynode takes care of the rest: drawing, linking, editing, running and saving.

## What you get

- Nodes with number boxes, switches, dropdowns, text fields, and displays for texts and images
- A menu with search to add nodes
- Zoom, box selection, collapsible nodes
- Nodes that can start other programs in the background
- Graphs saved as readable text files
- Dark and light themes

![screenshot](./doc/raynode_screenshot.jpg)

## What you can build with it

Anything where data flows from one step to the next. Nodes can be written in C or in Lua. Two examples are included:

- **ImageMagick:** edit images with nodes and see the finished `magick` command
- **FFmpeg:** cut, scale and combine videos, and see how the order of the steps changes the result

## Try it

You need raylib, and ImageMagick or FFmpeg for the examples. Set the path to raylib at the top of the makefiles, then:

```sh
make
./out/test
./out/imagemagick examples/imagemagick/imagemagick.graph
./out/ffmpeg      examples/ffmpeg/ffmpeg.graph
```

Press Cmd+R to run the graph.

https://github.com/user-attachments/assets/e4d03c3e-9bc4-45e4-8a87-d1b38dcf1d02

raynode is developed on macOS and not tested on other systems yet.

## Documentation

- [Using raynode in C](doc/c_lib_user.md)
- [Using raynode in Lua](doc/lua_lib_user.md)

## License

MIT, see [LICENSE](LICENSE). The built-in font is DejaVu Sans, its license is in [raynode_font.h](src/raynode_font.h).
