# ItemPhysicLite (LeviLamina Client)

[日本語版 README はこちら (README.ja.md)](README.ja.md)

A lightweight native C++20 client mod for **Minecraft: Bedrock Edition 1.26.60.5** with **LeviLamina Client (26.60.x)** that replaces vanilla's floating/bobbing dropped item animation with natural mid-air tumbling and flat ground resting, inspired by [**CreativeMD/ItemPhysicLite**](https://github.com/CreativeMD/ItemPhysicLite).

---

## Compatibility

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64 / GDK)
- **LeviLamina Client**: `26.60.9` (26.60.x client runtime)
- **Multiplayer**: 100% client-side visual mod. Pickup range, hitboxes, despawn timers, and server physics remain completely vanilla.

---

## Features

- **Natural Mid-Air Tumbling**: Dropped items rotate smoothly in mid-air around their true geometric center (aligned with throw direction when thrown) and slow down naturally in water.
- **Smooth Ground Settling**: Upon landing, items smoothly settle onto the nearest flat resting face instead of snapping abruptly:
  - **Cubic 3D blocks** rest flat on the nearest 90-degree face.
  - **Non-cubic 3D blocks** (stairs, slabs, fences, chests, skulls, etc.) settle upright onto their base.
  - **Thin 2D items** (tools, food, materials, and flat-rendered blocks like flowers, torches, rails, and ladders) lie flat on the ground on either side.
- **Continuous Ground Clearance & Anti-Z-Fighting**: Vertical clearance adapts smoothly to each item's current tilt angle so corners do not clip into the floor, with subtle per-entity Y jitter to avoid Z-fighting on overlapping drops.
- **UI, Map & Item Frame Safe**: Leaves inventory/HUD icons, item frames, and map renders untouched, and automatically pauses rotation when the game is paused.

---

## Installation

### Via Lip (LeviMC)
```bash
lip install github.com/sh-ayu/ItemPhysicLite
```

### Manual Installation
1. Install **LeviLamina Client** (`26.60.x`) for Minecraft Bedrock `1.26.60.5` (e.g., via LeviLauncher).
2. Download `ItemPhysicLite-client-windows-x64.zip` from the GitHub Releases page.
3. Close Minecraft and extract the `ItemPhysicLite` folder into your instance's `mods/` directory:
   ```text
   <Instance>/mods/ItemPhysicLite/
     ├── ItemPhysicLite.dll
     ├── manifest.json
     └── LICENSE
   ```
4. Launch Minecraft.

---

## Building from Source

### Prerequisites
- Windows x64, [xmake](https://xmake.io/) 3.0+, LLVM `clang-cl`, Visual Studio Build Tools (MSVC)
- Either the `levilamina` xmake client package (`--ll_sdk=package`) or local LeviLamina headers (`--ll_src=<path>`) + `sdk/LeviLamina.lib` (`--ll_sdk=fallback`, default)

### Build
```powershell
xmake f -p windows -a x64 -m release --ll_sdk=fallback -y
xmake build ItemPhysicLite
```

The packaged mod output is generated in `bin/ItemPhysicLite/`.

---

## Credits & License

- **Inspired by**: [CreativeMD/ItemPhysicLite](https://github.com/CreativeMD/ItemPhysicLite) for Minecraft: Java Edition.
- **License**: Released under the **MIT License**. See [LICENSE](LICENSE) for details.
