#include "gui/GuiProjectModel.h"

#include "core/BuildPipeline.h"
#include "core/IconGenerator.h"
#include "core/Logging.h"
#include "core/ProcessRunner.h"
#include "core/Toolchain.h"

#include <Windows.h>
#include <CommCtrl.h>
#include <Dwmapi.h>
#include <ShObjIdl.h>
#include <Shellapi.h>
#include <Uxtheme.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace lw::web2android::gui {
namespace {

constexpr wchar_t kClassName[] = L"lw.Web2Android.Packer";
constexpr COLORREF kBackground = RGB(244, 247, 252);
constexpr COLORREF kCard = RGB(255, 255, 255);
constexpr COLORREF kPrimary = RGB(39, 94, 246);
constexpr COLORREF kPrimaryPressed = RGB(30, 78, 220);
constexpr COLORREF kText = RGB(28, 39, 60);
constexpr COLORREF kMuted = RGB(101, 116, 139);
constexpr COLORREF kBorder = RGB(218, 226, 238);
constexpr COLORREF kHeader = RGB(234, 241, 255);
constexpr COLORREF kSuccess = RGB(17, 142, 86);
constexpr COLORREF kFailure = RGB(194, 48, 48);

enum ControlId {
    kModeLocal = 100,
    kModeRemote,
    kSource,
    kBrowseSource,
    kName,
    kPackage,
    kIcon,
    kBrowseIcon,
    kRestoreDefaultIcon,
    kIconHint,
    kVersionName,
    kVersionCode,
    kOrientation,
    kFullscreen,
    kAllowHttp,
    kOutput,
    kBrowseOutput,
    kBuild,
    kToolchainStatus,
    kInstallToolchain,
    kSourceLabel,
    kModeHint,
    kHeaderTitle,
    kHeaderSubtitle,
    kHeaderVersion,
    kSourceSectionTitle,
    kSupportTitle,
    kSupportCaption,
    kGitHubProject,
    kLatestRelease,
    kSettingsSectionTitle,
    kNameLabel,
    kPackageLabel,
    kAppIconLabel,
    kVersionNameLabel,
    kVersionCodeLabel,
    kOrientationLabel,
    kOutputLabel,
    kSigningHint,
    kSystemIntegrationLabel,
    kReceiveSharedText,
    kOpenExternalFiles,
    kExternalPresetLabel,
    kExternalPreset,
    kExternalHint,
    kExportFiles,
    kPublicDownloads,
};

enum class FontRole { Title, Section, Body, Small };

struct ControlLayout {
    HWND control = nullptr;
    RECT logical{};
    FontRole font = FontRole::Body;
};

struct State {
    HWND window = nullptr;
    UINT dpi = 96;
    HFONT titleFont = nullptr;
    HFONT sectionFont = nullptr;
    HFONT bodyFont = nullptr;
    HFONT smallFont = nullptr;
    HBRUSH backgroundBrush = nullptr;
    HBRUSH cardBrush = nullptr;
    HBITMAP iconPreview = nullptr;
    HBITMAP sponsorQr = nullptr;
    std::vector<ControlLayout> controls;
    GuiEnvironment environment;
    RECT leftCard{};
    RECT rightCard{};
    RECT iconPreviewRect{};
    RECT sponsorRect{};
    RECT sponsorDivider{};
    RECT statusRect{};
    std::wstring status = L"准备就绪 · 请选择网页来源和 APK 输出目录";
    COLORREF statusColor = kSuccess;
    COLORREF iconHintColor = kMuted;
    bool busy = false;
};

struct BuildCompletion {
    bool success = false;
    BuildResult result;
    std::wstring error;
};

constexpr UINT kBuildProgressMessage = WM_APP + 1;
constexpr UINT kBuildFinishedMessage = WM_APP + 2;
constexpr UINT kToolchainFinishedMessage = WM_APP + 3;
constexpr UINT_PTR kIconValidationTimer = 1;
constexpr int kSponsorResourceId = 201;
constexpr int kApplicationIconResourceId = 101;
constexpr wchar_t kGitHubProjectUrl[] = L"https://github.com/lxw112190/lw.Web2Android";
constexpr wchar_t kLatestReleaseUrl[] = L"https://github.com/lxw112190/lw.Web2Android/releases";

int Scale(int value, UINT dpi) { return MulDiv(value, static_cast<int>(dpi), 96); }

RECT ScaleRect(RECT value, UINT dpi) {
    return {Scale(value.left, dpi), Scale(value.top, dpi), Scale(value.right, dpi), Scale(value.bottom, dpi)};
}

int Unscale(int value, UINT dpi) { return MulDiv(value, 96, static_cast<int>(dpi)); }

RECT MakeRect(int x, int y, int width, int height) {
    return {x, y, x + width, y + height};
}

HFONT MakeFont(int height, int weight, UINT dpi) {
    return CreateFontW(-Scale(height, dpi), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

HFONT FontForRole(const State& state, FontRole role) {
    switch (role) {
        case FontRole::Title: return state.titleFont;
        case FontRole::Section: return state.sectionFont;
        case FontRole::Small: return state.smallFont;
        default: return state.bodyFont;
    }
}

void RecreateFonts(State& state) {
    const auto oldTitle = state.titleFont;
    const auto oldSection = state.sectionFont;
    const auto oldBody = state.bodyFont;
    const auto oldSmall = state.smallFont;
    state.titleFont = MakeFont(30, FW_SEMIBOLD, state.dpi);
    state.sectionFont = MakeFont(18, FW_SEMIBOLD, state.dpi);
    state.bodyFont = MakeFont(16, FW_NORMAL, state.dpi);
    state.smallFont = MakeFont(14, FW_NORMAL, state.dpi);
    for (const auto& item : state.controls) {
        SendMessageW(item.control, WM_SETFONT, reinterpret_cast<WPARAM>(FontForRole(state, item.font)), TRUE);
    }
    if (oldTitle) DeleteObject(oldTitle);
    if (oldSection) DeleteObject(oldSection);
    if (oldBody) DeleteObject(oldBody);
    if (oldSmall) DeleteObject(oldSmall);
}

void LayoutControls(const State& state) {
    for (const auto& item : state.controls) {
        const auto rect = ScaleRect(item.logical, state.dpi);
        MoveWindow(item.control, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE);
    }
}

void SetControlRect(State& state, int id, RECT logical) {
    const auto control = GetDlgItem(state.window, id);
    if (!control) return;
    const auto item = std::find_if(state.controls.begin(), state.controls.end(),
                                   [control](const ControlLayout& value) {
                                       return value.control == control;
                                   });
    if (item != state.controls.end()) item->logical = logical;
}

void SetControlRect(State& state, int id, int x, int y, int width, int height) {
    SetControlRect(state, id, MakeRect(x, y, width, height));
}

const ControlLayout* FindControlLayout(const State& state, int id) {
    const auto control = GetDlgItem(state.window, id);
    const auto item = std::find_if(state.controls.begin(), state.controls.end(),
                                   [control](const ControlLayout& value) {
                                       return value.control == control;
                                   });
    return item == state.controls.end() ? nullptr : &*item;
}

bool ContainsRect(const RECT& outer, const RECT& inner) {
    return inner.left >= outer.left && inner.top >= outer.top &&
           inner.right <= outer.right && inner.bottom <= outer.bottom;
}

bool ValidateLayout(const State& state) {
    const auto build = FindControlLayout(state, kBuild);
    const auto browseIcon = FindControlLayout(state, kBrowseIcon);
    const auto restoreIcon = FindControlLayout(state, kRestoreDefaultIcon);
    const auto githubProject = FindControlLayout(state, kGitHubProject);
    const auto latestRelease = FindControlLayout(state, kLatestRelease);
    const auto statusWidth = state.statusRect.right - state.statusRect.left;
    const auto cardsWidth = state.rightCard.right - state.leftCard.left;
    const bool keyControlsExist = GetDlgItem(state.window, kSource) &&
                                  GetDlgItem(state.window, kName) &&
                                  GetDlgItem(state.window, kBuild) &&
                                  GetDlgItem(state.window, kReceiveSharedText) &&
                                  GetDlgItem(state.window, kExternalPreset);
    const auto windowStyle = static_cast<DWORD>(GetWindowLongPtrW(state.window, GWL_STYLE));
    return keyControlsExist && (windowStyle & (WS_MAXIMIZEBOX | WS_THICKFRAME)) == 0 &&
           state.sponsorQr &&
           state.leftCard.right < state.rightCard.left &&
           state.leftCard.top == state.rightCard.top &&
           state.leftCard.bottom == state.rightCard.bottom &&
           ContainsRect(state.leftCard, state.sponsorRect) &&
           githubProject && latestRelease &&
           ContainsRect(state.leftCard, githubProject->logical) &&
           ContainsRect(state.leftCard, latestRelease->logical) &&
           ContainsRect(state.rightCard, state.iconPreviewRect) &&
           build && build->logical.left == state.leftCard.left &&
           build->logical.right == state.rightCard.right &&
           browseIcon && restoreIcon &&
           restoreIcon->logical.top - browseIcon->logical.bottom >= 4 &&
           statusWidth == cardsWidth;
}

void LayoutInterface(State& state) {
    RECT physicalClient{};
    GetClientRect(state.window, &physicalClient);
    const auto width = Unscale(physicalClient.right - physicalClient.left, state.dpi);
    const auto height = Unscale(physicalClient.bottom - physicalClient.top, state.dpi);

    constexpr int margin = 24;
    constexpr int gap = 16;
    constexpr int headerHeight = 84;
    constexpr int buildHeight = 44;
    const auto statusHeight = 22;
    const auto statusTop = height - margin - statusHeight;
    const auto buildTop = statusTop - 7 - buildHeight;
    const auto cardsTop = headerHeight + 12;
    const auto cardsBottom = buildTop - 10;
    const auto contentWidth = width - margin * 2;
    const auto availableColumns = contentWidth - gap;
    const auto leftWidth = std::clamp(availableColumns * 35 / 100, 300, 360);
    const auto rightWidth = availableColumns - leftWidth;
    state.leftCard = MakeRect(margin, cardsTop, leftWidth, cardsBottom - cardsTop);
    state.rightCard = MakeRect(margin + leftWidth + gap, cardsTop,
                               rightWidth, cardsBottom - cardsTop);
    state.statusRect = MakeRect(margin, statusTop, contentWidth, statusHeight);

    SetControlRect(state, kHeaderTitle, margin + 6, 18, 390, 38);
    SetControlRect(state, kHeaderSubtitle, margin + 7, 56, 520, 22);
    SetControlRect(state, kHeaderVersion, width - margin - 100, 31, 100, 22);

    const int leftX = static_cast<int>(state.leftCard.left) + 16;
    const int leftRight = static_cast<int>(state.leftCard.right) - 16;
    const int leftInnerWidth = leftRight - leftX;
    const int leftY = static_cast<int>(state.leftCard.top);
    const auto sourceRadioTop = leftY + 46;
    const auto sourceLabelTop = leftY + 82;
    const auto sourceEditTop = leftY + 106;
    const auto allowHttpTop = leftY + 146;
    const auto dividerTop = leftY + 184;
    const auto supportTitleTop = leftY + 200;
    SetControlRect(state, kSourceSectionTitle, leftX, leftY + 10, leftInnerWidth, 26);
    SetControlRect(state, kModeLocal, leftX, sourceRadioTop, 142, 24);
    SetControlRect(state, kModeRemote, leftX + 148, sourceRadioTop,
                   std::max(96, leftInnerWidth - 148), 24);
    SetControlRect(state, kSourceLabel, leftX, sourceLabelTop, 72, 20);
    SetControlRect(state, kModeHint, leftX + 76, sourceLabelTop,
                   std::max(120, leftInnerWidth - 76), 20);

    const auto sourceButtonWidth = 82;
    SetControlRect(state, kSource, leftX, sourceEditTop,
                   leftInnerWidth - sourceButtonWidth - 8, 30);
    SetControlRect(state, kBrowseSource, leftRight - sourceButtonWidth, sourceEditTop,
                   sourceButtonWidth, 30);
    SetControlRect(state, kAllowHttp, leftX, allowHttpTop, leftInnerWidth, 24);
    state.sponsorDivider = MakeRect(leftX, dividerTop, leftInnerWidth, 1);
    SetControlRect(state, kSupportTitle, leftX, supportTitleTop, leftInnerWidth, 22);

    auto qrSize = 220;
    const auto qrTop = leftY + 228;
    const auto captionHeight = 38;
    const auto supportButtonHeight = 30;
    const int availableQrHeight = static_cast<int>(state.leftCard.bottom) - 8 -
                                  captionHeight - supportButtonHeight - 10 - qrTop;
    qrSize = std::clamp(std::min(qrSize, availableQrHeight), 120, 220);
    state.sponsorRect = MakeRect(state.leftCard.left + (leftWidth - qrSize) / 2,
                                 qrTop, qrSize, qrSize);
    SetControlRect(state, kSupportCaption, leftX, state.sponsorRect.bottom + 4,
                   leftInnerWidth, captionHeight);
    const auto supportButtonsTop = state.sponsorRect.bottom + 4 + captionHeight + 6;
    const auto supportButtonWidth = (leftInnerWidth - 8) / 2;
    SetControlRect(state, kGitHubProject, leftX, supportButtonsTop,
                   supportButtonWidth, supportButtonHeight);
    SetControlRect(state, kLatestRelease, leftX + supportButtonWidth + 8, supportButtonsTop,
                   leftInnerWidth - supportButtonWidth - 8, supportButtonHeight);

    const int rightX = static_cast<int>(state.rightCard.left) + 16;
    const int rightRight = static_cast<int>(state.rightCard.right) - 16;
    const int rightInnerWidth = rightRight - rightX;
    const int rightY = static_cast<int>(state.rightCard.top);
    constexpr int editHeight = 30;
    const auto nameLabelTop = rightY + 40;
    const auto nameEditTop = rightY + 60;
    const auto packageLabelTop = rightY + 104;
    const auto packageEditTop = rightY + 124;
    const auto iconLabelTop = rightY + 172;
    const auto iconContentTop = rightY + 192;
    SetControlRect(state, kSettingsSectionTitle, rightX, rightY + 10, rightInnerWidth, 24);
    SetControlRect(state, kNameLabel, rightX, nameLabelTop, rightInnerWidth, 18);
    SetControlRect(state, kName, rightX, nameEditTop, rightInnerWidth, editHeight);
    SetControlRect(state, kPackageLabel, rightX, packageLabelTop, rightInnerWidth, 18);
    SetControlRect(state, kPackage, rightX, packageEditTop, rightInnerWidth, editHeight);
    SetControlRect(state, kAppIconLabel, rightX, iconLabelTop, rightInnerWidth, 18);

    constexpr int previewSize = 60;
    state.iconPreviewRect = MakeRect(rightX, iconContentTop, previewSize, previewSize);
    const auto actionWidth = 82;
    const auto actionX = rightRight - actionWidth;
    const int iconPathX = static_cast<int>(state.iconPreviewRect.right) + 10;
    SetControlRect(state, kIcon, iconPathX, iconContentTop,
                   std::max(110, actionX - 8 - iconPathX), editHeight);
    SetControlRect(state, kBrowseIcon, actionX, iconContentTop, actionWidth, editHeight);
    SetControlRect(state, kIconHint, iconPathX, iconContentTop + 32,
                   std::max(110, actionX - 8 - iconPathX), 22);
    SetControlRect(state, kRestoreDefaultIcon, actionX, iconContentTop + 36, actionWidth, 26);

    const auto versionTop = rightY + 270;
    const auto rowGap = 10;
    const auto versionNameWidth = std::max(110, rightInnerWidth * 24 / 100);
    const auto versionCodeWidth = std::max(84, rightInnerWidth * 18 / 100);
    const auto orientationWidth = std::max(118, rightInnerWidth * 24 / 100);
    const auto versionCodeX = rightX + versionNameWidth + rowGap;
    const auto orientationX = versionCodeX + versionCodeWidth + rowGap;
    const auto fullscreenX = orientationX + orientationWidth + rowGap;
    SetControlRect(state, kVersionNameLabel, rightX, versionTop,
                   versionNameWidth, 18);
    SetControlRect(state, kVersionName, rightX, versionTop + 18,
                   versionNameWidth, editHeight);
    SetControlRect(state, kVersionCodeLabel, versionCodeX, versionTop,
                   versionCodeWidth, 18);
    SetControlRect(state, kVersionCode, versionCodeX, versionTop + 18,
                   versionCodeWidth, editHeight);
    SetControlRect(state, kOrientationLabel, orientationX, versionTop,
                   orientationWidth, 18);
    SetControlRect(state, kOrientation, orientationX, versionTop + 18,
                   orientationWidth, 160);
    SetControlRect(state, kFullscreen, fullscreenX, versionTop + 20,
                   std::max(88, rightRight - fullscreenX), 24);

    const auto integrationTop = rightY + 334;
    SetControlRect(state, kSystemIntegrationLabel, rightX, integrationTop, rightInnerWidth, 20);
    SetControlRect(state, kReceiveSharedText, rightX, integrationTop + 24,
                   rightInnerWidth / 2, 24);
    SetControlRect(state, kOpenExternalFiles, rightX + rightInnerWidth / 2, integrationTop + 24,
                   rightInnerWidth / 2, 24);
    SetControlRect(state, kExternalPresetLabel, rightX, integrationTop + 54, 72, 20);
    SetControlRect(state, kExternalPreset, rightX + 78, integrationTop + 50,
                   std::min(220, rightInnerWidth - 78), 140);
    SetControlRect(state, kExternalHint, rightX, integrationTop + 82, rightInnerWidth, 20);
    SetControlRect(state, kExportFiles, rightX, integrationTop + 103, rightInnerWidth / 2, 24);
    SetControlRect(state, kPublicDownloads, rightX + rightInnerWidth / 2, integrationTop + 103,
                   rightInnerWidth / 2, 24);

    const auto outputTop = rightY + 468;
    SetControlRect(state, kOutputLabel, rightX, outputTop, rightInnerWidth, 18);
    SetControlRect(state, kOutput, rightX, outputTop + 18,
                   rightInnerWidth - actionWidth - 8, editHeight);
    SetControlRect(state, kBrowseOutput, actionX, outputTop + 18,
                   actionWidth, editHeight);
    SetControlRect(state, kSigningHint, rightX, rightY + 522, rightInnerWidth, 20);
    ShowWindow(GetDlgItem(state.window, kSigningHint), SW_SHOW);
    const auto toolchainTop = rightY + 544;
    SetControlRect(state, kToolchainStatus, rightX, toolchainTop,
                   rightInnerWidth - 132, 28);
    SetControlRect(state, kInstallToolchain, rightRight - 124, toolchainTop - 2,
                   124, 30);

    SetControlRect(state, kBuild, margin, buildTop, contentWidth, buildHeight);
    LayoutControls(state);
    InvalidateRect(state.window, nullptr, TRUE);
}

void CenterWindowInWorkArea(HWND window) {
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo{sizeof(monitorInfo)};
    RECT windowRect{};
    if (!monitor || !GetMonitorInfoW(monitor, &monitorInfo) || !GetWindowRect(window, &windowRect)) return;

    const auto windowWidth = windowRect.right - windowRect.left;
    const auto windowHeight = windowRect.bottom - windowRect.top;
    const auto workWidth = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
    const auto workHeight = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
    const auto x = monitorInfo.rcWork.left + (workWidth - windowWidth) / 2;
    const auto y = monitorInfo.rcWork.top + (workHeight - windowHeight) / 2;
    SetWindowPos(window, nullptr, x, y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

HWND AddControl(State& state, const wchar_t* kind, const wchar_t* text, DWORD style,
                int x, int y, int width, int height, int id = 0,
                FontRole font = FontRole::Body, DWORD extendedStyle = 0) {
    const auto control = CreateWindowExW(
        extendedStyle, kind, text, WS_CHILD | WS_VISIBLE | style,
        Scale(x, state.dpi), Scale(y, state.dpi), Scale(width, state.dpi), Scale(height, state.dpi),
        state.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!control) throw std::runtime_error("Unable to create a GUI control");
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(FontForRole(state, font)), TRUE);
    SetWindowTheme(control, L"Explorer", nullptr);
    state.controls.push_back({control, RECT{x, y, x + width, y + height}, font});
    return control;
}

HWND AddLabel(State& state, const wchar_t* text, int x, int y, int width, int height,
              int id = 0, FontRole font = FontRole::Body) {
    return AddControl(state, L"STATIC", text, SS_LEFT, x, y, width, height, id, font);
}

HWND AddEdit(State& state, const wchar_t* text, int x, int y, int width, int id,
             const wchar_t* cue = nullptr, DWORD extraStyle = 0) {
    const auto edit = AddControl(state, L"EDIT", text, WS_TABSTOP | ES_AUTOHSCROLL | extraStyle,
                                 x, y, width, 34, id, FontRole::Body, WS_EX_CLIENTEDGE);
    if (cue) SendMessageW(edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue));
    return edit;
}

HWND AddButton(State& state, const wchar_t* text, int x, int y, int width, int height, int id) {
    return AddControl(state, L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, x, y, width, height, id);
}

HWND AddCombo(State& state, int x, int y, int width, int id) {
    return AddControl(state, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_VSCROLL,
                      x, y, width, 180, id, FontRole::Body, WS_EX_CLIENTEDGE);
}

std::wstring Text(HWND window, int id) {
    const auto control = GetDlgItem(window, id);
    const auto length = GetWindowTextLengthW(control);
    std::wstring result(static_cast<std::size_t>(length) + 1U, L'\0');
    GetWindowTextW(control, result.data(), length + 1);
    result.resize(static_cast<std::size_t>(length));
    return result;
}

std::filesystem::path PickFolder(HWND owner, const wchar_t* title) {
    IFileDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return {};
    }
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dialog->SetTitle(title);
    std::filesystem::path result;
    if (SUCCEEDED(dialog->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                result = path;
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dialog->Release();
    return result;
}

std::filesystem::path PickPngFile(HWND owner) {
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dialog)))) return {};
    dialog->SetOptions(FOS_FORCEFILESYSTEM);
    COMDLG_FILTERSPEC filters[] = {{L"PNG 图像 (*.png)", L"*.png"}};
    dialog->SetFileTypes(1, filters);
    dialog->SetTitle(L"选择应用图标 PNG");
    std::filesystem::path result;
    if (SUCCEEDED(dialog->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dialog->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                result = path;
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dialog->Release();
    return result;
}

void RevealGeneratedApk(HWND owner, const std::filesystem::path& apk) {
    if (!std::filesystem::is_regular_file(apk)) {
        PackerLogger().Warn("Cannot reveal generated APK because it does not exist: " +
                            apk.u8string());
        return;
    }

    const auto parameters = std::wstring(L"/select,\"") + apk.wstring() + L"\"";
    SHELLEXECUTEINFOW execute{sizeof(execute)};
    execute.fMask = SEE_MASK_FLAG_NO_UI;
    execute.hwnd = owner;
    execute.lpVerb = L"open";
    execute.lpFile = L"explorer.exe";
    execute.lpParameters = parameters.c_str();
    execute.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&execute)) {
        PackerLogger().Info("Opened APK output folder and selected: " + apk.u8string());
    } else {
        PackerLogger().Warn("Unable to open APK output folder; Windows error " +
                            std::to_string(GetLastError()) + ": " + apk.u8string());
    }
}

