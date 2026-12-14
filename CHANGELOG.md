# Changelog

All notable changes to **ItemPhysicLite (LeviLamina Client)** are documented in this file.

## [1.0.2] - 2026-12-14

### Fixed

- Fix `lip install`: depend on `github.com/LiteLDev/LeviLamina` with a version range instead of the removed `#client` variant / an exact version. No code changes; the DLL is the same as in v1.0.1.

## [1.0.1] - 2026-11-27

### Changed

- Add a mod icon (`assets/icon.png`) and use it as the package logo on LeviMC Mods instead of the author's avatar. No code changes.

## [1.0.0] - 2026-11-27

Initial release for **Minecraft: Bedrock Edition 1.26.60.5 / LeviLamina Client 26.60.x**.

### Added
- **Dropped Item Rendering Hook (`ItemRenderer::render`)**:
  - Replaces vanilla floating/bobbing rotation for world item entities while leaving UI icons, item frames, and map renders untouched.
  - Verifies exact Bedrock 26.60.5 renderer call site and helper prologue before hooking.
- **Per-Entity Rotation State & Smooth Settling**:
  - Tracks per-item rotation angle, throw-aligned yaw, and subtle anti-Z-fighting Y offset.
  - Smooth mid-air tumbling (`~5.5 rad/s`) with water damping and pause/multi-pass frame stability.
  - Smooth landing settle onto the nearest flat resting face without angle or height popping.
- **Accurate 3D Block vs. 2D Item Classification & Pivot Correction**:
  - Matches Bedrock's `BlockTessellator::canRender(BlockShape)` classification so flat blocks (flowers, torches, doors, rails, ladders, etc.) lie flat as 2D items.
  - Pivots 3D blocks around their geometric center (`y = +0.125`) and computes continuous tilt-based floor clearance.
- **Packaging & Documentation**:
  - Added `lip.toml`, `tooth.json`, `LICENSE` (MIT), `README.md`, `README.ja.md`, and `CHANGELOG.md`.
