#!/bin/sh
# Builds FaultLines.exe from Linux or macOS using zig as the compiler (pip install ziglang). On Windows use CMake instead.
set -e
cd "$(dirname "$0")/.."; T=third_party; O=${1:-build-win}; mkdir -p "$O/o"
Z="python3 -m ziglang"; TG="-target x86_64-windows-gnu"; J=$(nproc 2>/dev/null || echo 4)
INC="-Isrc -I$T/glad/include -I$T/imgui -I$T/imgui/backends -I$T/stb -I$T/libwebp -I$T/libwebp/src -I$T/glfw/include -I$T/miniaudio -I$T/video"
{ for f in src/video.c src/videomux.c $T/glad/src/gl.c $T/glfw/src/context.c $T/glfw/src/init.c $T/glfw/src/input.c $T/glfw/src/monitor.c $T/glfw/src/platform.c $T/glfw/src/vulkan.c $T/glfw/src/window.c $T/glfw/src/egl_context.c $T/glfw/src/osmesa_context.c $T/glfw/src/null_*.c $T/glfw/src/win32_*.c $T/glfw/src/wgl_context.c $T/libwebp/src/dec/*.c $T/libwebp/src/dsp/*.c $T/libwebp/src/utils/*.c; do echo "$f"; done; } |
  xargs -P "$J" -I{} sh -c 'o=$(echo {} | tr "/." "__"); [ "$1/o/$o.o" -nt {} ] || '"$Z cc $TG"' -O2 -D_GLFW_WIN32 -DUNICODE -D_UNICODE '"$INC"' -c {} -o "$1/o/$o.o"' _ "$O"
for f in src/main.cpp src/ui.cpp src/mapui.cpp src/render.cpp src/world.cpp src/war.cpp src/home.cpp src/nations.cpp src/scenario.cpp src/strikes.cpp src/navy.cpp src/layers.cpp src/fx.cpp src/sound.cpp src/clash.cpp src/voices.cpp src/replay.cpp src/formables.cpp src/market.cpp src/nukes.cpp src/underworld.cpp src/parties.cpp src/corps.cpp src/staff.cpp src/replayui.cpp $T/imgui/imgui.cpp $T/imgui/imgui_draw.cpp $T/imgui/imgui_tables.cpp $T/imgui/imgui_widgets.cpp $T/imgui/backends/imgui_impl_glfw.cpp $T/imgui/backends/imgui_impl_opengl3.cpp; do echo "$f"; done |
  xargs -P "$J" -I{} sh -c 'o=$(echo {} | tr "/." "__"); '"$Z c++ $TG"' -std=c++17 -O2 '"$INC"' -c {} -o "$1/o/$o.o"' _ "$O"
$Z c++ $TG -O2 -s -Wl,--subsystem,windows "$O"/o/*.o -o "$O/FaultLines.exe" -lopengl32 -lgdi32 -luser32 -lshell32 -limm32 -ldwmapi -lole32
ls -la "$O/FaultLines.exe"
