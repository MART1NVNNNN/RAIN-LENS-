# 🔧 Building Rain Lens

- 🧰 You need Python 3, `pip install ziglang`, the ReShade 6 headers (`include`) and Dear ImGui's `imgui.h` and `imconfig.h` (19191).
- 1️⃣ `python gen.py` writes `tables.h`, `hlsl.h` and `all.hlsl` from `rows.py` (every setting) and `RainLens.fx`.
- 2️⃣ `python -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O1 -o compile.exe compile.cpp`, then run `compile.exe` on Windows. It writes `shaders12.h`.
- 3️⃣ `python -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -fno-exceptions -fno-rtti -I<imgui> -I<reshade>/include -s -shared -o RainLens.asi RainLens.cpp -lpsapi -lole32 -lshell32`
- 🧪 `test_road.cpp` runs the wet road part on your own `game_scarlett_master.exe`. No game file is included.
