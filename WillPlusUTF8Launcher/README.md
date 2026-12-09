# WillPlus UTF8 Launcher

Allows games using the legacy WillPlus engine to use UTF8 text instead of Shift-JIS,
enabling characters other than Japanese and basic Latin characters to be displayed.

## Supported Games

| Title | VNDB |
|-|-|
| あなたの事を好きと言わせて | https://vndb.org/r79394 |

## Running

Place these files in the game folder

- `willplus_utf8_launcher.exe`
- `willplus_utf8_launcher.dll`
- `willplus_utf8_launcher_config.json` (see [example](./config/willplus_utf8_launcher_config.example.json))

and run `willplus_utf8_launcher.exe`.

## Text Format

With this launcher, the message and name text in `Rio.arc` is processed and
interpreted as UTF8 instead of Shift-JIS so you must ensure the tool you are
using to repack the scripts is encoding the text as UTF8.
[Ws2Explorer](../Ws2Explorer/README.md) can do this if you set
`View > Script Text Encoding` to UTF8 in the GUI.

You must explicitly wrap lines that are too long (\n denotes a newline)
or you will see rendering glitches. This should be done by a tool
(e.g. Ws2Explorer or a custom script) because it is impractical to do by
hand. There are too many places in the exe that hardcode automatic line
wrapping based on Shift-JIS rules so it is too much work to patch it
to use UTF8 rules.

Only monospace fonts are supported. Some examples are `consolas` and `MS Gothic`.
This also makes the line wrapping logic simpler as it can be based on
character count instead of pixel count.

Furigana and other special text formatting options are not supported.

## Extra Features

- Locale Emulator is no longer needed
- If the patch supports it, emulates the Windows Registry so that your registry
  isn't polluted. This has extra benefits:
  - Game directory can be moved after install
- Customisable save directory

## Building

### Prerequisites

- MSVC toolchain
- CMake
- Ninja

### Build

Open a x86 (not x64) MSVC developer shell. Alternatively, you can
source the environment in an existing terminal with something along the lines of

```
& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1" -Arch x86 -HostArch x86 -SkipAutomaticLocation
```

Run the powershell build script. This calls builds with CMake and then packages
the output files into `build/dist`. The .pdb is optional but useful for debugging.

```
./build.ps1
```