void OpenWebPage(HWND owner, const wchar_t* url, const char* description) {
    SHELLEXECUTEINFOW execute{sizeof(execute)};
    execute.fMask = SEE_MASK_FLAG_NO_UI;
    execute.hwnd = owner;
    execute.lpVerb = L"open";
    execute.lpFile = url;
    execute.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&execute)) {
        PackerLogger().Info(std::string("Opened ") + description);
        return;
    }

    const auto error = GetLastError();
    PackerLogger().Warn(std::string("Unable to open ") + description +
                        "; Windows error " + std::to_string(error));
    MessageBoxW(owner, L"无法打开浏览器，请检查 Windows 默认浏览器设置。",
                L"无法打开链接", MB_OK | MB_ICONERROR);
}

HBITMAP CreateBitmapFromWicSource(IWICImagingFactory* factory, IWICBitmapSource* source,
                                  UINT pixelWidth, UINT pixelHeight, const char* context) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(source, pixelWidth, pixelHeight, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom))) {
        throw std::runtime_error(std::string("Unable to prepare ") + context);
    }

    const UINT stride = pixelWidth * 4U;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(stride) * pixelHeight);
    if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data()))) {
        throw std::runtime_error(std::string("Unable to read ") + context + " pixels");
    }
    for (std::size_t index = 0; index < pixels.size(); index += 4U) {
        const auto alpha = static_cast<unsigned int>(pixels[index + 3U]);
        for (std::size_t channel = 0; channel < 3U; ++channel) {
            const auto value = static_cast<unsigned int>(pixels[index + channel]);
            pixels[index + channel] = static_cast<std::uint8_t>(
                (value * alpha + 255U * (255U - alpha) + 127U) / 255U);
        }
        pixels[index + 3U] = 255U;
    }

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = static_cast<LONG>(pixelWidth);
    bitmapInfo.bmiHeader.biHeight = -static_cast<LONG>(pixelHeight);
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;
    void* bitmapPixels = nullptr;
    const auto bitmap = CreateDIBSection(nullptr, &bitmapInfo, DIB_RGB_COLORS,
                                         &bitmapPixels, nullptr, 0);
    if (!bitmap || !bitmapPixels) {
        throw std::runtime_error(std::string("Unable to create ") + context + " bitmap");
    }
    std::memcpy(bitmapPixels, pixels.data(), pixels.size());
    return bitmap;
}

