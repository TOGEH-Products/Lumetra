#include "AppIcon.h"

#include <shellapi.h>
#include <commctrl.h>
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")

namespace prismshift {

namespace {

using Microsoft::WRL::ComPtr;

constexpr const wchar_t* kIconFileNames[] = {
    L"icon.png", L"icon.jpg", L"icon.jpeg"
};

std::wstring ExeDirectory() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        p.erase(slash);
    }
    return p;
}

constexpr int kEmbeddedIconId = 101;

HICON TryLoadIcon(const std::wstring& filePath) {
    if (filePath.empty()) {
        return nullptr;
    }
    return static_cast<HICON>(LoadImageW(nullptr, filePath.c_str(), IMAGE_ICON,
                                         0, 0,
                                         LR_LOADFROMFILE | LR_DEFAULTSIZE | LR_SHARED));
}

// Directory that holds a profile's user override icons, without a trailing
// filename. Empty when the AppData folder cannot be resolved.
std::wstring UserIconDirectory(const std::wstring& profileId) {
    if (profileId.empty()) return {};
    wchar_t appData[MAX_PATH] = {};
    if (SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData) != S_OK) {
        return {};
    }
    return std::wstring(appData) + L"\\Lumetra\\ProfileIcons\\" + profileId + L"\\";
}

bool EnsureDirectoryTree(std::wstring path) {
    // CreateDirectoryW only creates one level at a time. Trim trailing
    // separators (while preserving a drive root) before walking the parents.
    while (path.size() > 1 && (path.back() == L'\\' || path.back() == L'/')) {
        if (path.size() == 3 && path[1] == L':') break;
        path.pop_back();
    }
    if (path.empty()) return false;

    if (CreateDirectoryW(path.c_str(), nullptr)) return true;
    const DWORD error = GetLastError();
    if (error == ERROR_ALREADY_EXISTS) return true;
    if (error != ERROR_PATH_NOT_FOUND) return false;

    const size_t separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos || separator == 0) return false;
    std::wstring parent = path.substr(0, separator);
    if (parent.size() == 2 && parent[1] == L':') parent += L'\\';
    if (parent.empty() || parent == path || !EnsureDirectoryTree(parent)) {
        return false;
    }
    return CreateDirectoryW(path.c_str(), nullptr) != FALSE ||
           GetLastError() == ERROR_ALREADY_EXISTS;
}

} // namespace

HICON LoadAppIcon() {
    static constexpr const wchar_t* kFileName = L"Icon.ico";

    // Prefer the icon embedded in the executable (see Lumetra.rc) so a copied
    // or packaged Lumetra.exe carries its identity without extra files.
    if (HICON embedded = static_cast<HICON>(LoadImageW(
            GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kEmbeddedIconId), IMAGE_ICON,
            0, 0, LR_DEFAULTSIZE | LR_SHARED))) {
        return embedded;
    }

    std::vector<std::wstring> candidates;
    std::wstring exeDir = ExeDirectory();
    candidates.push_back(exeDir + L"\\" + kFileName);

    // If the executable lives in a subdirectory (e.g. build/), also look one
    // level up where Icon.ico typically sits next to the project source.
    if (!exeDir.empty()) {
        size_t slash = exeDir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            candidates.push_back(exeDir.substr(0, slash) + L"\\" + kFileName);
        }
    }

    candidates.push_back(kFileName); // working directory

    for (const auto& candidate : candidates) {
        if (HICON h = TryLoadIcon(candidate)) {
            return h;
        }
    }

    return LoadIconW(nullptr, IDI_APPLICATION);
}

