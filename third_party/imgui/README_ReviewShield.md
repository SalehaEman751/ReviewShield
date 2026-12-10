# Dear ImGui (third-party, unmodified)

- Version 1.90.1, by Omar Cornut and contributors, MIT licence (`LICENSE.txt`).
- Copied unchanged from the `imgui_1.90.1+ds.orig.tar.xz` source archive (Ubuntu/Debian `imgui` package). That archive is the official 1.90.1 release, repackaged by Debian.
- Only the files ReviewShield needs are kept: the core (`imgui*.cpp/h`, `imstb_*.h`, `imconfig.h`) and the GLFW and OpenGL 3 backends (`backends/`). `imgui_demo.cpp`, the examples and the docs are left out.
- It is compiled directly into `build/reviewshield_gui.exe` (see README.md). Do not edit these files. To upgrade, replace them with the same files from a newer release.

Upstream: https://github.com/ocornut/imgui