HBITMAP CreateIconPreviewBitmap(const std::filesystem::path& source, UINT pixelSize) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) {
        throw std::runtime_error("Unable to create icon preview decoder");
    }
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(source.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnLoad, &decoder))) {
        throw std::runtime_error("Unable to decode icon preview");
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) {
        throw std::runtime_error("Unable to read icon preview frame");
    }
    return CreateBitmapFromWicSource(factory.Get(), frame.Get(), pixelSize, pixelSize,
                                     "icon preview");
}

HBITMAP CreateSponsorQrBitmap() {
    using Microsoft::WRL::ComPtr;
    const auto module = GetModuleHandleW(nullptr);
    const auto resource = FindResourceW(module, MAKEINTRESOURCEW(kSponsorResourceId), RT_RCDATA);
    if (!resource) throw std::runtime_error("Unable to find embedded sponsor QR resource");
    const auto resourceSize = SizeofResource(module, resource);
    const auto loaded = LoadResource(module, resource);
    auto* bytes = static_cast<BYTE*>(LockResource(loaded));
    if (!loaded || !bytes || resourceSize == 0) {
        throw std::runtime_error("Unable to read embedded sponsor QR resource");
    }

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapClipper> clipper;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(bytes, resourceSize)) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr,
                                                WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(factory->CreateBitmapClipper(&clipper))) {
        throw std::runtime_error("Unable to decode embedded sponsor QR resource");
    }

    UINT width = 0;
    UINT height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || width == 0 || height == 0) {
        throw std::runtime_error("Embedded sponsor QR resource has invalid dimensions");
    }
    const auto cropSize = std::min(width * 52U / 100U, height * 38U / 100U);
    WICRect crop{};
    crop.X = static_cast<INT>((width - cropSize) / 2U);
    crop.Y = static_cast<INT>(std::min(height * 23U / 100U, height - cropSize));
    crop.Width = static_cast<INT>(cropSize);
    crop.Height = static_cast<INT>(cropSize);
    if (FAILED(clipper->Initialize(frame.Get(), &crop))) {
        throw std::runtime_error("Unable to crop embedded sponsor QR resource");
    }
    return CreateBitmapFromWicSource(factory.Get(), clipper.Get(), 192, 192,
                                     "sponsor QR");
}