HICON ExtractExeIcon(const std::wstring& exePath, int desiredSizePx) {
    if (exePath.empty()) return nullptr;

    // SHGetFileInfoW with SHGFI_ICON gives us the shell icon at the requested
    // size (small ≤ 16px, large otherwise). For anything in between we use
    // ExtractIconExW and let the caller scale via DrawIconEx.
    const UINT flags = SHGFI_ICON | (desiredSizePx <= 16 ? SHGFI_SMALLICON : SHGFI_LARGEICON);
    SHFILEINFOW sfi{};
    if (SHGetFileInfoW(exePath.c_str(), 0, &sfi, sizeof(sfi), flags) && sfi.hIcon) {
        return sfi.hIcon; // caller owns this handle
    }

    // Fallback: direct extraction from the file. Note this header pulls in
    // <rpcndr.h>, which defines `small` as a macro, so avoid that identifier.
    HICON largeIcon = nullptr;
    HICON smallIcon = nullptr;
    if (ExtractIconExW(exePath.c_str(), 0, &largeIcon, &smallIcon, 1) > 0) {
        HICON chosen = desiredSizePx <= 16 ? smallIcon : largeIcon;
        HICON discard = desiredSizePx <= 16 ? largeIcon : smallIcon;
        if (discard) DestroyIcon(discard);
        return chosen;
    }
    if (largeIcon) DestroyIcon(largeIcon);
    if (smallIcon) DestroyIcon(smallIcon);
    return nullptr;
}

std::vector<std::wstring> ProfileIconCandidates(const std::wstring& profileId) {
    std::vector<std::wstring> paths;
    if (profileId.empty()) {
        return paths;
    }

    // The user's own icon always wins.
    const std::wstring userDir = UserIconDirectory(profileId);
    if (!userDir.empty()) {
        for (const wchar_t* name : kIconFileNames) {
            paths.push_back(userDir + name);
        }
    }

    // Art bundled next to the executable provides the built-in game icons.
    const std::wstring exeDir = ExeDirectory();
    if (!exeDir.empty()) {
        const std::wstring dir = exeDir + L"\\ProfileIcons\\" + profileId + L"\\";
        for (const wchar_t* name : kIconFileNames) {
            paths.push_back(dir + name);
        }
    }

    return paths;
}

