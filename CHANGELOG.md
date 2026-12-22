# Changelog

Before 1.0.0 every new minor version can break programs: names, functions and the graph file format can change.

## 0.1.0

The first public version.

- Nodes with inputs, outputs, number boxes, switches, dropdowns, text fields, and displays for texts and images
- Linking, moving, box selection, zoom, pan, collapsible nodes, no loops
- Node types and a menu with search to add nodes
- Runs on a button press, in the right order, cancelled with Esc; previews without a run
- Nodes that start other programs in the background, with the command shown and copied by a click
- Graphs saved and loaded as readable text files
- Dark and light themes, colors of headers and pin types by name
- Lua module `raynode.so` with `rn.add_type`, `rn.add_pin_type`, `rn.run`, `rn.execute`, `rn.get_command_text` and `rn.version`
- Helpers `raynode_app` (window, main loop, shortcuts, files) and `raynode_command` (programs)
- Examples with ImageMagick and FFmpeg nodes, in C and in Lua
- Automated tests with `make test` and `make test_lua`