void DrawRoundedPanel(HDC dc, RECT rect, COLORREF fill, COLORREF border, int radius) {
    const auto fillBrush = CreateSolidBrush(fill);
    const auto borderPen = CreatePen(PS_SOLID, 1, border);
    const auto oldBrush = SelectObject(dc, fillBrush);
    const auto oldPen = SelectObject(dc, borderPen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(borderPen);
    DeleteObject(fillBrush);
}

void DrawIconPreview(HDC dc, const State& state) {
    const auto rect = ScaleRect(state.iconPreviewRect, state.dpi);
    DrawRoundedPanel(dc, rect, kCard, kBorder, Scale(10, state.dpi));
    if (!state.iconPreview) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, kMuted);
        SelectObject(dc, state.smallFont);
        auto textRect = rect;
        DrawTextW(dc, L"无预览", -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    BITMAP bitmap{};
    if (GetObjectW(state.iconPreview, sizeof(bitmap), &bitmap) == 0) return;
    const auto memoryDc = CreateCompatibleDC(dc);
    if (!memoryDc) return;
    const auto oldBitmap = SelectObject(memoryDc, state.iconPreview);
    const auto x = rect.left + (rect.right - rect.left - bitmap.bmWidth) / 2;
    const auto y = rect.top + (rect.bottom - rect.top - bitmap.bmHeight) / 2;
    BitBlt(dc, x, y, bitmap.bmWidth, bitmap.bmHeight, memoryDc, 0, 0, SRCCOPY);
    SelectObject(memoryDc, oldBitmap);
    DeleteDC(memoryDc);
}

void DrawSponsorQr(HDC dc, const State& state) {
    const auto rect = ScaleRect(state.sponsorRect, state.dpi);
    DrawRoundedPanel(dc, rect, kCard, kBorder, Scale(8, state.dpi));
    auto content = rect;
    const auto inset = Scale(4, state.dpi);
    InflateRect(&content, -inset, -inset);
    if (!state.sponsorQr) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, kMuted);
        SelectObject(dc, state.smallFont);
        DrawTextW(dc, L"二维码不可用", -1, &content,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }

    BITMAP bitmap{};
    if (GetObjectW(state.sponsorQr, sizeof(bitmap), &bitmap) == 0) return;
    const auto memoryDc = CreateCompatibleDC(dc);
    if (!memoryDc) return;
    const auto oldBitmap = SelectObject(memoryDc, state.sponsorQr);
    const auto oldMode = SetStretchBltMode(dc, HALFTONE);
    POINT oldOrigin{};
    SetBrushOrgEx(dc, content.left, content.top, &oldOrigin);
    StretchBlt(dc, content.left, content.top,
               content.right - content.left, content.bottom - content.top,
               memoryDc, 0, 0, bitmap.bmWidth, bitmap.bmHeight, SRCCOPY);
    SetBrushOrgEx(dc, oldOrigin.x, oldOrigin.y, nullptr);
    SetStretchBltMode(dc, oldMode);
    SelectObject(memoryDc, oldBitmap);
    DeleteDC(memoryDc);
}

void DrawOwnerButton(const DRAWITEMSTRUCT& item) {
    const bool primary = item.CtlID == kBuild;
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    COLORREF fill = kCard;
    COLORREF border = kBorder;
    COLORREF text = kText;
    if (primary) {
        fill = disabled ? RGB(151, 176, 242) : (pressed ? kPrimaryPressed : kPrimary);
        border = fill;
        text = RGB(255, 255, 255);
    } else if (disabled) {
        fill = RGB(245, 247, 250);
        text = kMuted;
    } else if (pressed) {
        fill = RGB(237, 242, 250);
    }
    const auto dpi = GetDpiForWindow(item.hwndItem);
    DrawRoundedPanel(item.hDC, item.rcItem, fill, border, Scale(primary ? 12 : 9, dpi));
    wchar_t caption[128]{};
    GetWindowTextW(item.hwndItem, caption, static_cast<int>(std::size(caption)));
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, text);
    SelectObject(item.hDC, reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0)));
    auto textRect = item.rcItem;
    DrawTextW(item.hDC, caption, -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void SetStatus(HWND window, const std::wstring& text, COLORREF color = kSuccess) {
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state) return;
    state->status = text;
    state->statusColor = color;
    const auto rect = ScaleRect(state->statusRect, state->dpi);
    RedrawWindow(window, &rect, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_NOCHILDREN);
}

