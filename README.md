# 🌧️ Rain Lens

![Rain Lens](rainlens-banner.jpg)

🌧️ Raindrops on the camera and really wet roads for GTA VI on PC (offline ports). By Martin Phạm.

🇻🇳 **[Tiếng Việt](README.vi.md)** · 🆓 Free · 📜 GPL-3.0

🖼️ *The banner is drawn by the mod's own rain on a test picture. It is not a game screenshot.*

![In game](RainLens_1_night_city.jpg)

![In game](RainLens_2_night_stop.jpg)

![In game](RainLens_3_on_foot.jpg)

![The menu in English](menu-english.png)

## ✨ What it does

- 💧 **Drops on the lens (Classic):** glass beads that bend the picture behind them, merge, run down and leave trails.
- ⚪ **NFS style:** big soft discs that come and go. Use it alone or together with the drops.
- 🏎️ **Speed pulls the water:** drops stretch and fly from the middle of the screen to the edges as you drive faster.
- 🌈 **Light spectrum:** colours split at the rim of each drop.
- 🛣️ **Really wet roads:** the road turns dark and shiny, puddles appear, and it dries slowly after the rain.
- 🏠 **Dry under a roof:** no new drops in tunnels, garages and buildings.
- 🚗 **Only in a vehicle:** one switch, if you want a clean picture on foot.
- 🗺️ **Clear minimap:** drops stay off the map.
- 🌦️ **4 presets:** GTA 5, Drizzle, Heavy, Racing.
- 🎚️ **More than 40 settings:** amount, size, spacing, roundness, bend, softness, pull, streaks, puddles, drying time and more.
- 🖱️ **Its own menu:** mouse or keyboard, in English and Vietnamese. Keys and clicks do not reach the game while it is open.
- 🧩 **ReShade is optional:** with ReShade it runs as a shader, without it the mod draws by itself.
- ⚡ **Light:** files are written on a separate thread, and it does not scan the game's memory while you play.

## 📋 You need

- 🎮 GTA VI Xbox build **1.0.2.1** on a PC port
- 🪝 **[ViceHook](https://github.com/0x000NULL/vicehook/releases)** in the game's `mods` folder. It comes with Kerosene too
- 🤝 Or **VISE** 1.2.5 or newer, which brings its own ViceHook
- 🎨 ReShade: **optional**

## 📥 Install

1. 🛑 Close the game and its launcher.
2. 📦 Download the zip from **[Releases](https://github.com/MART1NVNNNN/RAIN-LENS-/releases/latest)** and extract all of it.
3. ▶️ Run `INSTALL_RAINLENS.bat`. It looks for the game. With several copies, type the number of the one you want.
4. 📂 If it finds nothing, drag the game's `mods` folder onto `INSTALL_RAINLENS.bat`.
5. 🌧️ Start the game and press `Ctrl` + `\` to see it right away, then `\` for the menu.

- ✋ By hand: from the zip, copy `files/RainLens.asi` into the game's `mods` folder. With ReShade, also copy `files/RainLens.fx` into `reshade-shaders/Shaders`.

## 🎮 How to use it

- ⌨️ `\` (above Enter): open or close the menu
- 🌧️ `Ctrl` + `\`: test rain on or off, no need to wait for the weather
- ↔️ Arrow keys or mouse: pick a row and change it. Drag a slider, or use the mouse wheel
- 📑 `Tab`: next page
- 🔄 `Enter`: switch on or off, or put a slider back to its default
- ❌ `Backspace` or the X button: close

## 💡 Good to know

- ⏳ The first drops can take about 10 seconds after loading. Rain Lens is looking for ReShade.
- 🛞 Puddles take a little grip away from the tyres. Lower **Road > Puddles** if you do not want that.
- 🎬 If a mission or another menu sets the ground wetness, Rain Lens leaves it alone.
- 👁️ First person is clear by default. Turn on **General > Also in first person** to see drops there.
- 🤝 With VISE and frame generation: VISE has to draw in the game's picture for this mod, so it may switch frame generation off. No drops? Set `frame_gen_compat = auto` in `vise.ini`.
- 📝 Something wrong? Send `RainLens.log` from the `mods` folder.

## 🧪 Tested

| Port | Status |
|---|---|
| ✅ Tequila 1.1.0 | Played in game, with ReShade |
| ✅ Suspect 3.1.1+ | Played in game, without ReShade |
| 🧪 Larp More Better, VODKA | Supported by the installer, not played yet. ReShade may be needed there |

## 🔄 Update, remove, go back

- 🔄 Update: run the new `INSTALL_RAINLENS.bat`. Your settings stay and the old version is saved.
- 🗑️ Remove or go back: run `UNINSTALL_RAINLENS.bat` and type 1 or 2.

## 💬 Help and support

- 💬 Questions and bug reports: [Discord](https://discord.gg/yZSrn2qQXQ)
- ☕ Like the mod? [Support it on Ko-fi](https://ko-fi.com/mart1nvn)
- 🧑‍💻 The source is on this page, how to build it is in [BUILD.md](BUILD.md)
- 🙏 Credits: [CREDITS.md](CREDITS.md)