namespace {

std::optional<COLORREF> ExtractIconAccentFromFile(const std::wstring& filePath) {
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        return std::nullopt;
    }

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(
            filePath.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnLoad, &decoder))) {
        return std::nullopt;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return std::nullopt;

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeMedianCut))) {
        return std::nullopt;
    }

    UINT width = 0;
    UINT height = 0;
    if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0) {
        return std::nullopt;
    }

    // Sampling at 64 px is plenty for an accent and avoids scanning large
    // source images on the first paint of a profile.
    constexpr UINT kMaxSampleDimension = 64;
    ComPtr<IWICBitmapSource> source = converter;
    if (width > kMaxSampleDimension || height > kMaxSampleDimension) {
        const double scale = std::min(
            static_cast<double>(kMaxSampleDimension) / width,
            static_cast<double>(kMaxSampleDimension) / height);
        const UINT scaledWidth = std::max(1u, static_cast<UINT>(width * scale));
        const UINT scaledHeight = std::max(1u, static_cast<UINT>(height * scale));
        ComPtr<IWICBitmapScaler> scaler;
        if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(converter.Get(), scaledWidth, scaledHeight,
                                      WICBitmapInterpolationModeLinear))) {
            return std::nullopt;
        }
        source = scaler;
        width = scaledWidth;
        height = scaledHeight;
    }

    const UINT stride = width * 4;
    std::vector<BYTE> pixels(static_cast<std::size_t>(stride) * height);
    if (FAILED(source->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()),
                                  pixels.data()))) {
        return std::nullopt;
    }

    struct ColorBin {
        double weight = 0.0;
        double r = 0.0;
        double g = 0.0;
        double b = 0.0;
    };
    std::vector<ColorBin> bins(4096); // 4 bits per channel

    for (UINT y = 0; y < height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            const BYTE* pixel = pixels.data() + static_cast<std::size_t>(y) * stride +
                                static_cast<std::size_t>(x) * 4;
            const UINT alpha = pixel[3];
            if (alpha < 16) continue;

            // WIC supplies premultiplied BGRA. Unpremultiply before binning so
            // translucent edges do not become artificially dark.
            const UINT b = pixel[0];
            const UINT g = pixel[1];
            const UINT r = pixel[2];
            const UINT ur = alpha == 255 ? r : std::min(255u, (r * 255u + alpha / 2) / alpha);
            const UINT ug = alpha == 255 ? g : std::min(255u, (g * 255u + alpha / 2) / alpha);
            const UINT ub = alpha == 255 ? b : std::min(255u, (b * 255u + alpha / 2) / alpha);
            const UINT maximum = std::max({ ur, ug, ub });
            const UINT minimum = std::min({ ur, ug, ub });
            const double saturation = static_cast<double>(maximum - minimum) / 255.0;
            const double brightness = static_cast<double>(maximum) / 255.0;
            // Saturated, visible colors win over large neutral backgrounds;
            // neutral icons still get a useful accent through the fallback
            // weight rather than being discarded.
            const double backgroundPenalty =
                (saturation < 0.12 && (brightness < 0.18 || brightness > 0.88)) ? 0.08 : 1.0;
            const double weight = (static_cast<double>(alpha) / 255.0) *
                                  (0.35 + saturation * 1.8 + brightness * 0.25) *
                                  backgroundPenalty;
            const std::size_t index = ((ur >> 4) << 8) | ((ug >> 4) << 4) | (ub >> 4);
            ColorBin& bin = bins[index];
            bin.weight += weight;
            bin.r += ur * weight;
            bin.g += ug * weight;
            bin.b += ub * weight;
        }
    }

    const auto binRange = [&bins](std::size_t index, double& maximum, double& minimum) {
        const ColorBin& bin = bins[index];
        if (bin.weight <= 0.0) {
            maximum = minimum = 0.0;
            return;
        }
        const double r = bin.r / bin.weight;
        const double g = bin.g / bin.weight;
        const double b = bin.b / bin.weight;
        maximum = std::max({ r, g, b });
        minimum = std::min({ r, g, b });
    };

    std::size_t best = 0;
    std::size_t bestChromatic = bins.size();
    double bestChromaticWeight = 0.0;
    for (std::size_t i = 0; i < bins.size(); ++i) {
        if (bins[i].weight > bins[best].weight) best = i;
        double maximum = 0.0;
        double minimum = 0.0;
        binRange(i, maximum, minimum);
        if (maximum >= 32.0 && maximum - minimum >= 24.0 &&
            bins[i].weight > bestChromaticWeight) {
            bestChromatic = i;
            bestChromaticWeight = bins[i].weight;
        }
    }
    if (bins[best].weight <= 0.0) return std::nullopt;

    // If a neutral background or grayscale logo wins by area, prefer a strong
    // colored mark when one exists. Pure monochrome icons keep their own color.
    double maximum = 0.0;
    double minimum = 0.0;
    binRange(best, maximum, minimum);
    const double saturation = (maximum - minimum) / 255.0;
    const double brightness = maximum / 255.0;
    if (bestChromatic < bins.size() && (saturation < 0.12 || brightness < 0.18)) {
        best = bestChromatic;
    }

    const auto channel = [&bins, best](double ColorBin::*member) {
        const int value = static_cast<int>(std::lround(
            bins[best].*member / bins[best].weight));
        return static_cast<BYTE>(std::clamp(value, 0, 255));
    };
    return RGB(channel(&ColorBin::r), channel(&ColorBin::g), channel(&ColorBin::b));
}

} // namespace

std::optional<COLORREF> GetProfileIconAccent(const std::wstring& profileId) {
    for (const std::wstring& path : ProfileIconCandidates(profileId)) {
        if (const auto accent = ExtractIconAccentFromFile(path)) return accent;
    }
    return std::nullopt;
}