void SetDynamicLabelText(HWND window, int id, const std::wstring& text) {
    const auto label = GetDlgItem(window, id);
    SetWindowTextW(label, text.c_str());
    RedrawWindow(label, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
}

void RefreshIconPreview(State& state) {
    const auto customPathText = Text(state.window, kIcon);
    const bool usesDefault = customPathText.empty();
    const auto source = usesDefault ? state.environment.defaultIcon
                                    : std::filesystem::path(customPathText);
    HBITMAP replacement = nullptr;
    std::wstring hint;
    COLORREF hintColor = kMuted;
    try {
        const auto info = IconGenerator::Inspect(source);
        const int previewWidth = static_cast<int>(state.iconPreviewRect.right -
                                                   state.iconPreviewRect.left);
        const int previewHeight = static_cast<int>(state.iconPreviewRect.bottom -
                                                    state.iconPreviewRect.top);
        const auto previewSize = std::max(24, std::min(previewWidth, previewHeight) - 8);
        replacement = CreateIconPreviewBitmap(source, static_cast<UINT>(Scale(previewSize, state.dpi)));
        if (usesDefault) {
            hint = L"使用内置默认图标 · 建议使用 512×512 或更高分辨率的正方形 PNG";
        } else {
            hint = L"已选择 " + std::to_wstring(info.width) + L"×" +
                   std::to_wstring(info.height) + L" PNG";
            hintColor = kSuccess;
        }
    } catch (const std::exception& error) {
        PackerLogger().Warn(std::string("Unable to preview app icon: ") + error.what());
        hint = usesDefault ? L"内置默认图标不可用，请重新下载完整发行包"
                           : L"图标不可用：请选择 192–4096 像素的正方形 PNG";
        hintColor = kFailure;
    }

    if (state.iconPreview) DeleteObject(state.iconPreview);
    state.iconPreview = replacement;
    state.iconHintColor = hintColor;
    SetDynamicLabelText(state.window, kIconHint, hint);
    EnableWindow(GetDlgItem(state.window, kRestoreDefaultIcon), !usesDefault);
    const auto previewRect = ScaleRect(state.iconPreviewRect, state.dpi);
    RedrawWindow(state.window, &previewRect, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_NOCHILDREN);
}

bool IsPlainHttpUrl(const std::wstring& value) {
    const auto first = value.find_first_not_of(L" \t\r\n");
    return first != std::wstring::npos && value.size() - first >= 7U &&
           CompareStringOrdinal(value.data() + first, 7, L"http://", 7, TRUE) == CSTR_EQUAL;
}

void EnableHttpForRemoteUrl(HWND window) {
    if (IsDlgButtonChecked(window, kModeRemote) != BST_CHECKED ||
        !IsPlainHttpUrl(Text(window, kSource)) ||
        IsDlgButtonChecked(window, kAllowHttp) == BST_CHECKED) {
        return;
    }
    CheckDlgButton(window, kAllowHttp, BST_CHECKED);
    SetStatus(window, L"已为 HTTP 地址开启明文访问 · 仅建议用于可信内网", RGB(180, 103, 0));
}

void UpdateExternalContentControls(HWND window) {
    const bool local = IsDlgButtonChecked(window, kModeLocal) == BST_CHECKED;
    if (!local) {
        CheckDlgButton(window, kReceiveSharedText, BST_UNCHECKED);
        CheckDlgButton(window, kOpenExternalFiles, BST_UNCHECKED);
    }
    EnableWindow(GetDlgItem(window, kReceiveSharedText), local);
    EnableWindow(GetDlgItem(window, kOpenExternalFiles), local);
    EnableWindow(GetDlgItem(window, kExportFiles), local);
    if (!local) CheckDlgButton(window, kExportFiles, BST_UNCHECKED);
    const bool openFiles = local &&
        IsDlgButtonChecked(window, kOpenExternalFiles) == BST_CHECKED;
    EnableWindow(GetDlgItem(window, kExternalPresetLabel), openFiles);
    EnableWindow(GetDlgItem(window, kExternalPreset), openFiles);
    std::wstring hint;
    if (!local) {
        hint = L"外部文件导入仅支持本地 Web 项目";
    } else if (!openFiles) {
        hint = L"勾选“打开文本 / 配置文件”后可选择允许的文件类型";
    } else {
        const auto preset = SendMessageW(GetDlgItem(window, kExternalPreset), CB_GETCURSEL, 0, 0);
        if (preset == 0) hint = L"TXT、Markdown、日志和 CSV 等常用文本文档";
        else if (preset == 2) hint = L"再包含 Vue、JS/TS、HTML/CSS、Python、Java 和 C/C++ 等源码";
        else hint = L"包含常用文本，以及 JSON、YAML、XML、INI 和 ENV 等配置文件";
    }
    SetDynamicLabelText(window, kExternalHint, hint);
}

void UpdateMode(HWND window) {
    const bool local = IsDlgButtonChecked(window, kModeLocal) == BST_CHECKED;
    SetDynamicLabelText(window, kSourceLabel, local ? L"网页目录" : L"在线网址");
    SetDynamicLabelText(window, kModeHint,
                        local ? L"HTML / Vue / React / Vite 构建目录"
                              : L"输入需要打开的在线网址");
    SendMessageW(GetDlgItem(window, kSource), EM_SETCUEBANNER, TRUE,
                 reinterpret_cast<LPARAM>(local ? L"例如：D:\\project\\dist"
                                                : L"例如：https://example.com 或 http://intranet.example.test"));
    EnableWindow(GetDlgItem(window, kBrowseSource), local);
    UpdateExternalContentControls(window);
    EnableHttpForRemoteUrl(window);
    InvalidateRect(window, nullptr, TRUE);
}

std::wstring ProgressText(int step, int total, const std::string& name) {
    std::wstring action;
    if (name == "Validate project") action = L"正在校验项目";
    else if (name == "Resolve locked Android toolchain") action = L"正在检查锁定工具链";
    else if (name == "Prepare isolated workspace") action = L"正在准备隔离工作目录";
    else if (name == "Copy web assets and generate Runtime config") action = L"正在复制网页资源";
    else if (name == "Generate Android manifest") action = L"正在生成 Android Manifest";
    else if (name == "Generate Android resources") action = L"正在生成 Android 资源";
    else if (name == "Compile resources with AAPT2") action = L"正在使用 AAPT2 编译资源";
    else if (name == "Link resource APK with AAPT2") action = L"正在链接资源 APK";
    else if (name == "Inject Web assets and precompiled Runtime DEX") action = L"正在注入网页资源与 Runtime DEX";
    else if (name == "Align unsigned APK") action = L"正在执行 APK 对齐";
    else if (name == "Resolve package signing identity") action = L"正在加载 Package 独立签名";
    else if (name == "Sign APK") action = L"正在签名 APK";
    else if (name == "Verify APK signature") action = L"正在验证 APK 签名";
    else if (name == "Publish APK and release metadata") action = L"正在发布 APK 与发行元数据";
    else action = L"构建完成";
    return L"[" + std::to_wstring(step) + L"/" + std::to_wstring(total) + L"] " + action + L"…";
}

std::filesystem::path CurrentExecutable() {
    std::wstring buffer(32768, L'\0');
    const auto length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) throw std::runtime_error("Unable to locate the GUI executable");
    buffer.resize(length);
    return std::filesystem::path(buffer);
}

void StartBuild(HWND window) {
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state || state->busy) return;
    try {
        GuiProjectInput input;
        input.remote = IsDlgButtonChecked(window, kModeRemote) == BST_CHECKED;
        if (input.remote) input.remoteUrl = WideToUtf8(Text(window, kSource));
        else input.sourceDirectory = std::filesystem::path(Text(window, kSource));
        input.name = WideToUtf8(Text(window, kName));
        input.packageName = WideToUtf8(Text(window, kPackage));
        const auto iconText = Text(window, kIcon);
        if (!iconText.empty()) input.icon = std::filesystem::path(iconText);
        input.versionName = WideToUtf8(Text(window, kVersionName));
        const auto versionCodeText = Text(window, kVersionCode);
        std::size_t consumed = 0;
        input.versionCode = std::stoi(versionCodeText, &consumed);
        if (consumed != versionCodeText.size()) throw std::runtime_error("Version Code must be an integer");
        const auto orientationIndex = SendMessageW(GetDlgItem(window, kOrientation), CB_GETCURSEL, 0, 0);
        input.orientation = orientationIndex == 1 ? "portrait" : orientationIndex == 2 ? "landscape" : "auto";
        input.fullscreen = IsDlgButtonChecked(window, kFullscreen) == BST_CHECKED;
        input.allowHttp = IsDlgButtonChecked(window, kAllowHttp) == BST_CHECKED;
        input.exportFiles = IsDlgButtonChecked(window, kExportFiles) == BST_CHECKED;
        input.publicDownloads = IsDlgButtonChecked(window, kPublicDownloads) == BST_CHECKED;
        input.receiveSharedText = IsDlgButtonChecked(window, kReceiveSharedText) == BST_CHECKED;
        input.openExternalFiles = IsDlgButtonChecked(window, kOpenExternalFiles) == BST_CHECKED;
        const auto presetIndex = SendMessageW(GetDlgItem(window, kExternalPreset), CB_GETCURSEL, 0, 0);
        input.externalContentPreset = presetIndex == 0 ? "text-basic"
                                      : presetIndex == 2 ? "code-config"
                                                         : "text-config";
        input.outputDirectory = std::filesystem::path(Text(window, kOutput));
        auto config = CreateProjectConfig(input, state->environment);
        PackerLogger().Info("GUI build requested for package " + config.packageName);
        BuildOptions options;
        options.runtimeDirectory = state->environment.runtimeDirectory;
        options.defaultIcon = state->environment.defaultIcon;
        if (!state->environment.toolchainDirectory.empty()) {
            options.androidSdk = state->environment.toolchainDirectory;
        }
        options.progress = [window](int step, int total, const std::string& name) {
            auto update = std::make_unique<std::wstring>(ProgressText(step, total, name));
            if (PostMessageW(window, kBuildProgressMessage, 0, reinterpret_cast<LPARAM>(update.get()))) {
                update.release();
            }
        };
        state->busy = true;
        EnableWindow(GetDlgItem(window, kBuild), FALSE);
        SetWindowTextW(GetDlgItem(window, kBuild), L"正在生成 APK…");
        SetStatus(window, L"正在准备 Android APK 构建任务…");
        std::thread([window, config = std::move(config), options = std::move(options)]() mutable {
            auto completion = std::make_unique<BuildCompletion>();
            try {
                completion->result = BuildPipeline::Build(config, options);
                completion->success = true;
            } catch (const std::exception& error) {
                completion->error = Utf8ToWide(error.what());
            } catch (...) {
                completion->error = L"发生未知构建错误";
            }
            if (PostMessageW(window, kBuildFinishedMessage, 0,
                             reinterpret_cast<LPARAM>(completion.get()))) {
                completion.release();
            }
        }).detach();
    } catch (const std::exception& error) {
        PackerLogger().Error(std::string("Unable to start GUI build: ") + error.what());
        const auto message = Utf8ToWide(error.what());
        SetStatus(window, L"生成失败：" + message, kFailure);
        MessageBoxW(window, message.c_str(), L"生成失败", MB_OK | MB_ICONERROR);
    }
}

