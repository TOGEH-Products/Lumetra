#pragma once

#include <windows.h>
#include <optional>
#include <string>
#include <vector>

namespace prismshift {

// Loads the application icon from Icon.ico. The icon is searched for next to
// the executable, then one directory up (e.g. when the executable lives in a
// build/ subdirectory), then in the working directory. Falls back to the
// standard application icon if Icon.ico cannot be found. The returned handle
// is shared and must not be destroyed with DestroyIcon.
HICON LoadAppIcon();

// Extracts the first icon from an executable or shortcut at |exePath|.
// Returns nullptr if the file has no icons or cannot be found.
// The returned handle IS owned by the caller and must be destroyed with
// DestroyIcon when no longer needed.
HICON ExtractExeIcon(const std::wstring& exePath, int desiredSizePx = 32);

// Returns candidate icon file paths for a profile in priority order: the
// user's own override under %APPDATA%\Lumetra\ProfileIcons\{id}\ first, then
// the game art bundled next to the executable under ProfileIcons\{id}\.
// Callers attempt each path in turn and use the first that loads.
std::vector<std::wstring> ProfileIconCandidates(const std::wstring& profileId);

// Returns a representative visible color from the first usable profile icon,
// or std::nullopt when no icon can be sampled. The result is intended for UI
// accents and is cached by the caller.
std::optional<COLORREF> GetProfileIconAccent(const std::wstring& profileId);

// How a user-supplied image is mapped onto the square profile icon.
enum class ProfileIconFit {
    CropSquare, // centre-crop to the largest square, then scale to fill
    Fit,        // scale to fit inside the square, padding with transparency
    Stretch     // scale each axis to fill the square, allowing distortion
};

// True when the user has stored a custom icon override for this profile. When
// false the profile falls back to its bundled art, executable icon or
// monogram, so "reset to default" has nothing to undo.
bool HasUserProfileIcon(const std::wstring& profileId);

// Removes any custom icon override for this profile, reverting it to the
// bundled art (or executable/monogram fallback). Returns true when at least
// one override file was removed.
bool RemoveUserProfileIcon(const std::wstring& profileId);

// Decodes |sourcePath|, maps it onto a square icon using |fit| and writes the
// result as a PNG override for |profileId|. |offsetX|/|offsetY| (0..1, 0.5 is
// centred) slide the kept window within the source when |fit| is CropSquare.
// Returns true on success.
bool WriteProfileIconFromImage(const std::wstring& profileId,
                               const std::wstring& sourcePath,
                               ProfileIconFit fit, float offsetX = 0.5f,
                               float offsetY = 0.5f, int outSizePx = 256);

} // namespace prismshift