bool HasUserProfileIcon(const std::wstring& profileId) {
    const std::wstring dir = UserIconDirectory(profileId);
    if (dir.empty()) return false;
    for (const wchar_t* name : kIconFileNames) {
        const std::wstring path = dir + name;
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            return true;
        }
    }
    return false;
}

bool RemoveUserProfileIcon(const std::wstring& profileId) {
    const std::wstring dir = UserIconDirectory(profileId);
    if (dir.empty()) return false;

    bool removed = false;
    for (const wchar_t* name : kIconFileNames) {
        if (DeleteFileW((dir + name).c_str())) {
            removed = true;
        }
    }
    // Remove the now-empty per-profile folder so a stale directory does not
    // keep the override "alive" for other tooling.
    if (removed) {
        RemoveDirectoryW(dir.c_str());
    }
    return removed;
}

bool WriteProfileIconFromImage(const std::wstring& profileId,
                               const std::wstring& sourcePath,
                               ProfileIconFit fit, float offsetX, float offsetY,
                               int outSizePx) {
    if (profileId.empty() || sourcePath.empty()) return false;

    const int outSize = std::clamp(outSizePx, 16, 1024);
    const std::wstring destDir = UserIconDirectory(profileId);
    if (destDir.empty() || !EnsureDirectoryTree(destDir)) return false;

    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        return false;
    }

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(
            sourcePath.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnLoad, &decoder))) {
        return false;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeMedianCut))) {
        return false;
    }

    UINT srcWidth = 0;
    UINT srcHeight = 0;
    if (FAILED(converter->GetSize(&srcWidth, &srcHeight)) ||
        srcWidth == 0 || srcHeight == 0) {
        return false;
    }

    // Decide what part of the source maps onto the square and how large it is
    // drawn. Crop trims the overflow, Fit letterboxes and Stretch distorts.
    ComPtr<IWICBitmapSource> source = converter;
    int drawWidth = outSize;
    int drawHeight = outSize;
    int letterboxX = 0;
    int letterboxY = 0;

    if (fit == ProfileIconFit::CropSquare) {
        const UINT side = std::min(srcWidth, srcHeight);
        const int rangeX = static_cast<int>(srcWidth - side);
        const int rangeY = static_cast<int>(srcHeight - side);
        // Slide the kept square within the overflow the user dragged in the
        // preview; 0.5 stays centred.
        const int clipX = rangeX > 0
                              ? static_cast<int>(std::lround(
                                    std::clamp(offsetX, 0.0f, 1.0f) * rangeX))
                              : 0;
        const int clipY = rangeY > 0
                              ? static_cast<int>(std::lround(
                                    std::clamp(offsetY, 0.0f, 1.0f) * rangeY))
                              : 0;
        WICRect clip{clipX, clipY, static_cast<INT>(side), static_cast<INT>(side)};
        ComPtr<IWICBitmapClipper> clipper;
        if (FAILED(factory->CreateBitmapClipper(&clipper)) ||
            FAILED(clipper->Initialize(converter.Get(), &clip))) {
            return false;
        }
        source = clipper;
    } else if (fit == ProfileIconFit::Fit) {
        const double scale = std::min(
            static_cast<double>(outSize) / srcWidth,
            static_cast<double>(outSize) / srcHeight);
        drawWidth = std::max(1, static_cast<int>(srcWidth * scale + 0.5));
        drawHeight = std::max(1, static_cast<int>(srcHeight * scale + 0.5));
        letterboxX = (outSize - drawWidth) / 2;
        letterboxY = (outSize - drawHeight) / 2;
    }

    ComPtr<IWICBitmapScaler> scaler;
    if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(source.Get(), static_cast<UINT>(drawWidth),
                                  static_cast<UINT>(drawHeight),
                                  WICBitmapInterpolationModeFant))) {
        return false;
    }

    const UINT stride = static_cast<UINT>(drawWidth) * 4;
    std::vector<std::uint8_t> pixels(
        static_cast<std::size_t>(stride) * static_cast<std::size_t>(drawHeight));
    if (FAILED(scaler->CopyPixels(nullptr, stride,
                                  static_cast<UINT>(pixels.size()),
                                  pixels.data()))) {
        return false;
    }

    // Compose the scaled image onto a transparent square canvas.
    ComPtr<IWICBitmap> canvas;
    if (FAILED(factory->CreateBitmap(
            static_cast<UINT>(outSize), static_cast<UINT>(outSize),
            GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &canvas))) {
        return false;
    }

    ComPtr<IWICBitmapLock> lock;
    WICRect full{0, 0, outSize, outSize};
    if (FAILED(canvas->Lock(&full, WICBitmapLockWrite, &lock))) return false;
    UINT destStride = 0;
    UINT destBytes = 0;
    BYTE* destBuffer = nullptr;
    if (FAILED(lock->GetStride(&destStride)) ||
        FAILED(lock->GetDataPointer(&destBytes, &destBuffer)) || !destBuffer) {
        return false;
    }
    std::fill(destBuffer, destBuffer + destBytes, 0);
    for (int row = 0; row < drawHeight; ++row) {
        const int destRow = letterboxY + row;
        if (destRow < 0 || destRow >= outSize) continue;
        BYTE* dest = destBuffer + static_cast<std::size_t>(destRow) * destStride +
                     static_cast<std::size_t>(letterboxX) * 4;
        const std::uint8_t* srcRow =
            pixels.data() + static_cast<std::size_t>(row) * stride;
        std::copy(srcRow, srcRow + stride, dest);
    }
    lock.Reset();

    const std::wstring destPath = destDir + L"icon.png";
    const std::wstring tempPath = destPath + L".tmp";
    DeleteFileW(tempPath.c_str());

    // Keep the encoder and stream in a scope that ends before the temp file is
    // renamed. WIC can retain the file handle through the encoder even after
    // the local stream reference is reset, which otherwise makes MoveFileExW
    // fail and leaves only icon.png.tmp behind.
    const auto encodeTemp = [&]() -> bool {
        ComPtr<IWICStream> stream;
        if (FAILED(factory->CreateStream(&stream)) ||
            FAILED(stream->InitializeFromFilename(tempPath.c_str(), GENERIC_WRITE))) {
            return false;
        }
        ComPtr<IWICBitmapEncoder> encoder;
        if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
            FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache))) {
            return false;
        }
        ComPtr<IWICBitmapFrameEncode> encoderFrame;
        ComPtr<IPropertyBag2> properties;
        WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppPBGRA;
        return SUCCEEDED(encoder->CreateNewFrame(&encoderFrame, &properties)) &&
               SUCCEEDED(encoderFrame->Initialize(properties.Get())) &&
               SUCCEEDED(encoderFrame->SetSize(outSize, outSize)) &&
               SUCCEEDED(encoderFrame->SetPixelFormat(&pixelFormat)) &&
               SUCCEEDED(encoderFrame->WriteSource(canvas.Get(), nullptr)) &&
               SUCCEEDED(encoderFrame->Commit()) && SUCCEEDED(encoder->Commit());
    };
    if (!encodeTemp()) {
        DeleteFileW(tempPath.c_str());
        return false;
    }

    // Replace the PNG directly so an existing override remains intact if the
    // rename fails. Stale JPG copies are lower priority and can be removed
    // after the new PNG is safely in place.
    if (!MoveFileExW(tempPath.c_str(), destPath.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tempPath.c_str());
        return false;
    }
    DeleteFileW((destDir + L"icon.jpg").c_str());
    DeleteFileW((destDir + L"icon.jpeg").c_str());
    return true;
}

} // namespace prismshift