void UpdateToolchainDisplay(State& state) {
    const bool ready = IsMinimalToolchainDirectory(state.environment.toolchainDirectory);
    const auto installedToolchain = state.environment.applicationRoot / "toolchain";
    const bool hasExistingToolchain =
        std::filesystem::is_directory(installedToolchain) &&
        (std::filesystem::is_regular_file(installedToolchain / "aapt2.exe") ||
         std::filesystem::is_directory(installedToolchain / "runtime"));
    SetDynamicLabelText(
        state.window, kToolchainStatus,
        ready ? L"工具链：最小工具链已就绪，可直接生成 APK"
              : hasExistingToolchain
                    ? L"工具链：Runtime 不兼容或文件损坏，请重新初始化"
                    : L"工具链：尚未初始化");
    SetWindowTextW(GetDlgItem(state.window, kInstallToolchain), ready ? L"已初始化" : L"初始化工具链");
    EnableWindow(GetDlgItem(state.window, kInstallToolchain), !ready && !state.busy);
}

void StartToolchainInstall(HWND window) {
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state || state->busy) return;
    const auto script = state->environment.applicationRoot / "tools" / "install-minimal-toolchain.ps1";
    if (!std::filesystem::is_regular_file(script)) {
        MessageBoxW(window, L"工具链初始化脚本不存在，请重新下载完整发行包。", L"无法初始化",
                    MB_OK | MB_ICONERROR);
        return;
    }
    const auto consent = MessageBoxW(
        window,
        L"将从 Android 和 Eclipse Adoptium 官方源下载锁定版本的 Android 构建组件与 Java 17 JRE。\n\n"
        L"继续前请阅读 Android SDK License：\nhttps://developer.android.com/studio/terms\n\n"
        L"点击“是”表示你已阅读并接受该许可，是否继续？",
        L"初始化最小工具链", MB_YESNO | MB_ICONINFORMATION | MB_DEFBUTTON2);
    if (consent != IDYES) return;

    PackerLogger().Info("GUI toolchain initialization accepted by the local user");

    const auto destination = state->environment.applicationRoot / "toolchain";
    auto parameters = std::wstring(L"-NoProfile -ExecutionPolicy Bypass -File \"") + script.wstring() +
                      L"\" -Destination \"" + destination.wstring() +
                      L"\" -AcceptAndroidSdkLicense -Force";
    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.fMask = SEE_MASK_NOCLOSEPROCESS;
    execute.hwnd = window;
    execute.lpVerb = L"open";
    execute.lpFile = L"powershell.exe";
    execute.lpParameters = parameters.c_str();
    execute.lpDirectory = state->environment.applicationRoot.c_str();
    execute.nShow = SW_SHOW;
    if (!ShellExecuteExW(&execute) || execute.hProcess == nullptr) {
        MessageBoxW(window, L"无法启动工具链初始化程序。", L"无法初始化", MB_OK | MB_ICONERROR);
        return;
    }

    state->busy = true;
    EnableWindow(GetDlgItem(window, kBuild), FALSE);
    EnableWindow(GetDlgItem(window, kInstallToolchain), FALSE);
    SetStatus(window, L"正在初始化最小工具链，请查看下载窗口…");
    std::thread([window, process = execute.hProcess]() {
        WaitForSingleObject(process, INFINITE);
        DWORD exitCode = 1;
        GetExitCodeProcess(process, &exitCode);
        CloseHandle(process);
        PostMessageW(window, kToolchainFinishedMessage, static_cast<WPARAM>(exitCode), 0);
    }).detach();
}

