# Project-Boom-Boom-Boom-Recompiled (Sonic Boom: Rise of Lyric Recompiled — Windows x64 Prototype v0.1.0)

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

An experimental native Windows x64 static recompilation prototype of **Sonic Boom: Rise of Lyric** (Wii U), created in my free time out of boredom with the assistance of **ChatGPT Codex**, and based directly on [**ZeldaWWHDRecomp**](https://github.com "ZeldaWWHDRecomp GitHub").

https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp

> **Credits & Disclaimer:** I did not build this port alone or write the underlying PowerPC-to-C recompiler, Vulkan renderer, or Wii U HLE runtime from scratch — this project is completely based on [**ZeldaWWHDRecomp** (Wind Waker HD Recompiled)](https://github.com "ZeldaWWHDRecomp GitHub") and its upstream contributors (including SDL3, ImGui, and the Wii U recompilation community), and was adapted for *Sonic Boom: Rise of Lyric* in my spare time out of boredom with the help of **ChatGPT Codex**. All credit for the core engine goes to the original *ZeldaWWHDRecomp* authors.

## Features (Prototype v0.1.0 — Built on [ZeldaWWHDRecomp](https://github.com "ZeldaWWHDRecomp GitHub"))
* **Single-Screen GamePad-Only Layout Out of the Box:** Pre-configured to run directly in a clean single widescreen window (**GamePad Only** view with black sidebars) — no separate second TV screen opens or is required.
* **Full Controller Gameplay (No Touch Required):**
  * **GamePad Scanner Mapped to `Select` / `Minus (-)`:** The GamePad radar/scanner is mapped directly to **`Select` / `Minus (-)`** (with updated on-screen button hints), while **`Plus (+)` / `Start`** opens the Logbook/pause menu.
  * **High-Speed Running Sections:** Lane switching uses **`ZL` / `ZR` (`L2` / `R2`)** with automatic forward acceleration through speed rings, cleanly returning full manual control on Enerbeam rails and normal platforming.
  * **Automatic Keyboard/Mouse Lockout:** Whenever a controller is connected, accidental mouse clicks and keyboard keys are ignored in-game (except **`F1`** to open the Recompiler Settings overlay).
* **Native Windows x64 Vulkan Build (Tested at 30 FPS / 1440p):**
  * Fast **~2–4 second load times** (compared to 20–30+ seconds on original Wii U hardware).
  * Working Bink2 (`.bk2`) cutscenes and balanced audio (both gameplay and cutscene voices).
  * Internal resolution scaling (`1x`–`3x`, tested smoothly up to **1440p / 30 FPS**), optional frame interpolation up to monitor refresh rate, and native save-file persistence (`game_01.sav`).
* **Loadiine Setup Wizard (Requires v1.1.0 / `title_version 16+` Update):** Point the launcher directly to your own legally dumped, extracted Loadiine folder of *Sonic Boom: Rise of Lyric* with the official Wii U game update (`v1.1.0` / `title_version 16`) merged in.

## Quick Start
1. Download and extract **`Sonic-Boom-Rise-of-Lyric-Recompiled-v0.1.0-Windows.zip`** into a folder of your choice.
2. Launch **`Sonic Boom Rise of Lyric Recompiled.exe`**.
3. In the setup wizard, select your own legally dumped, extracted Loadiine folder of **Sonic Boom: Rise of Lyric** (with the official `v1.1.0` / `title_version 16` update merged into `code`, `content`, and `meta`).
4. Press **`F1`** anytime in-game to open the settings overlay (Resolution, Frame Interpolation, Audio, Controls).

### Setup without a window
`"Sonic Boom Rise of Lyric Recompiled.exe" --prepare --game=<folder>` checks your Loadiine folder and installs the game without opening the setup wizard, and prints `progress <0-1> <text>` lines. `--game=<folder>` alone starts the game from that folder. When `RECOMPLAUNCHER_DATA` names a folder, everything the game writes (saves, settings, shader caches, logs) goes there instead of `data-sonic`.

## Known Issues (Prototype v0.1.0)
* This is an early playable prototype; occasional CryEngine shadow pop-in or minor graphics bugs still occur and may be refined in future updates.

## Credits & Upstream Sources
* **Base Project:** [**ZeldaWWHDRecomp**](https://github.com "ZeldaWWHDRecomp GitHub") — All core Wii U HLE services, GX2-to-Vulkan translation, audio mixing, frame interpolation, and launcher/ImGui architecture originate from the Wind Waker HD Recompilation project.
* **AI Assistance:** Adapted and debugged with **ChatGPT Codex**.

## Legal Notice
This repository and release archive contain **no copyrighted Nintendo or Sega game files, ROMs, or keys**. You must supply your own legally dumped copy of *Sonic Boom: Rise of Lyric*.
