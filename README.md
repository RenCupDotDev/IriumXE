# IriumXE

A recovery-style homebrew for PSP, running on ARK-4 (ARK-5 planned).

## Features (v0.2)

- **File manager:** scrolling list with sizes, folders first. X opens folders and text files, O goes up, SQUARE marks a file to copy, SELECT pastes it in the current folder, TRIANGLE twice deletes, R creates a new folder, L refreshes.
- **Text editor:** for `.txt`, `.ini`, `.cfg`, `.log`, `.md`. Up/down/left/right move, L/R pick a character, X inserts it, SQUARE is backspace, TRIANGLE is newline, SELECT saves, O exits (twice if there are unsaved changes).
- **Plugin manager:** reads `ms0:/seplugins/PLUGINS.TXT`, toggles entries, and saves. Before each save the old file is kept as `PLUGINS.BAK`. Comment lines are not kept on save.
- **App launcher:** lists folders in `ms0:/PSP/GAME` that contain an `EBOOT.PBP` and launches one. Launch errors are written to `ms0:/IriumXE.log`.

## Build

```
docker run --rm -it -v "$PWD":/src -w /src pspdev/pspdev:latest make
```

The output is `EBOOT.PBP`. Copy it to `ms0:/PSP/GAME/IriumXE/`.

## Status

v0.2 has not been compiled or run on hardware yet. Test the plugin manager and editor on a copy of your memory stick first, and back up `seplugins/` before saving changes. If an app won't launch, send the contents of `IriumXE.log`.

## Planned

- GU-based graphics with the IriumXE palette and smooth animations.
- ARK-5 plugin support.
- Hex view and a backup tool.