void BuildInterface(State& state) {
    AddLabel(state, L"lw.Web2Android", 0, 0, 360, 38, kHeaderTitle, FontRole::Title);
    AddLabel(state, L"网页项目 → Android APK", 0, 0, 520, 24,
             kHeaderSubtitle, FontRole::Small);
    const auto productVersion = std::wstring(L"v") + Utf8ToWide(LW_WEB2ANDROID_VERSION);
    AddControl(state, L"STATIC", productVersion.c_str(), SS_RIGHT, 0, 0, 92, 22,
               kHeaderVersion, FontRole::Small);

    AddLabel(state, L"01  网页来源", 0, 0, 200, 28,
             kSourceSectionTitle, FontRole::Section);
    AddControl(state, L"BUTTON", L"本地静态目录", WS_TABSTOP | BS_AUTORADIOBUTTON | WS_GROUP,
               0, 0, 145, 26, kModeLocal);
    AddControl(state, L"BUTTON", L"在线网址", WS_TABSTOP | BS_AUTORADIOBUTTON,
               0, 0, 120, 26, kModeRemote);
    CheckRadioButton(state.window, kModeLocal, kModeRemote, kModeLocal);
    AddLabel(state, L"网页目录", 0, 0, 90, 22, kSourceLabel, FontRole::Small);
    AddLabel(state, L"HTML / Vue / React / Vite 构建目录",
             0, 0, 260, 22, kModeHint, FontRole::Small);
    AddEdit(state, L"", 0, 0, 240, kSource, L"例如：D:\\project\\dist");
    AddButton(state, L"选择目录", 0, 0, 82, 30, kBrowseSource);
    AddControl(state, L"BUTTON", L"允许 HTTP（仅建议可信内网）", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 280, 24, kAllowHttp, FontRole::Small);
    AddLabel(state, L"支持项目持续维护", 0, 0, 260, 22,
             kSupportTitle, FontRole::Small);
    AddControl(state, L"STATIC", L"如果这个工具帮到了你，\r\n欢迎支持项目持续完善。",
               SS_CENTER, 0, 0, 260, 38, kSupportCaption, FontRole::Small);
    AddButton(state, L"GitHub 项目主页", 0, 0, 140, 30, kGitHubProject);
    AddButton(state, L"查看最新版本", 0, 0, 140, 30, kLatestRelease);

    AddLabel(state, L"02  应用设置", 0, 0, 200, 28,
             kSettingsSectionTitle, FontRole::Section);
    AddLabel(state, L"应用名称", 0, 0, 120, 22, kNameLabel, FontRole::Small);
    AddEdit(state, L"我的网页应用", 0, 0, 420, kName, L"显示在 Android 桌面上的名称");
    AddLabel(state, L"Package Name", 0, 0, 160, 22, kPackageLabel, FontRole::Small);
    AddEdit(state, L"com.example.myapp", 0, 0, 420, kPackage, L"例如：com.company.app");

    AddLabel(state, L"应用图标", 0, 0, 120, 22, kAppIconLabel, FontRole::Small);
    AddEdit(state, L"", 0, 0, 280, kIcon, L"可选：正方形 PNG");
    AddButton(state, L"选择图标", 0, 0, 82, 30, kBrowseIcon);
    AddLabel(state, L"", 0, 0, 280, 22, kIconHint, FontRole::Small);
    AddButton(state, L"使用默认", 0, 0, 82, 26, kRestoreDefaultIcon);

    AddLabel(state, L"Version Name", 0, 0, 150, 22, kVersionNameLabel, FontRole::Small);
    AddEdit(state, L"1.0.0", 0, 0, 130, kVersionName);
    AddLabel(state, L"Version Code", 0, 0, 150, 22, kVersionCodeLabel, FontRole::Small);
    AddEdit(state, L"1", 0, 0, 100, kVersionCode, nullptr, ES_NUMBER);
    AddLabel(state, L"屏幕方向", 0, 0, 120, 22, kOrientationLabel, FontRole::Small);
    const auto orientation = AddCombo(state, 0, 0, 150, kOrientation);
    SendMessageW(orientation, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"自动"));
    SendMessageW(orientation, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"竖屏"));
    SendMessageW(orientation, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"横屏"));
    SendMessageW(orientation, CB_SETCURSEL, 0, 0);
    AddControl(state, L"BUTTON", L"全屏显示", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 100, 24, kFullscreen);

    AddLabel(state, L"系统集成", 0, 0, 120, 22, kSystemIntegrationLabel, FontRole::Small);
    AddControl(state, L"BUTTON", L"接收分享文本", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 160, 24, kReceiveSharedText, FontRole::Small);
    AddControl(state, L"BUTTON", L"打开文本 / 配置文件", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 190, 24, kOpenExternalFiles, FontRole::Small);
    AddLabel(state, L"文件类型", 0, 0, 80, 22, kExternalPresetLabel, FontRole::Small);
    const auto externalPreset = AddCombo(state, 0, 0, 220, kExternalPreset);
    SendMessageW(externalPreset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"常用文本文档"));
    SendMessageW(externalPreset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"文本与配置文件（推荐）"));
    SendMessageW(externalPreset, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"代码、文本与配置文件"));
    SendMessageW(externalPreset, CB_SETCURSEL, 1, 0);
    AddLabel(state, L"", 0, 0, 420, 22, kExternalHint, FontRole::Small);
    AddControl(state, L"BUTTON", L"允许网页导出文件", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 190, 24, kExportFiles, FontRole::Small);
    AddControl(state, L"BUTTON", L"网络文件存入公共下载", WS_TABSTOP | BS_AUTOCHECKBOX,
               0, 0, 190, 24, kPublicDownloads, FontRole::Small);

    AddLabel(state, L"输出目录", 0, 0, 120, 22, kOutputLabel, FontRole::Small);
    AddEdit(state, L"", 0, 0, 320, kOutput, L"APK、校验和与发行元数据的输出目录");
    AddButton(state, L"选择位置", 0, 0, 82, 30, kBrowseOutput);
    AddLabel(state, L"签名：按 Package Name 自动创建或复用独立身份，可在 CLI 中导出 PFX 备份",
             0, 0, 520, 20, kSigningHint, FontRole::Small);
    AddLabel(state, L"", 0, 0, 360, 28, kToolchainStatus, FontRole::Small);
    AddButton(state, L"初始化工具链", 0, 0, 124, 30, kInstallToolchain);

    AddButton(state, L"生成 Android APK", 0, 0, 704, 44, kBuild);

    const auto output = std::filesystem::current_path() / "output";
    SetWindowTextW(GetDlgItem(state.window, kOutput), output.c_str());
    LayoutInterface(state);
    UpdateExternalContentControls(state.window);
    UpdateToolchainDisplay(state);
    RefreshIconPreview(state);
    try {
        state.sponsorQr = CreateSponsorQrBitmap();
    } catch (const std::exception& error) {
        PackerLogger().Warn(std::string("Unable to load embedded sponsor QR: ") + error.what());
    }
    InvalidateRect(state.window, nullptr, TRUE);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
        case WM_CREATE: {
            const auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
            state = new State{};
            state->window = window;
            state->dpi = GetDpiForWindow(window);
            state->environment = *reinterpret_cast<const GuiEnvironment*>(create->lpCreateParams);
            RecreateFonts(*state);
            state->backgroundBrush = CreateSolidBrush(kBackground);
            state->cardBrush = CreateSolidBrush(kCard);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
            BuildInterface(*state);
            return 0;
        }
        case WM_SIZE:
            if (state && wparam != SIZE_MINIMIZED) LayoutInterface(*state);
            return 0;
        case WM_DPICHANGED:
            if (state) {
                state->dpi = HIWORD(wparam);
                RecreateFonts(*state);
                const auto* suggested = reinterpret_cast<RECT*>(lparam);
                SetWindowPos(window, nullptr, suggested->left, suggested->top,
                             suggested->right - suggested->left, suggested->bottom - suggested->top,
                             SWP_NOACTIVATE | SWP_NOZORDER);
                LayoutInterface(*state);
                RefreshIconPreview(*state);
                RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            }
            return 0;
        case kBuildProgressMessage: {
            std::unique_ptr<std::wstring> update(reinterpret_cast<std::wstring*>(lparam));
            if (update) SetStatus(window, *update);
            return 0;
        }
        case kBuildFinishedMessage: {
            std::unique_ptr<BuildCompletion> completion(reinterpret_cast<BuildCompletion*>(lparam));
            if (!state || !completion) return 0;
            state->busy = false;
            EnableWindow(GetDlgItem(window, kBuild), TRUE);
            SetWindowTextW(GetDlgItem(window, kBuild), L"生成 Android APK");
            InvalidateRect(GetDlgItem(window, kBuild), nullptr, TRUE);
            if (completion->success) {
                PackerLogger().Info("GUI build completed: " + completion->result.apk.u8string());
                SetStatus(window, L"生成完成 · APK 签名、验证与 SHA-256 均已通过");
                RevealGeneratedApk(window, completion->result.apk);
                const auto detail = L"APK 已成功生成：\n\n" + completion->result.apk.wstring() +
                                    L"\n\nAPK SHA-256：\n" + Utf8ToWide(completion->result.apkSha256) +
                                    L"\n\n证书 SHA-256：\n" + Utf8ToWide(completion->result.certificateSha256);
                MessageBoxW(window, detail.c_str(), L"lw.Web2Android", MB_OK | MB_ICONINFORMATION);
            } else {
                PackerLogger().Error("GUI build failed: " + WideToUtf8(completion->error));
                SetStatus(window, L"生成失败：" + completion->error, kFailure);
                const auto& logger = PackerLogger();
                const auto logPath = logger.Enabled() ? logger.File().wstring() : L"日志文件不可用（请查看错误输出）";
                const auto detail = completion->error + L"\n\n打包日志：\n" + logPath;
                MessageBoxW(window, detail.c_str(), L"生成失败", MB_OK | MB_ICONERROR);
            }
            return 0;
        }
        case kToolchainFinishedMessage: {
            if (!state) return 0;
            state->busy = false;
            EnableWindow(GetDlgItem(window, kBuild), TRUE);
            const auto installed = state->environment.applicationRoot / "toolchain";
            if (wparam == 0 && IsMinimalToolchainDirectory(installed)) {
                PackerLogger().Info("Toolchain initialization completed");
                state->environment.toolchainDirectory = installed;
                const auto toolchainRuntime = installed / "runtime";
                if (std::filesystem::is_directory(toolchainRuntime)) {
                    state->environment.runtimeDirectory = toolchainRuntime;
                }
                SetStatus(window, L"最小工具链初始化完成 · 以后将自动复用");
                MessageBoxW(window, L"最小工具链已安装，可以直接生成 APK。", L"初始化完成",
                            MB_OK | MB_ICONINFORMATION);
            } else {
                const auto initializationLog = state->environment.applicationRoot / "logs" / "toolchain-init.log";
                PackerLogger().Error("Toolchain initialization failed with exit code " +
                                     std::to_string(static_cast<unsigned long long>(wparam)) +
                                     "; log: " + initializationLog.u8string());
                SetStatus(window, L"工具链初始化失败，请查看 logs/toolchain-init.log", kFailure);
                const auto errorMessage = std::wstring(L"工具链初始化未完成。\n\n请查看日志：\n") +
                                          initializationLog.wstring();
                MessageBoxW(window, errorMessage.c_str(),
                            L"初始化失败", MB_OK | MB_ICONERROR);
            }
            UpdateToolchainDisplay(*state);
            return 0;
        }
        case WM_COMMAND:
            if (!state) break;
            switch (LOWORD(wparam)) {
                case kModeLocal:
                case kModeRemote:
                    UpdateMode(window);
                    return 0;
                case kOpenExternalFiles:
                    if (HIWORD(wparam) == BN_CLICKED) UpdateExternalContentControls(window);
                    return 0;
                case kExternalPreset:
                    if (HIWORD(wparam) == CBN_SELCHANGE) UpdateExternalContentControls(window);
                    return 0;
                case kSource:
                    if (HIWORD(wparam) == EN_CHANGE) EnableHttpForRemoteUrl(window);
                    return 0;
                case kIcon:
                    if (HIWORD(wparam) == EN_CHANGE) {
                        KillTimer(window, kIconValidationTimer);
                        EnableWindow(GetDlgItem(window, kRestoreDefaultIcon), !Text(window, kIcon).empty());
                        SetTimer(window, kIconValidationTimer, 350, nullptr);
                    }
                    return 0;
                case kBrowseSource: {
                    const auto path = PickFolder(window, L"选择网页构建产物目录");
                    if (!path.empty()) SetWindowTextW(GetDlgItem(window, kSource), path.c_str());
                    return 0;
                }
                case kBrowseIcon: {
                    const auto path = PickPngFile(window);
                    if (!path.empty()) {
                        SetWindowTextW(GetDlgItem(window, kIcon), path.c_str());
                        KillTimer(window, kIconValidationTimer);
                        RefreshIconPreview(*state);
                    }
                    return 0;
                }
                case kRestoreDefaultIcon:
                    KillTimer(window, kIconValidationTimer);
                    SetWindowTextW(GetDlgItem(window, kIcon), L"");
                    RefreshIconPreview(*state);
                    return 0;
                case kBrowseOutput: {
                    const auto path = PickFolder(window, L"选择 APK 输出目录");
                    if (!path.empty()) SetWindowTextW(GetDlgItem(window, kOutput), path.c_str());
                    return 0;
                }
                case kGitHubProject:
                    OpenWebPage(window, kGitHubProjectUrl, "GitHub project page");
                    return 0;
                case kLatestRelease:
                    OpenWebPage(window, kLatestReleaseUrl, "GitHub Releases page");
                    return 0;
                case kBuild:
                    StartBuild(window);
                    return 0;
                case kInstallToolchain:
                    StartToolchainInstall(window);
                    return 0;
            }
            break;
        case WM_TIMER:
            if (state && wparam == kIconValidationTimer) {
                KillTimer(window, kIconValidationTimer);
                RefreshIconPreview(*state);
                return 0;
            }
            break;
        case WM_DRAWITEM:
            DrawOwnerButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lparam));
            return TRUE;
        case WM_CTLCOLORSTATIC: {
            const auto dc = reinterpret_cast<HDC>(wparam);
            const auto id = GetDlgCtrlID(reinterpret_cast<HWND>(lparam));
            const bool dynamicCardLabel = id == kIconHint || id == kSourceLabel ||
                                           id == kModeHint || id == kToolchainStatus ||
                                           id == kExternalHint;
            if (state && dynamicCardLabel) {
                SetBkMode(dc, OPAQUE);
                SetBkColor(dc, kCard);
                SetTextColor(dc, id == kIconHint ? state->iconHintColor
                                                 : id == kModeHint ? kMuted : kText);
                return reinterpret_cast<INT_PTR>(state->cardBrush);
            }
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kText);
            return reinterpret_cast<INT_PTR>(GetStockObject(NULL_BRUSH));
        }
        case WM_CTLCOLORBTN: {
            const auto dc = reinterpret_cast<HDC>(wparam);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kText);
            return reinterpret_cast<INT_PTR>(GetStockObject(NULL_BRUSH));
        }
        case WM_ERASEBKGND:
            return TRUE;
        case WM_CLOSE:
            if (state && state->busy) {
                MessageBoxW(window, L"后台任务正在进行，请等待完成后再关闭窗口。",
                            L"lw.Web2Android", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
            break;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            const auto dc = BeginPaint(window, &paint);
            RECT client{};
            GetClientRect(window, &client);
            FillRect(dc, &client, state ? state->backgroundBrush : reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
            const auto dpi = state ? state->dpi : 96;
            RECT header{0, 0, client.right, Scale(84, dpi)};
            const auto headerBrush = CreateSolidBrush(kHeader);
            FillRect(dc, &header, headerBrush);
            DeleteObject(headerBrush);
            if (state) {
                DrawRoundedPanel(dc, ScaleRect(state->leftCard, dpi),
                                 kCard, kBorder, Scale(16, dpi));
                DrawRoundedPanel(dc, ScaleRect(state->rightCard, dpi),
                                 kCard, kBorder, Scale(16, dpi));
                const auto divider = ScaleRect(state->sponsorDivider, dpi);
                const auto dividerBrush = CreateSolidBrush(kBorder);
                FillRect(dc, &divider, dividerBrush);
                DeleteObject(dividerBrush);
                DrawIconPreview(dc, *state);
                DrawSponsorQr(dc, *state);
                const auto statusRect = ScaleRect(state->statusRect, state->dpi);
                FillRect(dc, &statusRect, state->backgroundBrush);
                SetBkMode(dc, OPAQUE);
                SetBkColor(dc, kBackground);
                SetTextColor(dc, state->statusColor);
                SelectObject(dc, state->smallFont);
                auto textRect = statusRect;
                DrawTextW(dc, state->status.c_str(), -1, &textRect,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
            EndPaint(window, &paint);
            return 0;
        }
        case WM_DESTROY:
            KillTimer(window, kIconValidationTimer);
            PackerLogger().Info("GUI closed");
            PackerLogger().Flush();
            if (state) {
                DeleteObject(state->titleFont);
                DeleteObject(state->sectionFont);
                DeleteObject(state->bodyFont);
                DeleteObject(state->smallFont);
                DeleteObject(state->backgroundBrush);
                DeleteObject(state->cardBrush);
                if (state->iconPreview) DeleteObject(state->iconPreview);
                if (state->sponsorQr) DeleteObject(state->sponsorQr);
                delete state;
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

int RunGui(HINSTANCE instance, bool showWindow = true) {
    PackerLogger().Info(std::string("GUI started, version ") + LW_WEB2ANDROID_VERSION);
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    const auto environment = GuiEnvironment::Discover(CurrentExecutable(), std::filesystem::current_path());
    WNDCLASSEXW windowClass{sizeof(windowClass)};
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(kApplicationIconResourceId), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    windowClass.hIconSm = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(kApplicationIconResourceId), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!windowClass.hIcon) windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!windowClass.hIconSm) windowClass.hIconSm = windowClass.hIcon;
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = kClassName;
    if (!RegisterClassExW(&windowClass)) throw std::runtime_error("Unable to register the GUI window");
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    const auto dpi = GetDpiForSystem();
    RECT bounds{0, 0, Scale(1000, dpi), Scale(780, dpi)};
    AdjustWindowRectExForDpi(&bounds, style, FALSE, WS_EX_CONTROLPARENT, dpi);
    const auto window = CreateWindowExW(
        WS_EX_CONTROLPARENT, kClassName, L"lw.Web2Android · 网页转 Android APK",
        style, CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr, nullptr, instance, const_cast<GuiEnvironment*>(&environment));
    if (!window) throw std::runtime_error("Unable to create the GUI window");
    const DWORD corner = 2;
    DwmSetWindowAttribute(window, 33, &corner, sizeof(corner));
    if (!showWindow) {
        RECT normalBounds{0, 0, Scale(1000, dpi), Scale(780, dpi)};
        AdjustWindowRectExForDpi(&normalBounds, style, FALSE, WS_EX_CONTROLPARENT, dpi);
        SetWindowPos(window, nullptr, 0, 0,
                     normalBounds.right - normalBounds.left,
                     normalBounds.bottom - normalBounds.top,
                     SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
        auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        const auto valid = state && ValidateLayout(*state);
        DestroyWindow(window);
        return valid ? 0 : 1;
    }
    CenterWindowInWorkArea(window);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return static_cast<int>(message.wParam);
}

int RunSmokeTest(HINSTANCE instance) {
    const auto environment = GuiEnvironment::Discover(CurrentExecutable(), std::filesystem::current_path());
    if (!std::filesystem::is_regular_file(environment.toolchainLock) ||
        !std::filesystem::is_directory(environment.runtimeDirectory)) {
        return 1;
    }
    return RunGui(instance, false);
}

}  // namespace
}  // namespace lw::web2android::gui

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    try {
        const auto result = std::wstring(commandLine) == L"--smoke-test"
                                ? lw::web2android::gui::RunSmokeTest(instance)
                                : lw::web2android::gui::RunGui(instance);
        if (SUCCEEDED(initialized)) CoUninitialize();
        return result;
    } catch (const std::exception& error) {
        lw::web2android::PackerLogger().Error(std::string("GUI fatal error: ") + error.what());
        lw::web2android::PackerLogger().Flush();
        const auto message = lw::web2android::Utf8ToWide(error.what());
        MessageBoxW(nullptr, message.c_str(), L"lw.Web2Android", MB_OK | MB_ICONERROR);
        if (SUCCEEDED(initialized)) CoUninitialize();
        return 1;
    }
}
