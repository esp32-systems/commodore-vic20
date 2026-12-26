# The rest

- `cpu6502` : the 6502, and its debugger. `via` : the 6522. From `commodore-128`.
- `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `roms`, `common` and `control` : the same. `source/runtime` is what stands in for the board on the PC, with SDL3.
- `source/vic20/main.c` has the options and the main loop, `input.c` the special keys, gamepads and mouse, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
