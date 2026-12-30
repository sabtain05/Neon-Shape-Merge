# Changelog

All notable changes to **Neon Shape-Merge** are documented in this file.

## [Unreleased]
### Added
- Documented CrazyGames-ready features and `build_web.sh` workflow in `README.md`.
- Created `CHANGELOG.md` to track project releases and updates.

## [1.2.0] - 2026-12-28
### Added
- 16:9 widescreen HUD layout (`1600x860` logical) so all HUD text stays >= 11 CSS px inside 800x450 embedded iframes.
- **Play as Guest** button and `Escape` shortcut on the initial `NEON NETWORK` username modal.
- Reproducible Emscripten build script (`build_web.sh`) outputting the ~460 KB bundle into `public/`.
### Changed
- Prevented Arrow keys, Space, PageUp/PageDown, Home/End, mouse wheel, and non-modal touchmove from scrolling host pages around embedded iframes.
- Hardened Web Audio `AudioContext` recovery for iOS on `touchend`, `click`, and `visibilitychange`.
- Wrapped Firebase RTDB requests in an 8-second `AbortController` timeout so blocked or offline requests fail silently without stalling gameplay.
### Fixed
- Synced Emscripten GLFW window dimensions on web init and resize (`InitWindow` + `SetWindowSize`) so canvas button hitboxes align 1:1.
- Cleared vertical spacing between the `NEXT RIVAL` indicator and the `HOLD` box border in widescreen mode.
- Removed placeholder `VercelDev` stub name from desktop fallback data.

## [1.1.0] - 2026-12-27
### Added
- Automatic retry queue with exponential backoff and `localStorage` persistence for failed leaderboard score submissions (PR #1).
- Right-aligned score rendering in `DrawDynamic` and automatic leaderboard username sync on profile update.
- Enhanced username modal with clear button, cancel button, and keyboard handling.
