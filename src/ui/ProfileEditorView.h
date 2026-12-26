#pragma once

#include "profiles/ColorProfile.h"
#include "ui/Anim.h"
#include "ui/Renderer.h"
#include "ui/HotkeyCapture.h"
#include "utilities/AppIcon.h"
#include <windows.h>
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace prismshift {

// Detail pane for a single profile.
class ProfileEditorView {
public:
    using SaveCallback = std::function<void(const ColorProfile& updated)>;
    using PreviewCallback = std::function<void(const ColorProfile& preview)>;
    using CompareCallback = std::function<void(bool comparing)>; // true = baseline
    using HotkeyCallback = std::function<void(const std::wstring& profileId)>;
    using ActionCallback = std::function<void()>;
    using ScalingSupportCallback = std::function<bool(int width, int height)>;

    enum class EditorTab {
        Display,
        Channels,
        Color,
        Utilities,
        Resolution
    };

    // Rows in the Utilities tab that open a choice menu.
    enum class UtilitiesControl {
        ScreenshotsEnabled,
        AutoCopyScreenshot,
        ScreenshotClickAction
    };

    using UtilitiesMenuCallback = std::function<void(UtilitiesControl control)>;

    ProfileEditorView();
    ~ProfileEditorView() = default;

    void SetCallbacks(SaveCallback onSave, PreviewCallback onPreview,
                      CompareCallback onCompare = nullptr, HotkeyCallback onHotkey = nullptr) {
        m_onSave = std::move(onSave);
        m_onPreview = std::move(onPreview);
        m_onCompare = std::move(onCompare);
        m_onHotkey = std::move(onHotkey);
    }

    void SetUtilitiesMenuCallback(UtilitiesMenuCallback callback) {
        m_onUtilitiesMenu = std::move(callback);
    }

    // Global Settings values shown next to "Don't override" rows in Utilities.
    void SetGlobalScreenshotSettings(bool enabled, bool autoCopy,
                                     ScreenshotClickAction clickAction);

    // Profile-specific override setters used by the choice menus. Empty values
    // clear the override so the global Settings value applies.
    void SetScreenshotsEnabledOverride(std::optional<bool> value);
    void SetAutoCopyScreenshotOverride(std::optional<bool> value);
    void SetScreenshotClickActionOverride(std::optional<ScreenshotClickAction> value);

    // Fired before a custom profile icon is replaced or removed so the shell
    // can release cached bitmaps that may still hold the old file open.
    void SetIconChangingCallback(ActionCallback callback) {
        m_onIconChanging = std::move(callback);
    }

    // Fired after a custom profile icon is applied or reset, so the shell can
    // refresh any cached icon bitmaps it holds.
    void SetIconChangedCallback(ActionCallback callback) {
        m_onIconChanged = std::move(callback);
    }

    // True while the custom-icon manager overlay is capturing input.
    [[nodiscard]] bool IsIconManagerOpen() const { return m_iconManager.active; }

    // Dismisses the icon manager without applying the pending edit (Cancel,
    // Escape, or when the pane is hidden).
    void CloseIconManager();

    // Non-owning monitor baseline used for the hold-to-compare button.
    void SetMonitorProfile(const ColorProfile* monitorProfile) { m_monitorProfile = monitorProfile; }

    // Color values stay editable even when the engine cannot preview their
    // fullscreen matrix effect.
    void SetColorEffectsAvailable(bool available) { m_colorEffectsAvailable = available; }
    [[nodiscard]] bool AreColorEffectsAvailable() const { return m_colorEffectsAvailable; }

    [[nodiscard]] bool IsComparing() const { return m_isComparing; }
    [[nodiscard]] bool IsEditingName() const { return m_editingName; }
    [[nodiscard]] bool IsDirty() const;
    [[nodiscard]] bool IsListeningForHotkey() const;
    [[nodiscard]] EditorTab GetActiveTab() const { return m_activeTab; }
    void SetTab(EditorTab tab);

    void LoadProfile(const ColorProfile& profile);
    void SetAvailableResolutions(std::vector<ResolutionProfile> resolutions);
    void SetResolutionPickerCallback(ActionCallback callback) {
        m_onResolutionPicker = std::move(callback);
    }
    void SetScalingPickerCallback(ActionCallback callback) {
        m_onScalingPicker = std::move(callback);
    }
    void SetScalingSupportCallback(ScalingSupportCallback callback) {
        m_onScalingSupport = std::move(callback);
    }
    void SetResolutionProfile(const ResolutionProfile& profile) {
        m_editingProfile.resolutionProfile = profile;
    }
    void SetResolutionScaling(ResolutionScaling scaling) {
        if (m_editingProfile.resolutionProfile) {
            m_editingProfile.resolutionProfile->scaling = scaling;
        }
    }
    void SetScalingModesSupported(bool supported) {
        m_scalingModesSupported = supported;
    }
    [[nodiscard]] const ColorProfile& GetEditingProfile() const { return m_editingProfile; }

    // Commits the current edits through the save callback. Returns false when
    // there is nothing to save or no callback is wired.
    bool Save();

    void Paint(Renderer& r, const RECT& rcBounds);

    bool OnMouseMove(POINT pt, const RECT& rcBounds);
    bool OnLButtonDown(POINT pt, const RECT& rcBounds);
    bool OnLButtonUp(POINT pt, const RECT& rcBounds);
    bool OnChar(wchar_t ch);
    bool OnKeyDown(WPARAM wParam);
    bool OnKeyUp(WPARAM wParam);

    bool TickAnimations(float dt);
    [[nodiscard]] bool HasActiveAnimations() const;
    void ResetHover();

private:
    enum class SliderId {
        None,
        Brightness,
        Contrast,
        Gamma,
        Red,
        Green,
        Blue,
        Saturation,
        Vibrance,
        Hue
    };

    struct SliderLayout {
        SliderId id = SliderId::None;
        RECT rcRow{};
        RECT rcTrack{};
        RECT rcThumb{};
        RECT rcValue{};
        std::wstring label;
        std::wstring valueStr;
        std::wstring minStr;
        std::wstring maxStr;
        double minVal = 0.0;
        double maxVal = 1.0;
        double currentVal = 0.0;
        double neutralVal = 0.0;
    };

    [[nodiscard]] std::array<SliderId, 3> GetActiveSliders(size_t& count) const;
    [[nodiscard]] SliderLayout GetSliderLayout(SliderId id, int index,
                                               const RECT& rcBounds) const;
    [[nodiscard]] RECT GetContentRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetCardRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetToggleRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetNameRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetAvatarRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetResetIconRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetResetBtnRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetSaveBtnRect(const RECT& rcBounds) const;
    [[nodiscard]] RECT GetCompareBtnRect(const RECT& rcBounds) const;
    [[nodiscard]] bool CanCompare() const;
    [[nodiscard]] bool ShowCompare(const RECT& rcBounds) const;

    void DrawHero(Renderer& r, const RECT& rcBounds);
    void DrawSlider(Renderer& r, const SliderLayout& layout, int sliderIndex);
    void DrawFooter(Renderer& r, const RECT& rcBounds);
    bool ApplySliderValue(SliderId id, double newVal);
    void FlushPendingSliderPreview();

    // ---- Utilities tab ----
    enum class UtilityRowId {
        ScreenshotHotkey,
        ScreenshotsEnabled,
        AutoCopyScreenshot,
        ScreenshotClickAction
    };

    struct UtilityRowLayout {
        UtilityRowId id = UtilityRowId::ScreenshotHotkey;
        RECT rcRow{};
        RECT rcControl{};
        int animIndex = 0;
        int titleLines = 1;
        int descLines = 1;
    };

    struct UtilityLayout {
        RECT rcLabel{};
        RECT rcCard{};
        std::vector<UtilityRowLayout> rows;
    };

    [[nodiscard]] UtilityLayout BuildUtilitiesLayout(const RECT& rcBounds) const;
    [[nodiscard]] std::wstring UtilityTitle(UtilityRowId id) const;
    [[nodiscard]] std::wstring UtilityDescription(UtilityRowId id) const;
    [[nodiscard]] std::wstring UtilityValueLabel(UtilityRowId id) const;
    [[nodiscard]] bool IsAutoCopyEffectivelyOn() const;

    // ---- Custom icon manager ----
    // A photo-editor style sheet: a grid preview with the kept region lit and
    // the cropped-away region faded, plus an "Automate" panel of fit options.
    struct IconManagerLayout {
        RECT card{};
        RECT preview{};
        RECT options[3]{};
        RECT cancel{};
        RECT apply{};
    };

    struct IconManagerState {
        bool active = false;
        std::wstring sourcePath;
        ProfileIconFit fit = ProfileIconFit::CropSquare;
        int hoverOption = -1;
        bool hoverCancel = false;
        bool hoverApply = false;
        std::wstring message;
        // Normalised position (0..1) of the kept square within the image; 0.5
        // is centred. Only meaningful while there is slack to travel.
        float offsetX = 0.5f;
        float offsetY = 0.5f;
        bool dragging = false;
        POINT dragOrigin{};
        float dragStartOffsetX = 0.5f;
        float dragStartOffsetY = 0.5f;
        Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
        ID2D1RenderTarget* bitmapTarget = nullptr;
    };

    // Resolved geometry of the preview: where the image is drawn and where the
    // movable kept-square currently sits (all in DIPs).
    struct IconPreviewGeometry {
        float imageLeft = 0.0f;
        float imageTop = 0.0f;
        float imageWidth = 0.0f;
        float imageHeight = 0.0f;
        float keptLeft = 0.0f;
        float keptTop = 0.0f;
        float keptSide = 0.0f;
        float slackX = 0.0f; // horizontal room the kept square can travel
        float slackY = 0.0f;
        bool valid = false;
    };

    [[nodiscard]] IconManagerLayout GetIconManagerLayout(const RECT& rcBounds) const;
    [[nodiscard]] IconPreviewGeometry GetIconPreviewGeometry(
        const IconManagerLayout& layout) const;
    void OpenIconManager(const std::wstring& sourcePath);
    void ApplyIconManager();
    void DrawIconManager(Renderer& r, const RECT& rcBounds);

    ColorProfile m_originalProfile;
    ColorProfile m_editingProfile;
    const ColorProfile* m_monitorProfile = nullptr;

    SaveCallback m_onSave;
    PreviewCallback m_onPreview;
    CompareCallback m_onCompare;
    HotkeyCallback m_onHotkey;
    UtilitiesMenuCallback m_onUtilitiesMenu;
    ActionCallback m_onIconChanging;
    ActionCallback m_onIconChanged;
    ActionCallback m_onResolutionPicker;
    ActionCallback m_onScalingPicker;
    ScalingSupportCallback m_onScalingSupport;

    EditorTab m_activeTab = EditorTab::Display;
    SliderId m_draggingSlider = SliderId::None;

    int m_hoverSlider = -1;
    int m_hoverUtilityRow = -1;
    int m_hoverUtilityControl = -1;
    bool m_hoverToggle = false;
    bool m_hoverName = false;
    bool m_hoverAvatar = false;
    bool m_hoverIconReset = false;
    bool m_hoverReset = false;
    bool m_hoverSave = false;
    bool m_hoverCompare = false;
    bool m_hoverHotkey = false;
    bool m_editingName = false;
    bool m_isComparing = false;
    bool m_colorEffectsAvailable = false;
    bool m_sliderPreviewPending = false;
    std::vector<ResolutionProfile> m_availableResolutions;
    bool m_scalingModesSupported = false;

    bool m_globalScreenshotsEnabled = true;
    bool m_globalAutoCopy = true;
    ScreenshotClickAction m_globalClickAction = ScreenshotClickAction::OpenImage;

    Anim m_sliderHover[3];
    std::array<Anim, 4> m_utilityRowHover;
    std::array<Anim, 4> m_utilityControlHover;
    Anim m_toggleAnim;
    Anim m_toggleHover;
    Anim m_nameHover;
    Anim m_avatarHover;
    Anim m_heroGlowAnim;
    Anim m_iconResetHover;
    Anim m_resetHover;
    Anim m_saveHover;
    Anim m_compareHover;
    Anim m_hotkeyHover;
    Anim m_dirtyAnim;

    IconManagerState m_iconManager;

    // Hotkey capture component
    HotkeyCapture m_screenshotHotkeyCapture;
};

} // namespace prismshift
