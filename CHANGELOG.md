# Changelog

Notable user-facing changes are recorded here. This changelog does not replace release notes or third-party notices.

## Unreleased

## 0.3.2

- Rename the **Shortcut** tab to **Utilities** and give it a wrench icon for Monitor and game profiles.
- Replace the screenshot hotkey panel with Settings-style **Screenshots** rows.
- Add per-profile screenshot options (enable, auto-copy, notification click action). Each option has a **Don't override** choice that uses the value from Settings.
- Apply color slider changes smoothly while you drag.
- Fix text fit in the profile header, Utilities rows, and Resolution tab so labels do not clip.

## 0.3.1

- Add **True Colors**: each game profile gets an accent color sampled from its icon, applied to the profile list, selected row, avatar tile, and editor hero glow; accents refresh when a custom icon is changed or reset.
- Add a short fade-and-slide transition when opening a profile editor.
- Add an in-app **Updates** section that checks the latest stable GitHub release and compares version names. Updates are never forced: you can keep browsing, but if you dismiss the notice repeatedly Lumetra quietly downloads and SHA-256-verifies the package and offers a one-click restart that swaps in the new build and relaunches.
- Add a **Reset to Default** action so a customized game-profile icon or display setup can always be reverted.
- Add an adaptive custom-icon manager: preview how an icon will be cropped or fitted (with the excluded area dimmed), choose Crop to square / Fit / Stretch on the right, and cancel before it is applied to the profile. The overlay follows both the Obsidian and Paper themes.
- Add Obsidian as the default monochrome theme and keep Paper as a selectable warm-light variant, with a shared flat, minimal interface.
- Prepare public-facing project documentation, contribution guidance, and GitHub CI/security configuration.

## 0.3.0

- Bundle high-quality official art for the built-in game profiles, replacing the single-letter monogram tiles on the profile list and detail view with each game's real icon; a user-chosen custom icon still takes priority.

## 0.2.0

- Add game-profile display controls, screenshots, system-tray controls, settings, and optional resolution profiles.
- Add the native Windows CMake build and user-local Start Menu installation flow.
