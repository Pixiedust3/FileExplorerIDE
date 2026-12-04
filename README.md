# FileExplorer IDE

A simple desktop IDE for writing, saving, and running code from one window.

![Demo](livedemo.gif)

Files open as plain text. There is no syntax coloring.

## How to use

1. Open a folder with **File > Open Folder** (`Ctrl+Shift+O`), or drag a folder into the window.
2. Double-click a file in the left sidebar to open it.
3. Type your changes. A dot appears on the tab when there are unsaved changes.
4. Save with `Ctrl+S`.
5. Click the terminal at the bottom, type a command, and press Enter to run it.
6. Press `Ctrl+C` to stop a command that is running.
7. Press `Ctrl+P` to find a file by name.
8. Use **File > Close Folder** to go back to the empty screen.

## Shortcuts

| Action | Shortcut |
| --- | --- |
| New file | `Ctrl+N` |
| Open file | `Ctrl+O` |
| Quick open | `Ctrl+P` |
| Open folder | `Ctrl+Shift+O` |
| Save | `Ctrl+S` |
| Save as | `Ctrl+Shift+S` |
| Quit | `Ctrl+Q` |
| Stop running command | `Ctrl+C` |

## Build

You need Qt 6 and CMake.

```
cmake -S . -B build
cmake --build build
./build/FileExplorer
```
