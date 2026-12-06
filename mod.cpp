// ==WindhawkMod==
// @id              custom-panel
// @name            Custom Panel
// @description     Настраиваемая панель задач: 4 формы (Классика, Плавающая, Док, Островки), быстрые пресеты стилей, 10 тем + тёмный/стоковый акцент, 4 формы кнопок (включая пилюли), корректные иконки веб-приложений (.lnk/URL), hover-подсветка, кнопка «Свернуть всё», микшер громкости и 4 вида системного мониторинга
// @version         15.1
// @author          Custom
// @include         explorer.exe
// @compilerOptions -lgdiplus -luser32 -lgdi32 -ldwmapi -lshell32 -liphlpapi -lcomdlg32 -lole32 -luuid -ladvapi32
// @license         MIT
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Custom Panel  v15.1
Полностью настраиваемая панель задач для Windows.

## Новое в v15.1
- **Быстрые пресеты и формы кнопок**: готовые стили (*Win11*, *Waybar*, *Mac Dock*, *Polybar*) + выбор формы кнопок (*Прямые*, *Мягкие*, *Скруглённые*, *Пилюли*).
- **10 тем и тёмный/стоковый акцент**: добавлены *Tokyo Night*, *Monochrome*, тёмный/графитовый акцент, серебряный и кнопка сброса к стоковому цвету темы.
- **Фикс иконок Firefox / веб-приложений**: чтение собственной иконки ярлыка (`IShellLinkW::GetIconLocation` и `.url`), чтобы закреплённый Gmail/сайт не дублировал иконку Firefox.
- **Добавление сайтов в Закреплённые**: кнопка «+ Сайт» (Gmail, YouTube и любые URL) прямо в настройках.
- **Независимый режим «Терм.» в Мониторинге**: переключение вида графиков больше не меняет цветовую тему.
- **Hover-подсветка и «Свернуть всё»**: плавная подсветка всех кнопок при наведении и тонкая полоска сворачивания всех окон у края экрана.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- themePreset: dark_glass
  $name: Тема панели
  $options:
  - dark_glass: Dark Glass
  - catppuccin: Catppuccin Mocha
  - nord: Nordic Frost
  - cyberpunk: Cyberpunk Neon
  - oled: OLED Pure Black
  - dracula: Dracula
  - gruvbox: Gruvbox Dark
  - tokyo: Tokyo Night
  - mono: Monochrome Dark
  - light_glass: Light Glass
- panelStyle: classic
  $name: Форма панели
  $options:
  - classic: Классическая
  - floating: Плавающая
  - dock: Док-станция
  - islands: Островки
- panelTop: false
  $name: Расположить панель сверху
- alignMode: center_all
  $name: Расположение элементов
  $options:
  - left: Слева
  - center_apps: Окна по центру
  - center_all: Всё по центру
- panelHeight: 34
  $name: Высота панели (26-48 px)
- panelOpacity: 190
  $name: Прозрачность (30-255)
- hideNativeTaskbar: false
  $name: Скрыть стандартную панель Windows
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <iphlpapi.h>
#include <commdlg.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <string>
#include <vector>
#include <deque>
#include <atomic>
#include <thread>
#include <mutex>
#include <algorithm>
#include <cwctype>
#include <cmath>

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

using namespace Gdiplus;

enum PanelStyle { PSTYLE_CLASSIC = 0, PSTYLE_FLOATING = 1, PSTYLE_DOCK = 2, PSTYLE_ISLANDS = 3 };
enum ButtonShape { SHAPE_SHARP = 0, SHAPE_SOFT = 1, SHAPE_ROUND = 2, SHAPE_PILL = 3 };
enum StartIconStyle { ICON_GRID = 0, ICON_TERMINAL = 1, ICON_RING = 2, ICON_DIAMOND = 3, ICON_BOLT = 4, ICON_CUSTOM = 5 };
enum NotifIconStyle { NOTIF_BELL_OUTLINE = 0, NOTIF_BELL_SOLID = 1, NOTIF_MAIL = 2, NOTIF_DOT = 3 };
enum VolIconStyle { VOL_SPEAKER = 0, VOL_EQ = 1, VOL_HEADPHONES = 2, VOL_PERCENT = 3 };
enum TrayIconStyle { TRAY_ARROW = 0, TRAY_DOTS = 1, TRAY_STACK = 2, TRAY_PLUS = 3 };
enum MonPanelStyle { MONP_FULL = 0, MONP_COMPACT = 1, MONP_ICON = 2 };
enum WindowDisplayMode { WIN_ICONS = 0, WIN_SHORT = 1, WIN_MEDIUM = 2, WIN_FULL = 3 };
enum AlignMode { ALIGN_LEFT = 0, ALIGN_CENTER_APPS = 1, ALIGN_CENTER_ALL = 2 };
enum BorderStyle { BORDER_SUBTLE = 0, BORDER_ACCENT = 1, BORDER_NONE = 2 };
enum ActiveStyle { ACT_UNDERLINE = 0, ACT_PILL = 1, ACT_OUTLINE = 2 };
enum MonitorLayout { MON_GRAPHS = 0, MON_RINGS = 1, MON_BARS = 2, MON_TERMINAL = 3 };
enum MonitorTheme { MON_TH_GLASS = 0, MON_TH_GREEN = 1, MON_TH_AMBER = 2, MON_TH_SYNTH = 3 };

struct ThemeColors {
    const wchar_t* name;
    Color bg, border, text, muted, pill, activePill, accent;
};

static const ThemeColors g_themes[] = {
    {L"Dark Glass",   Color(255, 12, 13, 18),   Color(70, 255, 255, 255), Color(240, 236, 240, 248), Color(175, 165, 175, 195), Color(35, 255, 255, 255), Color(90, 95, 145, 255),  Color(255, 100, 165, 255)},
    {L"Catppuccin",   Color(255, 30, 30, 46),   Color(80, 203, 166, 247), Color(245, 205, 214, 244), Color(180, 166, 173, 200), Color(45, 88, 91, 112),   Color(110, 203, 166, 247), Color(255, 203, 166, 247)},
    {L"Nordic",       Color(255, 46, 52, 64),   Color(75, 136, 192, 208), Color(245, 236, 239, 244), Color(180, 216, 222, 233), Color(45, 67, 76, 94),    Color(100, 94, 129, 172), Color(255, 136, 192, 208)},
    {L"Cyberpunk",    Color(255, 14, 10, 24),   Color(110, 255, 40, 145), Color(245, 245, 235, 255), Color(185, 180, 130, 210), Color(45, 255, 40, 145),  Color(110, 0, 225, 255),  Color(255, 255, 40, 145)},
    {L"OLED Black",   Color(255, 0, 0, 0),      Color(60, 255, 255, 255), Color(245, 245, 245, 245), Color(170, 150, 150, 150), Color(30, 255, 255, 255), Color(85, 60, 140, 255),  Color(255, 80, 160, 255)},
    {L"Dracula",      Color(255, 40, 42, 54),   Color(90, 189, 147, 249), Color(245, 248, 248, 242), Color(180, 98, 114, 164),  Color(45, 68, 71, 90),    Color(105, 189, 147, 249),Color(255, 255, 121, 198)},
    {L"Gruvbox",      Color(255, 40, 40, 40),   Color(85, 250, 189, 47),  Color(245, 235, 219, 178), Color(180, 168, 153, 132), Color(45, 60, 56, 54),    Color(100, 215, 153, 33), Color(255, 254, 128, 25)},
    {L"Tokyo Night",  Color(255, 26, 27, 38),   Color(85, 122, 162, 247), Color(245, 192, 202, 245), Color(180, 130, 145, 200), Color(42, 41, 46, 66),    Color(100, 122, 162, 247),Color(255, 125, 207, 255)},
    {L"Monochrome",   Color(255, 18, 18, 20),   Color(65, 200, 200, 200), Color(245, 235, 235, 235), Color(175, 145, 145, 145), Color(38, 255, 255, 255), Color(85, 120, 120, 125), Color(255, 180, 185, 195)},
    {L"Light Glass",  Color(255, 236, 239, 244),Color(50, 0, 0, 0),       Color(240, 25, 28, 36),    Color(175, 75, 82, 98),    Color(25, 0, 0, 0),       Color(65, 70, 125, 240),  Color(255, 55, 110, 230)}
};

struct PinnedApp { std::wstring name, path; HICON hIcon = nullptr; RECT hitRect = {0}; };
struct AllAppItem { std::wstring name, path; HICON hIcon = nullptr; bool iconLoaded = false; };
struct WindowItem { HWND hwnd; std::wstring title, exePath; HICON hIcon; RECT hitRect; bool isActive; bool ownsIcon = false; };
struct TrayAppItem { std::wstring name, exePath; HWND hwnd; HICON hIcon; RECT hitRect = {0}; };
struct NotifItem { std::wstring title, body, timeStr; };
struct ClickZone { RECT rect; int id; };
struct AudioAppSession {
    DWORD pid = 0;
    std::wstring name;
    HICON hIcon = nullptr;
    float volume = 1.0f;
    bool muted = false;
    ISimpleAudioVolume* pVol = nullptr;
    RECT sliderRect = {0};
};

struct AppConfig {
    int themePreset = 0;
    int panelStyle = PSTYLE_CLASSIC;
    int buttonShape = SHAPE_SOFT;
    int monitorLayout = MON_GRAPHS;
    int monitorTheme = MON_TH_GLASS;
    int alignMode = ALIGN_CENTER_ALL;
    bool panelTop = false;
    int cornerRadius = 10;
    int borderStyle = BORDER_NONE;
    int activeStyle = ACT_UNDERLINE;
    bool monoFont = false;
    bool flatButtons = true;
    int panelHeight = 34;
    int panelOpacity = 190;
    int blurLevel = 0;
    int uiLang = 0; // 0=RU, 1=EN, 2=UK, 3=DE
    int windowMode = WIN_ICONS;
    bool hideNativeTaskbar = false;
    bool enableMonitoring = true;
    bool showTray = true;
    bool showQuickSettings = true;
    bool showNotifications = true;
    bool showLang = true;
    bool showPinnedOnPanel = true;
    bool showPeekDesktop = true;
    bool showSeconds = false;
    bool showDate = true;
    bool doNotDisturb = false;
    int startIconStyle = ICON_TERMINAL;
    int notifIconStyle = NOTIF_BELL_OUTLINE;
    int volIconStyle = VOL_SPEAKER;
    int trayIconStyle = TRAY_ARROW;
    int monPanelStyle = 1;
    bool showSettingsBtn = false;
    bool combinePinnedAndOpen = true;
    bool showWinIndicators = true;
    bool compactTray = true;
    int startMenuStyle = 0; // 0=Compact, 1=Standard, 2=PinnedOnly
    std::wstring customIconPath;
    int customAccentIdx = -1;
    int iconColorIdx = -1;
    bool colorizeAllText = false;
    bool indTop = false;
    int elemColors[10] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    bool enableVisualizer = true;
    int visStyle = 0; // 0=Bars, 1=Mirror, 2=Wave, 3=LED
    int visPosition = 0; // 0=Right, 1=Background, 2=Left
    int visWidth = 96;
    int visBarCount = 14;
    int visSensitivity = 140;
    int visColorMode = 0; // 0=Accent, 1=Rainbow, 2=Neon, 3=Custom
    int visCustomColor = 0;
    bool visShowPeaks = true;
    bool visRounded = true;
    int visOpacity = 210;
    int visDeskX = -1;
    int visDeskY = -1;
    int visDeskW = 460;
    int visDeskH = 150;
    bool visDeskLocked = true;
    bool visDeskBg = false;
    bool showMonCpu = true;
    bool showMonRam = true;
    bool showMonNet = true;
    int visGainMode = 0; // 0=Auto (AGC), 1=Volume-based
};

static const Color g_accentChoices[] = {
    Color(255, 100, 165, 255), // Голубой
    Color(255, 195, 145, 255), // Фиолетовый
    Color(255, 100, 220, 210), // Бирюзовый
    Color(255, 115, 225, 135), // Зелёный
    Color(255, 255, 95, 135),  // Розовый
    Color(255, 255, 175, 85),  // Оранжевый
    Color(255, 82, 88, 102),   // Тёмный графит
    Color(255, 225, 230, 240)  // Светлый стальной
};

static AppConfig g_cfg;
static std::mutex g_cfgMutex;
static std::vector<PinnedApp> g_pinnedApps;
static std::vector<AllAppItem> g_allApps;
static std::vector<int> g_filteredAppIdx;
static std::vector<WindowItem> g_windowItems;
static std::vector<TrayAppItem> g_trayApps;
static std::vector<NotifItem> g_notifs;
static std::vector<AudioAppSession> g_audioSessions;

static std::wstring g_startSearchQuery, g_userName = L"User";
static int g_allAppsScroll = 0, g_settingsTab = 0;

static std::atomic<bool> g_running{false};
static std::thread g_uiThread;

static HWND g_panelHwnd = nullptr, g_startMenuHwnd = nullptr, g_monHwnd = nullptr;
static HWND g_calendarHwnd = nullptr, g_settingsHwnd = nullptr, g_trayHwnd = nullptr;
static HWND g_notifHwnd = nullptr, g_quickHwnd = nullptr, g_previewHwnd = nullptr, g_visHwnd = nullptr;
struct CtxMenuItem {
    std::wstring label;
    int id = 0; // 0 = separator
    bool bold = false;
    HICON hIcon = nullptr;
    RECT rect = {0};
};
static HWND g_ctxMenuHwnd = nullptr;
static std::vector<CtxMenuItem> g_ctxItems;
static int g_ctxHoverIdx = -1;
static std::wstring g_ctxTargetPath, g_ctxTargetName;
static HWND g_ctxTargetHwnd = nullptr;
static int g_ctxPinnedIdx = -1;
static int g_ctxMode = 0; // 1=WinX, 2=Panel, 3=Window, 4=Pinned, 5=TraySteam, 6=TrayGeneric
static std::vector<ClickZone> g_ctxZones;
struct PreviewCard { HWND hwnd = nullptr; RECT cardRect = {0}; RECT closeRect = {0}; HTHUMBNAIL thumb = nullptr; };
static std::vector<PreviewCard> g_previewCards;
static HWND g_hoverPreviewGroupKey = nullptr;
static HWND g_lastHiddenPopup = nullptr;
static DWORD g_lastHideTick = 0;
static std::vector<std::wstring> g_hiddenTrayApps, g_pinnedTrayApps;

static bool g_startHover = false, g_startPressed = false, g_trackingMouse = false;
static bool g_volDragging = false, g_inPopupContextMenu = false;
static int g_dragSessionIdx = -1, g_dragPinIdx = -1, g_dragStartX = 0;
static bool g_isDraggingPin = false, g_visDragging = false;
static POINT g_visDragOffset = {0, 0};
static POINT g_mousePos = {-100, -100};

static RECT g_startBtnRect = {0}, g_settingsBtnRect = {0};
static RECT g_monBtnRect = {0}, g_clockBtnRect = {0}, g_quickBtnRect = {0}, g_visBtnRect = {0};
static RECT g_trayBtnRect = {0}, g_notifBtnRect = {0}, g_langBtnRect = {0}, g_peekBtnRect = {0};
static RECT g_volSliderRect = {14, 186, 276, 206}, g_opacitySliderRect = {0}, g_blurSliderRect = {0};
static int g_settingsDragSlider = 0; // 1=opacity, 2=blur

static std::vector<ClickZone> g_startZones, g_settingsZones, g_calZones, g_monZones, g_trayZones, g_notifZones, g_quickZones;

static int g_calYear = 2026, g_calMonth = 12;

static ULONGLONG g_prevIdle = 0, g_prevKernel = 0, g_prevUser = 0;
static ULONGLONG g_prevInBytes = 0, g_prevOutBytes = 0;
static DWORD g_prevNetTick = 0;
static int g_cpuPercent = 0, g_ramPercent = 0, g_cpuCores = 4;
static double g_ramUsedGB = 0.0, g_ramTotalGB = 0.0, g_netDownKB = 0.0, g_netUpKB = 0.0;
static double g_diskUsedGB = 0.0, g_diskTotalGB = 0.0;
static std::deque<int> g_cpuHist(40, 0), g_ramHist(40, 0), g_netHist(40, 0);

const UINT_PTR TIMER_REFRESH_ID = 1001;
const UINT_PTR TIMER_PREVIEW_HIDE_ID = 1002;
const UINT_PTR TIMER_VIS_ID = 1003;
const UINT WM_APP_RELOAD = WM_APP + 1;
const UINT WM_APP_QUIT = WM_APP + 2;
static int g_settingsHoverId = 0;
float GetMasterVolume();

static const GUID MY_CLSID_MMDeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
static const GUID MY_IID_IMMDeviceEnumerator  = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
static const GUID MY_IID_IAudioEndpointVolume = {0x5CDF2C82, 0x841E, 0x4546, {0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A}};
static const GUID MY_IID_IAudioSessionManager2= {0x77AA99A0, 0x1BD6, 0x484F, {0x8B, 0xC7, 0x2C, 0x65, 0x4C, 0x9A, 0x9B, 0x6F}};
static const GUID MY_IID_ISimpleAudioVolume   = {0x87CE5498, 0x68D6, 0x44E5, {0x92, 0x15, 0x6D, 0xA4, 0x7E, 0xF8, 0x83, 0xD8}};
static const GUID MY_IID_IAudioSessionControl2= {0xBFB7FF88, 0x7239, 0x4FC9, {0x8F, 0xA2, 0x07, 0xC9, 0x50, 0xBE, 0x9C, 0x6D}};
static const GUID MY_IID_IAudioClient        = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
static const GUID MY_IID_IAudioCaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};

struct ICustomAudioClient : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Initialize(int ShareMode, DWORD StreamFlags, LONGLONG hnsBufferDuration, LONGLONG hnsPeriodicity, const WAVEFORMATEX* pFormat, LPCGUID AudioSessionGuid) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBufferSize(UINT32* pNumBufferFrames) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetStreamLatency(LONGLONG* phnsLatency) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPadding(UINT32* pNumPaddingFrames) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsFormatSupported(int ShareMode, const WAVEFORMATEX* pFormat, WAVEFORMATEX** ppClosestMatch) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(WAVEFORMATEX** ppDeviceFormat) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDevicePeriod(LONGLONG* phnsDefaultDevicePeriod, LONGLONG* phnsMinimumDevicePeriod) = 0;
    virtual HRESULT STDMETHODCALLTYPE Start() = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reset() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEventHandle(HANDLE eventHandle) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetService(REFIID riid, void** ppv) = 0;
};

struct ICustomAudioCaptureClient : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetBuffer(BYTE** ppData, UINT32* pNumFramesToRead, DWORD* pdwFlags, UINT64* pu64DevicePosition, UINT64* pu64QPCPosition) = 0;
    virtual HRESULT STDMETHODCALLTYPE ReleaseBuffer(UINT32 NumFramesRead) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNextPacketSize(UINT32* pNumFramesInNextPacket) = 0;
};

static constexpr int VIS_MAX_BARS = 32;
static ICustomAudioClient* g_pLoopClient = nullptr;
static ICustomAudioCaptureClient* g_pLoopCap = nullptr;
static WAVEFORMATEX g_loopFmt = {};
static bool g_loopIsFloat = false;
static DWORD g_visLastMeterTry = 0;
static float g_visBars[VIS_MAX_BARS] = {};
static float g_visPeaks[VIS_MAX_BARS] = {};
static float g_visRawLevel = 0.0f;
static float g_visPhase = 0.0f;
static float g_visLowState = 0.0f, g_visMidState = 0.0f;
static float g_visBandLow = 0.0f, g_visBandMid = 0.0f, g_visBandHigh = 0.0f;
static float g_visAgcPeak = 0.05f, g_visRotY = 0.0f, g_visRotX = 0.35f;

void ReleaseAudioMeter() {
    if (g_pLoopClient) { g_pLoopClient->Stop(); g_pLoopClient->Release(); g_pLoopClient = nullptr; }
    if (g_pLoopCap) { g_pLoopCap->Release(); g_pLoopCap = nullptr; }
}

void EnsureAudioMeter() {
    if (g_pLoopCap) return;
    DWORD now = GetTickCount();
    if (now - g_visLastMeterTry < 1500) return;
    g_visLastMeterTry = now;
    ReleaseAudioMeter();
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(MY_CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, MY_IID_IMMDeviceEnumerator, (void**)&pEnum))) return;
    IMMDevice* pDev = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev)) && pDev) {
        if (SUCCEEDED(pDev->Activate(MY_IID_IAudioClient, CLSCTX_ALL, nullptr, (void**)&g_pLoopClient)) && g_pLoopClient) {
            WAVEFORMATEX* pFmt = nullptr;
            if (SUCCEEDED(g_pLoopClient->GetMixFormat(&pFmt)) && pFmt) {
                g_loopFmt = *pFmt;
                g_loopIsFloat = (pFmt->wFormatTag == 3) || (pFmt->wFormatTag == 0xFFFE && pFmt->wBitsPerSample == 32);
                if (SUCCEEDED(g_pLoopClient->Initialize(0, 0x00020000 /*AUDCLNT_STREAMFLAGS_LOOPBACK*/, 400000, 0, pFmt, nullptr))) {
                    if (SUCCEEDED(g_pLoopClient->GetService(MY_IID_IAudioCaptureClient, (void**)&g_pLoopCap)) && g_pLoopCap) {
                        if (FAILED(g_pLoopClient->Start())) ReleaseAudioMeter();
                    } else ReleaseAudioMeter();
                } else ReleaseAudioMeter();
                CoTaskMemFree(pFmt);
            } else ReleaseAudioMeter();
        }
        pDev->Release();
    }
    pEnum->Release();
}

bool UpdateVisualizer() {
    if (!g_cfg.enableVisualizer) return false;
    EnsureAudioMeter();

    double lowSum = 0.0, midSum = 0.0, highSum = 0.0, peakMax = 0.0;
    int sampleCount = 0;

    if (g_pLoopCap) {
        int channels = std::max(1, (int)g_loopFmt.nChannels);
        int bits = std::max(16, (int)g_loopFmt.wBitsPerSample);
        int blockAlign = std::max(channels * (bits / 8), (int)g_loopFmt.nBlockAlign);
        UINT32 packetFrames = 0;
        int loops = 0;
        while (loops < 24 && SUCCEEDED(g_pLoopCap->GetNextPacketSize(&packetFrames)) && packetFrames > 0) {
            BYTE* pData = nullptr;
            UINT32 framesRead = 0;
            DWORD flags = 0;
            UINT64 devPos = 0, qpcPos = 0;
            if (FAILED(g_pLoopCap->GetBuffer(&pData, &framesRead, &flags, &devPos, &qpcPos))) {
                ReleaseAudioMeter();
                break;
            }
            if ((flags & 0x00000002 /*SILENT*/) == 0 && pData && framesRead > 0) {
                int maxFrames = std::min((int)framesRead, 2048);
                for (int f = 0; f < maxFrames; ++f) {
                    int off = f * blockAlign;
                    float s = 0.0f;
                    if (g_loopIsFloat && bits == 32) {
                        s = *reinterpret_cast<const float*>(pData + off);
                    } else if (bits == 16) {
                        s = (float)(*reinterpret_cast<const short*>(pData + off)) / 32768.0f;
                    } else if (bits == 24) {
                        int v = pData[off] | (pData[off + 1] << 8) | (pData[off + 2] << 16);
                        if (v & 0x800000) v |= 0xFF000000;
                        s = (float)v / 8388608.0f;
                    }
                    if (!std::isfinite(s)) s = 0.0f;
                    s = std::clamp(s, -1.0f, 1.0f);

                    g_visLowState = g_visLowState * 0.88f + s * 0.12f;
                    float midCand = s - g_visLowState;
                    g_visMidState = g_visMidState * 0.62f + midCand * 0.38f;
                    float highCand = midCand - g_visMidState;

                    lowSum += std::fabs((double)g_visLowState);
                    midSum += std::fabs((double)g_visMidState);
                    highSum += std::fabs((double)highCand);
                    double absS = std::fabs((double)s);
                    if (absS > peakMax) peakMax = absS;
                    sampleCount++;
                }
            }
            g_pLoopCap->ReleaseBuffer(framesRead);
            loops++;
        }
    }

    float sens = (float)g_cfg.visSensitivity / 100.0f;
    if (sampleCount > 0) {
        float avgL = (float)(lowSum / sampleCount);
        float avgM = (float)(midSum / sampleCount);
        float avgH = (float)(highSum / sampleCount);
        float pRaw = (float)peakMax;

        if (g_cfg.visGainMode == 0) {
            float mVol = std::max(0.02f, GetMasterVolume());
            avgL /= mVol; avgM /= mVol; avgH /= mVol; pRaw /= mVol;
            if (pRaw > 0.0015f) {
                g_visAgcPeak = std::max(pRaw, g_visAgcPeak * 0.992f);
                g_visAgcPeak = std::clamp(g_visAgcPeak, 0.015f, 1.0f);
                float norm = 0.85f / g_visAgcPeak;
                avgL *= norm; avgM *= norm; avgH *= norm; pRaw *= norm;
            }
        } else {
            g_visAgcPeak = 0.05f;
        }

        float bL = std::clamp(avgL * 7.5f * sens, 0.0f, 1.0f);
        float bM = std::clamp(avgM * 6.0f * sens, 0.0f, 1.0f);
        float bH = std::clamp(avgH * 9.0f * sens, 0.0f, 1.0f);
        float bP = std::clamp(pRaw * sens, 0.0f, 1.0f);
        g_visBandLow = g_visBandLow * 0.45f + bL * 0.55f;
        g_visBandMid = g_visBandMid * 0.45f + bM * 0.55f;
        g_visBandHigh = g_visBandHigh * 0.45f + bH * 0.55f;
        g_visRawLevel = std::max({g_visBandLow, g_visBandMid, g_visBandHigh, bP * 0.65f});
    } else {
        g_visBandLow *= 0.82f;
        g_visBandMid *= 0.82f;
        g_visBandHigh *= 0.82f;
        g_visRawLevel *= 0.82f;
    }

    bool anyActive = (g_visRawLevel > 0.004f);
    if (anyActive) { g_visPhase += 0.25f + g_visRawLevel * 0.35f; g_visRotY += 0.035f + g_visBandLow * 0.06f; g_visRotX = 0.35f + 0.18f * std::sin(g_visPhase * 0.25f); }

    for (int i = 0; i < VIS_MAX_BARS; ++i) {
        float pos = (float)i / (float)(VIS_MAX_BARS - 1);
        float bandVal = 0.0f;
        if (pos < 0.35f) {
            float k = pos / 0.35f;
            bandVal = g_visBandLow * (1.0f - k * 0.3f) + g_visBandMid * (k * 0.3f);
        } else if (pos < 0.70f) {
            float k = (pos - 0.35f) / 0.35f;
            bandVal = g_visBandMid * (1.0f - k * 0.4f) + g_visBandHigh * (k * 0.4f);
        } else {
            float k = (pos - 0.70f) / 0.30f;
            bandVal = g_visBandHigh * (0.7f + 0.3f * (1.0f - k)) + g_visBandMid * 0.15f;
        }
        float mod = 0.72f + 0.28f * std::sin(g_visPhase + (float)i * 0.75f);
        float target = anyActive ? std::clamp(bandVal * mod, 0.02f, 1.0f) : 0.0f;

        if (target > g_visBars[i]) g_visBars[i] += (target - g_visBars[i]) * 0.62f;
        else g_visBars[i] += (target - g_visBars[i]) * 0.24f;

        if (g_visBars[i] >= g_visPeaks[i]) g_visPeaks[i] = g_visBars[i];
        else g_visPeaks[i] = std::max(0.0f, g_visPeaks[i] - 0.018f);

        if (g_visBars[i] > 0.004f || g_visPeaks[i] > 0.004f) anyActive = true;
    }
    return anyActive;
}

IAudioEndpointVolume* GetAudioEndpoint() {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(MY_CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, MY_IID_IMMDeviceEnumerator, (void**)&pEnum))) return nullptr;
    IMMDevice* pDev = nullptr; IAudioEndpointVolume* pVol = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev))) {
        pDev->Activate(MY_IID_IAudioEndpointVolume, CLSCTX_ALL, nullptr, (void**)&pVol);
        pDev->Release();
    }
    pEnum->Release();
    return pVol;
}

float GetMasterVolume() { float v = 0.5f; if (auto* p = GetAudioEndpoint()) { p->GetMasterVolumeLevelScalar(&v); p->Release(); } return v; }
void SetMasterVolume(float v) { v = std::clamp(v, 0.0f, 1.0f); if (auto* p = GetAudioEndpoint()) { p->SetMasterVolumeLevelScalar(v, nullptr); p->Release(); } }
bool GetMasterMute() { BOOL m = FALSE; if (auto* p = GetAudioEndpoint()) { p->GetMute(&m); p->Release(); } return m != FALSE; }
void ToggleMasterMute() { if (auto* p = GetAudioEndpoint()) { BOOL m = FALSE; p->GetMute(&m); p->SetMute(!m, nullptr); p->Release(); } }

std::wstring ToLowerStr(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }

std::wstring GetConfigIniPath() {
    wchar_t appData[MAX_PATH] = {};
    GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    std::wstring dir = std::wstring(appData) + L"\\CustomPanelPro";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\config.ini";
}

std::wstring GetFileNameFromPath(const std::wstring& path) {
    if (path.rfind(L"http://", 0) == 0 || path.rfind(L"https://", 0) == 0) {
        std::wstring s = path.substr(path.find(L"://") + 3);
        size_t sl = s.find(L'/');
        if (sl != std::wstring::npos) s = s.substr(0, sl);
        if (s.rfind(L"www.", 0) == 0) s = s.substr(4);
        return s;
    }
    size_t pos = path.find_last_of(L"\\/");
    std::wstring f = (pos == std::wstring::npos) ? path : path.substr(pos + 1);
    size_t dot = f.find_last_of(L'.');
    if (dot != std::wstring::npos) f = f.substr(0, dot);
    return f;
}

std::wstring GetProcessExePath(DWORD pid) {
    if (!pid) return L"";
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return L"";
    wchar_t buf[MAX_PATH] = {}; DWORD sz = MAX_PATH;
    if (QueryFullProcessImageNameW(hProc, 0, buf, &sz)) { CloseHandle(hProc); return buf; }
    CloseHandle(hProc);
    return L"";
}

bool ResolveShortcutInfo(const std::wstring& lnkPath, std::wstring& targetOut, std::wstring& iconPathOut, int& iconIdxOut) {
    IShellLinkW* psl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&psl))) return false;
    IPersistFile* ppf = nullptr;
    bool ok = false;
    if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf))) {
        if (SUCCEEDED(ppf->Load(lnkPath.c_str(), STGM_READ))) {
            wchar_t szTarget[MAX_PATH] = {}, szIcon[MAX_PATH] = {};
            int idx = 0;
            if (SUCCEEDED(psl->GetPath(szTarget, MAX_PATH, nullptr, SLGP_RAWPATH)) && wcslen(szTarget) > 0) {
                targetOut = szTarget; ok = true;
            }
            if (SUCCEEDED(psl->GetIconLocation(szIcon, MAX_PATH, &idx)) && wcslen(szIcon) > 0) {
                wchar_t expIcon[MAX_PATH] = {};
                ExpandEnvironmentStringsW(szIcon, expIcon, MAX_PATH);
                iconPathOut = expIcon; iconIdxOut = idx;
            }
        }
        ppf->Release();
    }
    psl->Release();
    return ok;
}

HICON ExtractCleanIcon(const std::wstring& path) {
    if (path.empty()) return nullptr;
    std::wstring low = ToLowerStr(path);
    if (low.rfind(L"http://", 0) == 0 || low.rfind(L"https://", 0) == 0) {
        HICON hNet = nullptr;
        ExtractIconExW(L"C:\\Windows\\System32\\inetcpl.cpl", 0, &hNet, nullptr, 1);
        return hNet;
    }
    if (low.find(L".url") != std::wstring::npos) {
        wchar_t ic[MAX_PATH] = {};
        GetPrivateProfileStringW(L"InternetShortcut", L"IconFile", L"", ic, MAX_PATH, path.c_str());
        int idx = GetPrivateProfileIntW(L"InternetShortcut", L"IconIndex", 0, path.c_str());
        if (wcslen(ic) > 0) {
            HICON hUrl = nullptr;
            if (ExtractIconExW(ic, idx, &hUrl, nullptr, 1) > 0 && hUrl) return hUrl;
        }
    }
    std::wstring target = path, iconPath; int iconIdx = 0;
    if (low.find(L".lnk") != std::wstring::npos) {
        ResolveShortcutInfo(path, target, iconPath, iconIdx);
        if (!iconPath.empty()) {
            HICON hCustom = nullptr;
            if (ExtractIconExW(iconPath.c_str(), iconIdx, &hCustom, nullptr, 1) > 0 && hCustom) return hCustom;
            if (ToLowerStr(iconPath).find(L".ico") != std::wstring::npos) {
                HICON hIco = (HICON)LoadImageW(nullptr, iconPath.c_str(), IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
                if (hIco) return hIco;
            }
        }
    }
    HICON hLarge = nullptr;
    if (ExtractIconExW(target.c_str(), 0, &hLarge, nullptr, 1) > 0 && hLarge) return hLarge;
    SHFILEINFOW sfi = {};
    if (SHGetFileInfoW(target.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) && sfi.hIcon) return sfi.hIcon;
    return nullptr;
}

void ClearAudioSessions() {
    for (auto& s : g_audioSessions) {
        if (s.hIcon) DestroyIcon(s.hIcon);
        if (s.pVol) s.pVol->Release();
    }
    g_audioSessions.clear();
}

void RefreshAudioSessions() {
    ClearAudioSessions();
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(MY_CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, MY_IID_IMMDeviceEnumerator, (void**)&pEnum))) return;
    IMMDevice* pDev = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev))) {
        IAudioSessionManager2* pMgr = nullptr;
        if (SUCCEEDED(pDev->Activate(MY_IID_IAudioSessionManager2, CLSCTX_ALL, nullptr, (void**)&pMgr))) {
            IAudioSessionEnumerator* pSessEnum = nullptr;
            if (SUCCEEDED(pMgr->GetSessionEnumerator(&pSessEnum))) {
                int count = 0; pSessEnum->GetCount(&count);
                for (int i = 0; i < count && g_audioSessions.size() < 6; ++i) {
                    IAudioSessionControl* pCtrl = nullptr;
                    if (SUCCEEDED(pSessEnum->GetSession(i, &pCtrl)) && pCtrl) {
                        IAudioSessionControl2* pCtrl2 = nullptr;
                        if (SUCCEEDED(pCtrl->QueryInterface(MY_IID_IAudioSessionControl2, (void**)&pCtrl2)) && pCtrl2) {
                            AudioSessionState state = AudioSessionStateInactive;
                            pCtrl->GetState(&state);
                            DWORD pid = 0; pCtrl2->GetProcessId(&pid);
                            bool isSys = (pCtrl2->IsSystemSoundsSession() == S_OK);
                            if (state == AudioSessionStateActive || isSys || pid != 0) {
                                ISimpleAudioVolume* pVol = nullptr;
                                if (SUCCEEDED(pCtrl->QueryInterface(MY_IID_ISimpleAudioVolume, (void**)&pVol)) && pVol) {
                                    float v = 1.0f; BOOL m = FALSE;
                                    pVol->GetMasterVolume(&v); pVol->GetMute(&m);
                                    std::wstring name = isSys ? L"Системные звуки" : L"";
                                    std::wstring exe = GetProcessExePath(pid);
                                    if (!isSys && !exe.empty()) name = GetFileNameFromPath(exe);
                                    if (name.empty()) {
                                        LPWSTR disp = nullptr;
                                        if (SUCCEEDED(pCtrl->GetDisplayName(&disp)) && disp) { name = disp; CoTaskMemFree(disp); }
                                    }
                                    if (name.empty()) name = L"Приложение";
                                    bool dup = false;
                                    for (auto& ex : g_audioSessions) if (ex.pid == pid && pid != 0) { dup = true; break; }
                                    if (!dup) {
                                        HICON ic = isSys ? ExtractCleanIcon(L"C:\\Windows\\System32\\sndvol.exe") : ExtractCleanIcon(exe);
                                        g_audioSessions.push_back({pid, name, ic, v, m != FALSE, pVol, {0}});
                                    } else pVol->Release();
                                }
                            }
                            pCtrl2->Release();
                        }
                        pCtrl->Release();
                    }
                }
                pSessEnum->Release();
            }
            pMgr->Release();
        }
        pDev->Release();
    }
    pEnum->Release();
}

std::wstring FormatNetSpeed(double kb) {
    wchar_t buf[32];
    if (kb >= 1024.0) swprintf_s(buf, L"%.1fM", kb / 1024.0);
    else swprintf_s(buf, L"%.0fK", kb);
    return buf;
}

std::wstring GetCurrentKeyboardLang() {
    HWND fg = GetForegroundWindow();
    DWORD tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    HKL hkl = GetKeyboardLayout(tid);
    LANGID lang = LOWORD((ULONG_PTR)hkl);
    wchar_t buf[16] = {};
    if (GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_SISO639LANGNAME, buf, 16) > 0) {
        for (auto& c : buf) c = (wchar_t)towupper(c);
        return buf;
    }
    return L"RU";
}

Color GetElemColor(int slot, const ThemeColors& t, bool isAccent = false) {
    if (slot >= 0 && slot < 10 && g_cfg.elemColors[slot] >= 0 && g_cfg.elemColors[slot] < 8)
        return g_accentChoices[g_cfg.elemColors[slot]];
    if (isAccent) return t.accent;
    if (g_cfg.iconColorIdx >= 0 && g_cfg.iconColorIdx < 8) {
        if (slot == 0 || slot == 4 || slot == 5 || slot == 6 || slot == 8 || g_cfg.colorizeAllText)
            return g_accentChoices[g_cfg.iconColorIdx];
    }
    return t.text;
}

Color GetIconColor(const ThemeColors& t) {
    if (g_cfg.iconColorIdx >= 0 && g_cfg.iconColorIdx < 8) return g_accentChoices[g_cfg.iconColorIdx];
    return t.text;
}

const wchar_t* Loc(const wchar_t* ru, const wchar_t* en, const wchar_t* uk = nullptr, const wchar_t* de = nullptr) {
    if (g_cfg.uiLang == 1) return en;
    if (g_cfg.uiLang == 2) return uk ? uk : en;
    if (g_cfg.uiLang == 3) return de ? de : en;
    return ru;
}

ThemeColors GetActiveTheme() {
    std::lock_guard<std::mutex> lock(g_cfgMutex);
    int idx = std::clamp(g_cfg.themePreset, 0, (int)(sizeof(g_themes) / sizeof(g_themes[0])) - 1);
    ThemeColors t = g_themes[idx];
    if (g_cfg.customAccentIdx >= 0 && g_cfg.customAccentIdx < 8) {
        t.accent = g_accentChoices[g_cfg.customAccentIdx];
        t.activePill = Color(95, t.accent.GetR(), t.accent.GetG(), t.accent.GetB());
    }
    return t;
}

REAL GetEffectiveBtnRadius(REAL btnH) {
    if (g_cfg.buttonShape == SHAPE_SHARP) return 0.0f;
    if (g_cfg.buttonShape == SHAPE_SOFT) return 6.0f;
    if (g_cfg.buttonShape == SHAPE_ROUND) return 11.0f;
    return btnH / 2.0f;
}

std::wstring OpenFilePicker(HWND owner, const wchar_t* filter) {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn = {}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter; ofn.lpstrFile = fileBuf; ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) return fileBuf;
    return L"";
}

void PushNotification(const std::wstring& title, const std::wstring& body) {
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t tb[16]; swprintf_s(tb, L"%02d:%02d", st.wHour, st.wMinute);
    g_notifs.insert(g_notifs.begin(), {title, body, tb});
    if (g_notifs.size() > 12) g_notifs.pop_back();
}

void ScanStartMenuFolder(const std::wstring& dir, int depth) {
    if (depth > 2 || g_allApps.size() >= 180) return;
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring fn = fd.cFileName;
        if (fn == L"." || fn == L"..") continue;
        std::wstring full = dir + L"\\" + fn;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ScanStartMenuFolder(full, depth + 1);
        else {
            std::wstring low = ToLowerStr(fn);
            if (low.find(L".lnk") != std::wstring::npos && low.find(L"uninstall") == std::wstring::npos && low.find(L"удалить") == std::wstring::npos) {
                std::wstring disp = GetFileNameFromPath(fn);
                bool dup = false;
                for (const auto& a : g_allApps) if (_wcsicmp(a.name.c_str(), disp.c_str()) == 0) { dup = true; break; }
                if (!dup) g_allApps.push_back({disp, full, nullptr, false});
            }
        }
    } while (FindNextFileW(hFind, &fd) && g_allApps.size() < 180);
    FindClose(hFind);
}

void UpdateFilteredApps() {
    g_filteredAppIdx.clear();
    std::wstring q = ToLowerStr(g_startSearchQuery);
    for (size_t i = 0; i < g_allApps.size(); ++i) {
        if (q.empty() || ToLowerStr(g_allApps[i].name).find(q) != std::wstring::npos) g_filteredAppIdx.push_back((int)i);
    }
    g_allAppsScroll = 0;
}

void LoadAllStartMenuApps() {
    for (auto& a : g_allApps) if (a.hIcon) DestroyIcon(a.hIcon);
    g_allApps.clear();
    wchar_t p1[MAX_PATH] = {}, p2[MAX_PATH] = {};
    GetEnvironmentVariableW(L"APPDATA", p1, MAX_PATH);
    GetEnvironmentVariableW(L"ProgramData", p2, MAX_PATH);
    if (wcslen(p1)) ScanStartMenuFolder(std::wstring(p1) + L"\\Microsoft\\Windows\\Start Menu\\Programs", 0);
    if (wcslen(p2)) ScanStartMenuFolder(std::wstring(p2) + L"\\Microsoft\\Windows\\Start Menu\\Programs", 0);
    std::sort(g_allApps.begin(), g_allApps.end(), [](const AllAppItem& a, const AllAppItem& b) {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    UpdateFilteredApps();
}

void ImportWindowsTaskbarPinnedApps() {
    for (auto& p : g_pinnedApps) { if (p.hIcon) DestroyIcon(p.hIcon); }
    g_pinnedApps.clear();
    wchar_t appData[MAX_PATH] = {};
    GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    std::wstring pinDir = std::wstring(appData) + L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar";
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((pinDir + L"\\*.lnk").c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::wstring p = pinDir + L"\\" + fd.cFileName;
                g_pinnedApps.push_back({GetFileNameFromPath(fd.cFileName), p, ExtractCleanIcon(p), {0}});
            }
        } while (FindNextFileW(hFind, &fd) && g_pinnedApps.size() < 12);
        FindClose(hFind);
    }
    if (g_pinnedApps.empty()) {
        const wchar_t* defs[] = {L"C:\\Windows\\explorer.exe", L"C:\\Windows\\System32\\cmd.exe", L"C:\\Windows\\System32\\notepad.exe", L"C:\\Windows\\System32\\calc.exe"};
        for (const wchar_t* path : defs) g_pinnedApps.push_back({GetFileNameFromPath(path), path, ExtractCleanIcon(path), {0}});
    }
}

void SavePinnedAppsToIni() {
    std::wstring ini = GetConfigIniPath();
    wchar_t cntBuf[16]; swprintf_s(cntBuf, L"%d", (int)g_pinnedApps.size());
    WritePrivateProfileStringW(L"Pinned", L"Count", cntBuf, ini.c_str());
    for (size_t i = 0; i < g_pinnedApps.size(); ++i) {
        wchar_t key[32]; swprintf_s(key, L"App%d", (int)i);
        WritePrivateProfileStringW(L"Pinned", key, g_pinnedApps[i].path.c_str(), ini.c_str());
    }
}

void LoadPinnedAppsFromIni() {
    std::wstring ini = GetConfigIniPath();
    int count = GetPrivateProfileIntW(L"Pinned", L"Count", -1, ini.c_str());
    if (count <= 0) { ImportWindowsTaskbarPinnedApps(); SavePinnedAppsToIni(); return; }
    for (auto& p : g_pinnedApps) { if (p.hIcon) DestroyIcon(p.hIcon); }
    g_pinnedApps.clear();
    for (int i = 0; i < count && i < 12; ++i) {
        wchar_t key[32]; swprintf_s(key, L"App%d", i);
        wchar_t buf[MAX_PATH] = {};
        GetPrivateProfileStringW(L"Pinned", key, L"", buf, MAX_PATH, ini.c_str());
        if (wcslen(buf) > 0) g_pinnedApps.push_back({GetFileNameFromPath(buf), buf, ExtractCleanIcon(buf), {0}});
    }
    if (g_pinnedApps.empty()) { ImportWindowsTaskbarPinnedApps(); SavePinnedAppsToIni(); }
}

bool IsTrayAppPinned(const std::wstring& name) {
    for (const auto& p : g_pinnedTrayApps) if (_wcsicmp(p.c_str(), name.c_str()) == 0) return true;
    return false;
}
void ToggleTrayAppPinned(const std::wstring& name) {
    for (size_t i = 0; i < g_pinnedTrayApps.size(); ++i) {
        if (_wcsicmp(g_pinnedTrayApps[i].c_str(), name.c_str()) == 0) {
            g_pinnedTrayApps.erase(g_pinnedTrayApps.begin() + i);
            goto save_tp;
        }
    }
    if (g_pinnedTrayApps.size() < 8) g_pinnedTrayApps.push_back(name);
save_tp:
    std::wstring ini = GetConfigIniPath();
    wchar_t cb[16]; swprintf_s(cb, L"%d", (int)g_pinnedTrayApps.size());
    WritePrivateProfileStringW(L"TrayPinned", L"Count", cb, ini.c_str());
    for (size_t i = 0; i < g_pinnedTrayApps.size(); ++i) {
        wchar_t k[32]; swprintf_s(k, L"Item%d", (int)i);
        WritePrivateProfileStringW(L"TrayPinned", k, g_pinnedTrayApps[i].c_str(), ini.c_str());
    }
}
void LoadPinnedTrayAppsFromIni() {
    g_pinnedTrayApps.clear();
    std::wstring ini = GetConfigIniPath();
    int cnt = GetPrivateProfileIntW(L"TrayPinned", L"Count", 0, ini.c_str());
    for (int i = 0; i < cnt && i < 8; ++i) {
        wchar_t k[32], buf[128] = {}; swprintf_s(k, L"Item%d", i);
        GetPrivateProfileStringW(L"TrayPinned", k, L"", buf, 128, ini.c_str());
        if (wcslen(buf) > 0) g_pinnedTrayApps.push_back(buf);
    }
}

void SaveGuiConfigToIni() {
    std::lock_guard<std::mutex> lock(g_cfgMutex);
    std::wstring ini = GetConfigIniPath();
    auto wi = [&](const wchar_t* k, int v) {
        wchar_t b[32]; swprintf_s(b, L"%d", v); WritePrivateProfileStringW(L"Panel", k, b, ini.c_str());
    };
    wi(L"IniVer", 16);
    wi(L"themePreset", g_cfg.themePreset); wi(L"panelStyle", g_cfg.panelStyle); wi(L"buttonShape", g_cfg.buttonShape);
    wi(L"monitorLayout", g_cfg.monitorLayout); wi(L"monitorTheme", g_cfg.monitorTheme);
    wi(L"alignMode", g_cfg.alignMode); wi(L"panelTop", g_cfg.panelTop ? 1 : 0);
    wi(L"cornerRadius", g_cfg.cornerRadius); wi(L"borderStyle", g_cfg.borderStyle);
    wi(L"activeStyle", g_cfg.activeStyle); wi(L"monoFont", g_cfg.monoFont ? 1 : 0);
    wi(L"flatButtons", g_cfg.flatButtons ? 1 : 0);
    wi(L"panelHeight", g_cfg.panelHeight); wi(L"panelOpacity", g_cfg.panelOpacity); wi(L"blurLevel", g_cfg.blurLevel); wi(L"uiLang", g_cfg.uiLang);
    wi(L"windowMode", g_cfg.windowMode); wi(L"hideNativeTaskbar", g_cfg.hideNativeTaskbar ? 1 : 0);
    wi(L"enableMonitoring", g_cfg.enableMonitoring ? 1 : 0); wi(L"showTray", g_cfg.showTray ? 1 : 0);
    wi(L"showQuickSettings", g_cfg.showQuickSettings ? 1 : 0); wi(L"showNotifications", g_cfg.showNotifications ? 1 : 0);
    wi(L"showLang", g_cfg.showLang ? 1 : 0); wi(L"showPinnedOnPanel", g_cfg.showPinnedOnPanel ? 1 : 0);
    wi(L"showPeekDesktop", g_cfg.showPeekDesktop ? 1 : 0);
    wi(L"showSeconds", g_cfg.showSeconds ? 1 : 0); wi(L"showDate", g_cfg.showDate ? 1 : 0);
    wi(L"doNotDisturb", g_cfg.doNotDisturb ? 1 : 0);
    wi(L"startIconStyle", g_cfg.startIconStyle); wi(L"notifIconStyle", g_cfg.notifIconStyle);
    wi(L"volIconStyle", g_cfg.volIconStyle); wi(L"trayIconStyle", g_cfg.trayIconStyle);
    wi(L"monPanelStyle", g_cfg.monPanelStyle); wi(L"customAccentIdx", g_cfg.customAccentIdx); wi(L"iconColorIdx", g_cfg.iconColorIdx); wi(L"colorizeAllText", g_cfg.colorizeAllText ? 1 : 0); wi(L"indTop", g_cfg.indTop ? 1 : 0);
    for (int i = 0; i < 10; ++i) { wchar_t k[16]; swprintf_s(k, L"Col%d", i); wi(k, g_cfg.elemColors[i]); }
    wi(L"enableVisualizer", g_cfg.enableVisualizer ? 1 : 0);
    wi(L"visStyle", g_cfg.visStyle); wi(L"visPosition", g_cfg.visPosition);
    wi(L"visWidth", g_cfg.visWidth); wi(L"visBarCount", g_cfg.visBarCount);
    wi(L"visSensitivity", g_cfg.visSensitivity); wi(L"visColorMode", g_cfg.visColorMode);
    wi(L"visCustomColor", g_cfg.visCustomColor); wi(L"visShowPeaks", g_cfg.visShowPeaks ? 1 : 0);
    wi(L"visRounded", g_cfg.visRounded ? 1 : 0); wi(L"visOpacity", g_cfg.visOpacity);
    wi(L"visDeskX", g_cfg.visDeskX); wi(L"visDeskY", g_cfg.visDeskY);
    wi(L"visDeskW", g_cfg.visDeskW); wi(L"visDeskH", g_cfg.visDeskH);
    wi(L"visDeskLocked", g_cfg.visDeskLocked ? 1 : 0); wi(L"visDeskBg", g_cfg.visDeskBg ? 1 : 0);
    wi(L"showMonCpu", g_cfg.showMonCpu ? 1 : 0); wi(L"showMonRam", g_cfg.showMonRam ? 1 : 0);
    wi(L"showMonNet", g_cfg.showMonNet ? 1 : 0);
    wi(L"visGainMode", g_cfg.visGainMode);
    wi(L"showSettingsBtn", g_cfg.showSettingsBtn ? 1 : 0); wi(L"combinePinnedAndOpen", g_cfg.combinePinnedAndOpen ? 1 : 0);
    wi(L"showWinIndicators", g_cfg.showWinIndicators ? 1 : 0); wi(L"compactTray", g_cfg.compactTray ? 1 : 0);
    wi(L"startMenuStyle", g_cfg.startMenuStyle);
    WritePrivateProfileStringW(L"Panel", L"customIconPath", g_cfg.customIconPath.c_str(), ini.c_str());
}

void LoadSettings(bool preferIni) {
    std::lock_guard<std::mutex> lock(g_cfgMutex);
    std::wstring ini = GetConfigIniPath();
    bool hasIni = preferIni && (GetPrivateProfileIntW(L"Panel", L"IniVer", 0, ini.c_str()) >= 16);
    if (hasIni) {
        g_cfg.themePreset = GetPrivateProfileIntW(L"Panel", L"themePreset", 0, ini.c_str());
        g_cfg.panelStyle = GetPrivateProfileIntW(L"Panel", L"panelStyle", 0, ini.c_str());
        g_cfg.buttonShape = GetPrivateProfileIntW(L"Panel", L"buttonShape", 1, ini.c_str());
        g_cfg.monitorLayout = GetPrivateProfileIntW(L"Panel", L"monitorLayout", 0, ini.c_str());
        g_cfg.monitorTheme = GetPrivateProfileIntW(L"Panel", L"monitorTheme", 0, ini.c_str());
        g_cfg.alignMode = GetPrivateProfileIntW(L"Panel", L"alignMode", 0, ini.c_str());
        g_cfg.panelTop = GetPrivateProfileIntW(L"Panel", L"panelTop", 0, ini.c_str()) != 0;
        g_cfg.cornerRadius = GetPrivateProfileIntW(L"Panel", L"cornerRadius", 10, ini.c_str());
        g_cfg.borderStyle = GetPrivateProfileIntW(L"Panel", L"borderStyle", 0, ini.c_str());
        g_cfg.activeStyle = GetPrivateProfileIntW(L"Panel", L"activeStyle", 0, ini.c_str());
        g_cfg.monoFont = GetPrivateProfileIntW(L"Panel", L"monoFont", 0, ini.c_str()) != 0;
        g_cfg.flatButtons = GetPrivateProfileIntW(L"Panel", L"flatButtons", 0, ini.c_str()) != 0;
        g_cfg.panelHeight = GetPrivateProfileIntW(L"Panel", L"panelHeight", 34, ini.c_str());
        g_cfg.panelOpacity = GetPrivateProfileIntW(L"Panel", L"panelOpacity", 190, ini.c_str());
        g_cfg.blurLevel = GetPrivateProfileIntW(L"Panel", L"blurLevel", 0, ini.c_str());
        g_cfg.uiLang = GetPrivateProfileIntW(L"Panel", L"uiLang", 0, ini.c_str());
        g_cfg.windowMode = GetPrivateProfileIntW(L"Panel", L"windowMode", WIN_ICONS, ini.c_str());
        g_cfg.hideNativeTaskbar = GetPrivateProfileIntW(L"Panel", L"hideNativeTaskbar", 1, ini.c_str()) != 0;
        g_cfg.enableMonitoring = GetPrivateProfileIntW(L"Panel", L"enableMonitoring", 1, ini.c_str()) != 0;
        g_cfg.showTray = GetPrivateProfileIntW(L"Panel", L"showTray", 1, ini.c_str()) != 0;
        g_cfg.showQuickSettings = GetPrivateProfileIntW(L"Panel", L"showQuickSettings", 1, ini.c_str()) != 0;
        g_cfg.showNotifications = GetPrivateProfileIntW(L"Panel", L"showNotifications", 1, ini.c_str()) != 0;
        g_cfg.showLang = GetPrivateProfileIntW(L"Panel", L"showLang", 1, ini.c_str()) != 0;
        g_cfg.showPinnedOnPanel = GetPrivateProfileIntW(L"Panel", L"showPinnedOnPanel", 1, ini.c_str()) != 0;
        g_cfg.showPeekDesktop = GetPrivateProfileIntW(L"Panel", L"showPeekDesktop", 1, ini.c_str()) != 0;
        g_cfg.showSeconds = GetPrivateProfileIntW(L"Panel", L"showSeconds", 0, ini.c_str()) != 0;
        g_cfg.showDate = GetPrivateProfileIntW(L"Panel", L"showDate", 1, ini.c_str()) != 0;
        g_cfg.doNotDisturb = GetPrivateProfileIntW(L"Panel", L"doNotDisturb", 0, ini.c_str()) != 0;
        g_cfg.startIconStyle = GetPrivateProfileIntW(L"Panel", L"startIconStyle", ICON_TERMINAL, ini.c_str());
        g_cfg.notifIconStyle = GetPrivateProfileIntW(L"Panel", L"notifIconStyle", NOTIF_BELL_OUTLINE, ini.c_str());
        g_cfg.volIconStyle = GetPrivateProfileIntW(L"Panel", L"volIconStyle", VOL_SPEAKER, ini.c_str());
        g_cfg.trayIconStyle = GetPrivateProfileIntW(L"Panel", L"trayIconStyle", TRAY_ARROW, ini.c_str());
        g_cfg.monPanelStyle = GetPrivateProfileIntW(L"Panel", L"monPanelStyle", MONP_FULL, ini.c_str());
        g_cfg.showSettingsBtn = GetPrivateProfileIntW(L"Panel", L"showSettingsBtn", 1, ini.c_str()) != 0;
        g_cfg.combinePinnedAndOpen = GetPrivateProfileIntW(L"Panel", L"combinePinnedAndOpen", 1, ini.c_str()) != 0;
        g_cfg.showWinIndicators = GetPrivateProfileIntW(L"Panel", L"showWinIndicators", 1, ini.c_str()) != 0;
        g_cfg.compactTray = GetPrivateProfileIntW(L"Panel", L"compactTray", 0, ini.c_str()) != 0;
        g_cfg.startMenuStyle = GetPrivateProfileIntW(L"Panel", L"startMenuStyle", 0, ini.c_str());
        g_cfg.customAccentIdx = GetPrivateProfileIntW(L"Panel", L"customAccentIdx", -1, ini.c_str());
        g_cfg.iconColorIdx = GetPrivateProfileIntW(L"Panel", L"iconColorIdx", -1, ini.c_str());
        g_cfg.colorizeAllText = GetPrivateProfileIntW(L"Panel", L"colorizeAllText", 0, ini.c_str()) != 0;
        g_cfg.indTop = GetPrivateProfileIntW(L"Panel", L"indTop", 0, ini.c_str()) != 0;
        for (int i = 0; i < 10; ++i) { wchar_t k[16]; swprintf_s(k, L"Col%d", i); g_cfg.elemColors[i] = GetPrivateProfileIntW(L"Panel", k, -1, ini.c_str()); }
        g_cfg.enableVisualizer = GetPrivateProfileIntW(L"Panel", L"enableVisualizer", 1, ini.c_str()) != 0;
        g_cfg.visStyle = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visStyle", 0, ini.c_str()), 0, 7);
        g_cfg.visGainMode = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visGainMode", 0, ini.c_str()), 0, 1);
        g_cfg.visPosition = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visPosition", 0, ini.c_str()), 0, 4);
        g_cfg.visDeskX = (int)GetPrivateProfileIntW(L"Panel", L"visDeskX", -1, ini.c_str());
        g_cfg.visDeskY = (int)GetPrivateProfileIntW(L"Panel", L"visDeskY", -1, ini.c_str());
        g_cfg.visDeskW = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visDeskW", 460, ini.c_str()), 160, 1200);
        g_cfg.visDeskH = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visDeskH", 150, ini.c_str()), 60, 600);
        g_cfg.visDeskLocked = GetPrivateProfileIntW(L"Panel", L"visDeskLocked", 1, ini.c_str()) != 0;
        g_cfg.visDeskBg = GetPrivateProfileIntW(L"Panel", L"visDeskBg", 0, ini.c_str()) != 0;
        g_cfg.showMonCpu = GetPrivateProfileIntW(L"Panel", L"showMonCpu", 1, ini.c_str()) != 0;
        g_cfg.showMonRam = GetPrivateProfileIntW(L"Panel", L"showMonRam", 1, ini.c_str()) != 0;
        g_cfg.showMonNet = GetPrivateProfileIntW(L"Panel", L"showMonNet", 1, ini.c_str()) != 0;
        g_cfg.visWidth = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visWidth", 96, ini.c_str()), 48, 200);
        g_cfg.visBarCount = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visBarCount", 14, ini.c_str()), 6, 32);
        g_cfg.visSensitivity = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visSensitivity", 140, ini.c_str()), 50, 300);
        g_cfg.visColorMode = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visColorMode", 0, ini.c_str()), 0, 3);
        g_cfg.visCustomColor = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visCustomColor", 0, ini.c_str()), 0, 7);
        g_cfg.visShowPeaks = GetPrivateProfileIntW(L"Panel", L"visShowPeaks", 1, ini.c_str()) != 0;
        g_cfg.visRounded = GetPrivateProfileIntW(L"Panel", L"visRounded", 1, ini.c_str()) != 0;
        g_cfg.visOpacity = std::clamp((int)GetPrivateProfileIntW(L"Panel", L"visOpacity", 210, ini.c_str()), 60, 255);
        wchar_t ic[MAX_PATH] = {};
        GetPrivateProfileStringW(L"Panel", L"customIconPath", L"", ic, MAX_PATH, ini.c_str());
        g_cfg.customIconPath = ic;
    } else {
        PCWSTR th = Wh_GetStringSetting(L"themePreset");
        std::wstring ts = th ? th : L"dark_glass"; Wh_FreeStringSetting(th);
        if (ts == L"catppuccin") g_cfg.themePreset = 1;
        else if (ts == L"nord") g_cfg.themePreset = 2;
        else if (ts == L"cyberpunk") g_cfg.themePreset = 3;
        else if (ts == L"oled") g_cfg.themePreset = 4;
        else if (ts == L"dracula") g_cfg.themePreset = 5;
        else if (ts == L"gruvbox") g_cfg.themePreset = 6;
        else if (ts == L"tokyo") g_cfg.themePreset = 7;
        else if (ts == L"mono") g_cfg.themePreset = 8;
        else if (ts == L"light_glass") g_cfg.themePreset = 9;
        else g_cfg.themePreset = 0;

        PCWSTR ps = Wh_GetStringSetting(L"panelStyle");
        std::wstring pss = ps ? ps : L"classic"; Wh_FreeStringSetting(ps);
        if (pss == L"floating") g_cfg.panelStyle = PSTYLE_FLOATING;
        else if (pss == L"dock") g_cfg.panelStyle = PSTYLE_DOCK;
        else if (pss == L"islands") g_cfg.panelStyle = PSTYLE_ISLANDS;
        else g_cfg.panelStyle = PSTYLE_CLASSIC;

        PCWSTR am = Wh_GetStringSetting(L"alignMode");
        std::wstring as = am ? am : L"left"; Wh_FreeStringSetting(am);
        if (as == L"center_apps") g_cfg.alignMode = ALIGN_CENTER_APPS;
        else if (as == L"center_all") g_cfg.alignMode = ALIGN_CENTER_ALL;
        else g_cfg.alignMode = ALIGN_CENTER_ALL;

        g_cfg.panelTop = Wh_GetIntSetting(L"panelTop") != 0;
        g_cfg.panelHeight = std::clamp(Wh_GetIntSetting(L"panelHeight"), 26, 48);
        g_cfg.panelOpacity = std::clamp(Wh_GetIntSetting(L"panelOpacity"), 30, 255);
        g_cfg.hideNativeTaskbar = Wh_GetIntSetting(L"hideNativeTaskbar") != 0;
    }
}

void SetNativeTaskbarVisibility(bool show) {
    HWND hTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (hTaskbar) ShowWindow(hTaskbar, show ? SW_SHOW : SW_HIDE);
}

void UpdateSystemStats() {
    SYSTEM_INFO si; GetSystemInfo(&si); g_cpuCores = (int)si.dwNumberOfProcessors;
    FILETIME ftIdle, ftKernel, ftUser;
    if (GetSystemTimes(&ftIdle, &ftKernel, &ftUser)) {
        auto toU64 = [](const FILETIME& f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; };
        ULONGLONG idle = toU64(ftIdle), kernel = toU64(ftKernel), user = toU64(ftUser);
        if (g_prevKernel != 0) {
            ULONGLONG dIdle = idle - g_prevIdle, dTotal = (kernel - g_prevKernel) + (user - g_prevUser);
            if (dTotal > 0) g_cpuPercent = std::clamp((int)((dTotal - dIdle) * 100 / dTotal), 0, 100);
        }
        g_prevIdle = idle; g_prevKernel = kernel; g_prevUser = user;
    }
    g_cpuHist.pop_front(); g_cpuHist.push_back(g_cpuPercent);

    MEMORYSTATUSEX mem = {}; mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        g_ramPercent = (int)mem.dwMemoryLoad;
        g_ramTotalGB = (double)mem.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
        g_ramUsedGB = (double)(mem.ullTotalPhys - mem.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
    }
    g_ramHist.pop_front(); g_ramHist.push_back(g_ramPercent);

    ULARGE_INTEGER freeAvail = {}, totalBytes = {};
    if (GetDiskFreeSpaceExW(L"C:\\", &freeAvail, &totalBytes, nullptr)) {
        g_diskTotalGB = (double)totalBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
        g_diskUsedGB = (double)(totalBytes.QuadPart - freeAvail.QuadPart) / (1024.0 * 1024.0 * 1024.0);
    }

    DWORD sz = 0; GetIfTable(nullptr, &sz, FALSE);
    if (sz > 0) {
        std::vector<BYTE> buf(sz);
        auto* pTable = reinterpret_cast<MIB_IFTABLE*>(buf.data());
        if (GetIfTable(pTable, &sz, FALSE) == NO_ERROR) {
            ULONGLONG inB = 0, outB = 0;
            for (DWORD i = 0; i < pTable->dwNumEntries; ++i) {
                if (pTable->table[i].dwType != IF_TYPE_SOFTWARE_LOOPBACK) { inB += pTable->table[i].dwInOctets; outB += pTable->table[i].dwOutOctets; }
            }
            DWORD now = GetTickCount();
            if (g_prevNetTick != 0 && now > g_prevNetTick) {
                double dt = (double)(now - g_prevNetTick) / 1000.0;
                if (inB >= g_prevInBytes) g_netDownKB = ((double)(inB - g_prevInBytes) / 1024.0) / dt;
                if (outB >= g_prevOutBytes) g_netUpKB = ((double)(outB - g_prevOutBytes) / 1024.0) / dt;
            }
            g_prevInBytes = inB; g_prevOutBytes = outB; g_prevNetTick = now;
        }
    }
    int netPct = std::clamp((int)(g_netDownKB / 50.0), 0, 100);
    g_netHist.pop_front(); g_netHist.push_back(netPct);
}

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    auto* list = reinterpret_cast<std::vector<WindowItem>*>(lParam);
    if (!IsWindowVisible(hwnd) || hwnd == g_panelHwnd || hwnd == g_startMenuHwnd || hwnd == g_monHwnd ||
        hwnd == g_calendarHwnd || hwnd == g_settingsHwnd || hwnd == g_trayHwnd || hwnd == g_notifHwnd || hwnd == g_quickHwnd || hwnd == g_previewHwnd || hwnd == g_ctxMenuHwnd) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;
    LONG exStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW) return TRUE;
    int cloaked = 0; DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    if (cloaked) return TRUE;
    wchar_t title[256] = {}; GetWindowTextW(hwnd, title, 256);
    if (wcslen(title) == 0) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    std::wstring exe = GetProcessExePath(pid);
    DWORD_PTR resIc = 0;
    HICON hIcon = nullptr;
    if (SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 40, &resIc)) hIcon = (HICON)resIc;
    if (!hIcon) hIcon = (HICON)GetClassLongPtrW(hwnd, GCLP_HICON);
    if (!hIcon && SendMessageTimeoutW(hwnd, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 40, &resIc)) hIcon = (HICON)resIc;
    if (!hIcon) hIcon = (HICON)GetClassLongPtrW(hwnd, GCLP_HICONSM);
    bool owns = false;
    if (!hIcon && !exe.empty()) {
        if (ExtractIconExW(exe.c_str(), 0, &hIcon, nullptr, 1) > 0 && hIcon) owns = true;
    }
    if (!hIcon) {
        std::wstring tl = ToLowerStr(title);
        if (tl.find(L"настройки") != std::wstring::npos || tl.find(L"settings") != std::wstring::npos) {
            if (ExtractIconExW(L"C:\\Windows\\System32\\shell32.dll", 316, &hIcon, nullptr, 1) > 0 && hIcon) owns = true;
        }
        if (!hIcon && ExtractIconExW(L"C:\\Windows\\System32\\shell32.dll", 2, &hIcon, nullptr, 1) > 0 && hIcon) owns = true;
    }
    list->push_back({hwnd, title, exe, hIcon, {0}, hwnd == GetForegroundWindow(), owns});
    return TRUE;
}

BOOL CALLBACK EnumTrayAppsProc(HWND hwnd, LPARAM lParam) {
    auto* list = reinterpret_cast<std::vector<TrayAppItem>*>(lParam);
    if (hwnd == g_panelHwnd || hwnd == g_trayHwnd) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    std::wstring exe = GetProcessExePath(pid);
    if (exe.empty()) return TRUE;
    std::wstring low = ToLowerStr(exe);
    if (low.find(L"\\windows\\") != std::wstring::npos || low.find(L"\\system32\\") != std::wstring::npos ||
        low.find(L"\\windowsapps\\") != std::wstring::npos || low.find(L"\\systemapps\\") != std::wstring::npos ||
        low.find(L"amdow") != std::wstring::npos || low.find(L"amdrsserv") != std::wstring::npos ||
        low.find(L"shellhost") != std::wstring::npos || low.find(L"msedgewebview") != std::wstring::npos ||
        low.find(L"steamwebhelper") != std::wstring::npos || low.find(L"textinputhost") != std::wstring::npos ||
        low.find(L"mediacontrols") != std::wstring::npos || low.find(L"crossdevice") != std::wstring::npos ||
        low.find(L"microsoftstart") != std::wstring::npos || low.find(L"applicationframehost") != std::wstring::npos ||
        low.find(L"searchhost") != std::wstring::npos || low.find(L"widgets") != std::wstring::npos ||
        low.find(L"firefox") != std::wstring::npos || low.find(L"chrome") != std::wstring::npos ||
        low.find(L"msedge") != std::wstring::npos || low.find(L"opera") != std::wstring::npos ||
        low.find(L"brave") != std::wstring::npos || low.find(L"vscodium") != std::wstring::npos ||
        low.find(L"\\code.exe") != std::wstring::npos || low.find(L"windowsterminal") != std::wstring::npos ||
        low.find(L"\\cmd.exe") != std::wstring::npos || low.find(L"powershell") != std::wstring::npos) return TRUE;
    std::wstring name = GetFileNameFromPath(exe);
    for (const auto& h : g_hiddenTrayApps) if (_wcsicmp(h.c_str(), name.c_str()) == 0) return TRUE;
    for (const auto& ex : *list) if (_wcsicmp(ex.name.c_str(), name.c_str()) == 0) return TRUE;
    HICON hIcon = nullptr;
    if (ExtractIconExW(exe.c_str(), 0, &hIcon, nullptr, 1) == 0 || !hIcon) return TRUE;
    list->push_back({name, exe, hwnd, hIcon, {0}});
    return list->size() < 12;
}

void RefreshTrayApps() {
    for (auto& t : g_trayApps) if (t.hIcon) DestroyIcon(t.hIcon);
    g_trayApps.clear();
    EnumWindows(EnumTrayAppsProc, reinterpret_cast<LPARAM>(&g_trayApps));
}

struct FindWinCtx { std::wstring exeLow; HWND found = nullptr; };
BOOL CALLBACK FindAppWindowProc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<FindWinCtx*>(lp);
    if (GetWindow(hwnd, GW_OWNER) != nullptr || !IsWindowEnabled(hwnd)) return TRUE;
    RECT r = {}; GetWindowRect(hwnd, &r);
    if ((r.right - r.left) < 120 || (r.bottom - r.top) < 120) return TRUE;
    wchar_t title[128] = {}; GetWindowTextW(hwnd, title, 128);
    if (wcslen(title) == 0) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    std::wstring exe = ToLowerStr(GetProcessExePath(pid));
    if (!exe.empty() && exe.find(ctx->exeLow) != std::wstring::npos) {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

void OpenTrayAppSmart(const TrayAppItem& app) {
    std::wstring low = ToLowerStr(app.name);
    if (low.find(L"steam") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"steam://open/main", nullptr, nullptr, SW_SHOW);
        return;
    }
    if (low.find(L"discord") != std::wstring::npos) {
        ShellExecuteW(nullptr, L"open", L"discord://", nullptr, nullptr, SW_SHOW);
        return;
    }
    if (low.find(L"radeonsoftware") != std::wstring::npos) {
        HWND hAmd = FindWindowW(nullptr, L"AMD Software: Adrenalin Edition");
        if (hAmd) { ShowWindow(hAmd, SW_RESTORE); SwitchToThisWindow(hAmd, TRUE); }
        else ShellExecuteW(nullptr, L"open", app.exePath.c_str(), nullptr, nullptr, SW_SHOW);
        return;
    }
    FindWinCtx ctx{low, nullptr};
    EnumWindows(FindAppWindowProc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.found && IsWindow(ctx.found)) {
        ShowWindow(ctx.found, SW_RESTORE);
        SwitchToThisWindow(ctx.found, TRUE);
        return;
    }
    if (IsWindow(app.hwnd) && GetWindowTextLengthW(app.hwnd) > 0) {
        ShowWindow(app.hwnd, SW_SHOW);
        SwitchToThisWindow(app.hwnd, TRUE);
    } else {
        ShellExecuteW(nullptr, L"open", app.exePath.c_str(), nullptr, nullptr, SW_SHOW);
    }
}

void DrawRoundedRect(Graphics& g, Brush* brush, Pen* pen, RectF rect, REAL radius) {
    if (radius <= 0.5f) {
        if (brush) g.FillRectangle(brush, rect);
        if (pen) g.DrawRectangle(pen, rect);
        return;
    }
    REAL d = radius * 2.0f;
    if (d > rect.Width) d = rect.Width;
    if (d > rect.Height) d = rect.Height;
    GraphicsPath path;
    path.AddArc(rect.X, rect.Y, d, d, 180, 90);
    path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270, 90);
    path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0, 90);
    path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90, 90);
    path.CloseFigure();
    if (brush) g.FillPath(brush, &path);
    if (pen) g.DrawPath(pen, &path);
}

void DrawToggleSwitch(Graphics& g, REAL x, REAL y, bool on, const ThemeColors& t) {
    RectF track(x, y, 32.0f, 18.0f);
    SolidBrush tb(on ? t.accent : Color(60, 255, 255, 255));
    Pen tp(on ? t.accent : t.border, 1.0f);
    DrawRoundedRect(g, &tb, &tp, track, 9.0f);
    SolidBrush knob(Color(255, 248, 250, 255));
    REAL kx = on ? (x + 16.0f) : (x + 2.0f);
    g.FillEllipse(&knob, kx, y + 2.0f, 14.0f, 14.0f);
}

void DrawNotifEmblem(Graphics& g, RectF r, Color col, int style, bool dnd) {
    REAL cx = r.X + r.Width / 2.0f, cy = r.Y + r.Height / 2.0f;
    Pen p(col, 1.4f); SolidBrush b(col);
    if (style == NOTIF_BELL_OUTLINE || style == NOTIF_BELL_SOLID) {
        GraphicsPath gp;
        gp.AddArc(cx - 4.0f, cy - 5.5f, 8.0f, 8.0f, 180, 180);
        gp.AddLine(cx + 4.0f, cy - 1.5f, cx + 5.5f, cy + 3.0f);
        gp.AddLine(cx + 5.5f, cy + 3.0f, cx - 5.5f, cy + 3.0f);
        gp.CloseFigure();
        if (style == NOTIF_BELL_SOLID) g.FillPath(&b, &gp); else g.DrawPath(&p, &gp);
        g.FillEllipse(&b, cx - 1.5f, cy + 3.5f, 3.0f, 2.5f);
    } else if (style == NOTIF_MAIL) {
        RectF mr(cx - 6.0f, cy - 4.0f, 12.0f, 8.0f);
        g.DrawRectangle(&p, mr);
        g.DrawLine(&p, cx - 6.0f, cy - 4.0f, cx, cy + 0.5f);
        g.DrawLine(&p, cx + 6.0f, cy - 4.0f, cx, cy + 0.5f);
    } else {
        g.DrawEllipse(&p, cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
        if (!g_notifs.empty()) g.FillEllipse(&b, cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
    }
    if (dnd) { Pen dp(Color(255, 255, 85, 105), 1.6f); g.DrawLine(&dp, cx - 6.0f, cy + 6.0f, cx + 6.0f, cy - 6.0f); }
}

void DrawVolEmblem(Graphics& g, RectF r, Color col, int style, bool muted, int pct) {
    REAL cx = r.X + r.Width / 2.0f, cy = r.Y + r.Height / 2.0f;
    Pen p(col, 1.5f); SolidBrush b(col);
    if (style == VOL_EQ) {
        REAL h1 = muted ? 2.0f : 7.0f, h2 = muted ? 2.0f : 11.0f, h3 = muted ? 2.0f : 5.0f;
        g.FillRectangle(&b, cx - 5.0f, cy + 5.0f - h1, 2.5f, h1);
        g.FillRectangle(&b, cx - 1.2f, cy + 5.0f - h2, 2.5f, h2);
        g.FillRectangle(&b, cx + 2.6f, cy + 5.0f - h3, 2.5f, h3);
    } else if (style == VOL_HEADPHONES) {
        g.DrawArc(&p, cx - 5.5f, cy - 5.5f, 11.0f, 10.0f, 180, 180);
        g.FillRectangle(&b, cx - 6.0f, cy - 0.5f, 2.5f, 5.5f);
        g.FillRectangle(&b, cx + 3.5f, cy - 0.5f, 2.5f, 5.5f);
    } else if (style == VOL_PERCENT) {
        FontFamily ff(L"Segoe UI"); Font f(&ff, 10.0f, FontStyleBold, UnitPixel);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        wchar_t buf[16]; swprintf_s(buf, muted ? L"MUTE" : L"%d%%", pct);
        g.DrawString(buf, -1, &f, r, &sf, &b);
    } else {
        PointF spk[] = {{cx - 6, cy - 2}, {cx - 3, cy - 2}, {cx + 1, cy - 5}, {cx + 1, cy + 5}, {cx - 3, cy + 2}, {cx - 6, cy + 2}};
        g.FillPolygon(&b, spk, 6);
        if (muted) {
            Pen mp(Color(255, 255, 90, 105), 1.6f);
            g.DrawLine(&mp, cx + 3.0f, cy - 3.0f, cx + 7.0f, cy + 3.0f);
            g.DrawLine(&mp, cx + 7.0f, cy - 3.0f, cx + 3.0f, cy + 3.0f);
        } else {
            g.DrawArc(&p, cx + 1.0f, cy - 3.5f, 4.0f, 7.0f, -60, 120);
            g.DrawArc(&p, cx + 2.5f, cy - 5.5f, 6.0f, 11.0f, -60, 120);
        }
    }
}

void DrawTrayEmblem(Graphics& g, RectF r, Color col, int style, bool top) {
    REAL cx = r.X + r.Width / 2.0f, cy = r.Y + r.Height / 2.0f;
    Pen p(col, 1.5f); SolidBrush b(col);
    if (style == TRAY_DOTS) {
        g.FillEllipse(&b, cx - 4.0f, cy - 4.0f, 3.0f, 3.0f); g.FillEllipse(&b, cx + 1.0f, cy - 4.0f, 3.0f, 3.0f);
        g.FillEllipse(&b, cx - 4.0f, cy + 1.0f, 3.0f, 3.0f); g.FillEllipse(&b, cx + 1.0f, cy + 1.0f, 3.0f, 3.0f);
    } else if (style == TRAY_STACK) {
        g.DrawLine(&p, cx - 5.0f, cy - 3.0f, cx + 5.0f, cy - 3.0f);
        g.DrawLine(&p, cx - 5.0f, cy, cx + 5.0f, cy);
        g.DrawLine(&p, cx - 5.0f, cy + 3.0f, cx + 5.0f, cy + 3.0f);
    } else if (style == TRAY_PLUS) {
        g.DrawEllipse(&p, cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
        g.DrawLine(&p, cx - 3.0f, cy, cx + 3.0f, cy);
        g.DrawLine(&p, cx, cy - 3.0f, cx, cy + 3.0f);
    } else {
        REAL dy = top ? -2.0f : 2.0f;
        g.DrawLine(&p, cx - 4.0f, cy + dy, cx, cy - dy);
        g.DrawLine(&p, cx, cy - dy, cx + 4.0f, cy + dy);
    }
}

void DrawStartEmblem(Graphics& g, RectF btnRect, Color iconColor, int styleOverride = -1) {
    int st = (styleOverride >= 0) ? styleOverride : g_cfg.startIconStyle;
    if (st == ICON_CUSTOM && !g_cfg.customIconPath.empty()) {
        Bitmap bmp(g_cfg.customIconPath.c_str());
        if (bmp.GetLastStatus() == Ok) {
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            UINT iw = bmp.GetWidth(), ih = bmp.GetHeight();
            REAL sz = std::min(btnRect.Width, btnRect.Height) - 6.0f;
            RectF dst(btnRect.X + (btnRect.Width - sz) / 2.0f, btnRect.Y + (btnRect.Height - sz) / 2.0f, sz, sz);
            if (ih >= iw * 2) {
                int stateIdx = g_startPressed ? 2 : (g_startHover ? 1 : 0);
                REAL frameH = (REAL)ih / 3.0f;
                g.DrawImage(&bmp, dst, 0.0f, (REAL)stateIdx * frameH, (REAL)iw, frameH, UnitPixel);
            } else g.DrawImage(&bmp, dst);
            return;
        }
    }
    REAL cx = btnRect.X + btnRect.Width / 2.0f, cy = btnRect.Y + btnRect.Height / 2.0f;
    SolidBrush br(iconColor); Pen p(iconColor, 1.5f);
    if (st == ICON_GRID) {
        REAL sz = 4.5f, gap = 2.0f;
        g.FillRectangle(&br, cx - sz - gap / 2, cy - sz - gap / 2, sz, sz);
        g.FillRectangle(&br, cx + gap / 2, cy - sz - gap / 2, sz, sz);
        g.FillRectangle(&br, cx - sz - gap / 2, cy + gap / 2, sz, sz);
        g.FillRectangle(&br, cx + gap / 2, cy + gap / 2, sz, sz);
    } else if (st == ICON_RING) {
        Pen rp(iconColor, 2.0f);
        g.DrawEllipse(&rp, cx - 5.5f, cy - 5.5f, 11.0f, 11.0f);
        g.FillEllipse(&br, cx - 2.0f, cy - 2.0f, 4.0f, 4.0f);
    } else if (st == ICON_DIAMOND) {
        PointF pts[] = {{cx, cy - 6.5f}, {cx + 6.5f, cy}, {cx, cy + 6.5f}, {cx - 6.5f, cy}};
        g.DrawPolygon(&p, pts, 4);
        g.FillEllipse(&br, cx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
    } else if (st == ICON_BOLT) {
        PointF pts[] = {{cx + 1.0f, cy - 6.5f}, {cx - 4.0f, cy + 0.5f}, {cx, cy + 0.5f}, {cx - 1.0f, cy + 6.5f}, {cx + 4.0f, cy - 0.5f}, {cx, cy - 0.5f}};
        g.FillPolygon(&br, pts, 6);
    } else {
        FontFamily ff(L"Consolas"); Font f(&ff, 12.0f, FontStyleBold, UnitPixel);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(L">_", -1, &f, btnRect, &sf, &br);
    }
}

template <typename DrawFn>
void RenderLayeredSurface(HWND hwnd, DrawFn drawFn) {
    if (!hwnd || !IsWindow(hwnd)) return;
    RECT rc; GetWindowRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    HDC hdcScreen = GetDC(nullptr), hdcMem = CreateCompatibleDC(hdcScreen);
    BITMAPINFO bmi = {}; bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w; bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;
    void* pvBits = nullptr;
    HBITMAP hBmp = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pvBits, nullptr, 0);
    HBITMAP hOld = (HBITMAP)SelectObject(hdcMem, hBmp);
    Graphics g(hdcMem);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.Clear(Color(0, 0, 0, 0));
    drawFn(g, w, h);
    POINT ptSrc = {0, 0}, ptDst = {rc.left, rc.top}; SIZE sizeWnd = {w, h};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd, hdcScreen, &ptDst, &sizeWnd, hdcMem, &ptSrc, 0, &bf, ULW_ALPHA);
    SelectObject(hdcMem, hOld); DeleteObject(hBmp); DeleteDC(hdcMem); ReleaseDC(nullptr, hdcScreen);
}

void DrawCleanIcon(Graphics& g, HICON hIcon, REAL x, REAL y, REAL sz) {
    if (!hIcon) return;
    ICONINFO ii = {};
    if (GetIconInfo(hIcon, &ii)) {
        BITMAP bm = {};
        if (ii.hbmColor && GetObjectW(ii.hbmColor, sizeof(bm), &bm) && bm.bmWidth > 0 && bm.bmHeight > 0) {
            int w = bm.bmWidth, h = bm.bmHeight;
            std::vector<BYTE> px((size_t)w * (size_t)h * 4, 0);
            BITMAPINFO bi = {};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            HDC hdc = GetDC(nullptr);
            if (GetDIBits(hdc, ii.hbmColor, 0, h, px.data(), &bi, DIB_RGB_COLORS)) {
                bool hasAlpha = false;
                for (size_t i = 3; i < px.size(); i += 4) { if (px[i] != 0) { hasAlpha = true; break; } }
                if (!hasAlpha && ii.hbmMask) {
                    std::vector<BYTE> mpx((size_t)w * (size_t)h * 4, 0);
                    if (GetDIBits(hdc, ii.hbmMask, 0, h, mpx.data(), &bi, DIB_RGB_COLORS)) {
                        for (size_t i = 0; i < px.size(); i += 4) px[i + 3] = (mpx[i] == 0) ? 255 : 0;
                    }
                }
                Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, px.data());
                if (bmp.GetLastStatus() == Ok) {
                    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                    g.DrawImage(&bmp, RectF(x, y, sz, sz));
                }
            }
            ReleaseDC(nullptr, hdc);
            if (ii.hbmColor) DeleteObject(ii.hbmColor);
            if (ii.hbmMask) DeleteObject(ii.hbmMask);
            return;
        }
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
    }
    Bitmap bmp(hIcon);
    if (bmp.GetLastStatus() == Ok) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(&bmp, RectF(x, y, sz, sz));
    }
}

std::vector<int> FindAllWindowsForPinned(const PinnedApp& app) {
    std::vector<int> res;
    std::wstring target = app.path;
    if (ToLowerStr(app.path).find(L".lnk") != std::wstring::npos) {
        std::wstring ip; int ii = 0;
        ResolveShortcutInfo(app.path, target, ip, ii);
    }
    std::wstring pBase = ToLowerStr(GetFileNameFromPath(target));
    std::wstring nBase = ToLowerStr(app.name);
    bool isWebOrBrowserWrapper = (pBase == L"firefox" || pBase == L"chrome" || pBase == L"msedge" || pBase == L"opera" || pBase == L"brave" ||
                                  target.rfind(L"http://", 0) == 0 || target.rfind(L"https://", 0) == 0);
    for (size_t i = 0; i < g_windowItems.size(); ++i) {
        std::wstring wBase = ToLowerStr(GetFileNameFromPath(g_windowItems[i].exePath));
        if (wBase.empty()) continue;
        if (isWebOrBrowserWrapper && nBase != L"firefox" && nBase != L"chrome" && nBase != L"msedge" && nBase != L"opera" && nBase != L"brave") {
            if (ToLowerStr(g_windowItems[i].title).find(nBase) != std::wstring::npos) res.push_back((int)i);
            continue;
        }
        if (wBase == pBase || wBase == nBase) res.push_back((int)i);
    }
    return res;
}

std::vector<HWND> FindAllWindowsForExe(const std::wstring& exePath) {
    std::vector<HWND> res;
    std::wstring eBase = ToLowerStr(GetFileNameFromPath(exePath));
    for (const auto& w : g_windowItems) {
        if (!eBase.empty() && ToLowerStr(GetFileNameFromPath(w.exePath)) == eBase) res.push_back(w.hwnd);
    }
    return res;
}

int FindOpenWindowForPinned(const PinnedApp& app) {
    std::wstring target = app.path;
    if (ToLowerStr(app.path).find(L".lnk") != std::wstring::npos) {
        std::wstring ip; int ii = 0;
        ResolveShortcutInfo(app.path, target, ip, ii);
    }
    std::wstring pBase = ToLowerStr(GetFileNameFromPath(target));
    std::wstring nBase = ToLowerStr(app.name);
    bool isWebOrBrowserWrapper = (pBase == L"firefox" || pBase == L"chrome" || pBase == L"msedge" || pBase == L"opera" || pBase == L"brave" ||
                                  target.rfind(L"http://", 0) == 0 || target.rfind(L"https://", 0) == 0);
    for (size_t i = 0; i < g_windowItems.size(); ++i) {
        std::wstring wBase = ToLowerStr(GetFileNameFromPath(g_windowItems[i].exePath));
        if (wBase.empty()) continue;
        if (isWebOrBrowserWrapper && nBase != L"firefox" && nBase != L"chrome" && nBase != L"msedge" && nBase != L"opera" && nBase != L"brave") {
            if (ToLowerStr(g_windowItems[i].title).find(nBase) != std::wstring::npos) return (int)i;
            continue;
        }
        if (wBase == pBase || wBase == nBase) return (int)i;
    }
    return -1;
}

bool IsHoverRect(const RectF& r) {
    return g_mousePos.x >= (LONG)r.X && g_mousePos.x <= (LONG)(r.X + r.Width) &&
           g_mousePos.y >= (LONG)r.Y && g_mousePos.y <= (LONG)(r.Y + r.Height);
}

Color GetVisualizerBarColor(int idx, int total, const ThemeColors& t, BYTE alpha) {
    if (g_cfg.visColorMode == 1) {
        float h = ((float)idx / (float)std::max(1, total)) * 6.0f;
        int sec = (int)h % 6;
        float f = h - (int)h;
        BYTE q = (BYTE)(255.0f * (1.0f - f)), u = (BYTE)(255.0f * f);
        BYTE r = 255, g = 255, b = 255;
        if (sec == 0) { r = 255; g = u; b = 60; }
        else if (sec == 1) { r = q; g = 255; b = 60; }
        else if (sec == 2) { r = 60; g = 255; b = u; }
        else if (sec == 3) { r = 60; g = q; b = 255; }
        else if (sec == 4) { r = u; g = 60; b = 255; }
        else { r = 255; g = 60; b = q; }
        return Color(alpha, r, g, b);
    }
    if (g_cfg.visColorMode == 2) {
        float k = (float)idx / (float)std::max(1, total - 1);
        BYTE r = (BYTE)(0.0f + k * 255.0f);
        BYTE g = (BYTE)(225.0f - k * 180.0f);
        BYTE b = (BYTE)(255.0f - k * 90.0f);
        return Color(alpha, r, g, b);
    }
    Color base = (g_cfg.visColorMode == 3) ? g_accentChoices[std::clamp(g_cfg.visCustomColor, 0, 7)] : t.accent;
    return Color(alpha, base.GetR(), base.GetG(), base.GetB());
}

void DrawVisualizer(Graphics& g, RectF rect, const ThemeColors& t, bool isBg) {
    int count = isBg ? std::min(VIS_MAX_BARS, std::max(16, (int)(rect.Width / 22.0f))) : std::clamp(g_cfg.visBarCount, 6, VIS_MAX_BARS);
    BYTE alpha = (BYTE)std::clamp(isBg ? (g_cfg.visOpacity * 45 / 100) : g_cfg.visOpacity, 25, 255);
    REAL padX = isBg ? 6.0f : 4.0f, padY = isBg ? 2.0f : 4.0f;
    REAL innerW = rect.Width - padX * 2.0f;
    REAL innerH = rect.Height - padY * 2.0f;
    if (innerW <= 4.0f || innerH <= 4.0f) return;
    REAL x0 = rect.X + padX, y0 = rect.Y + padY;

    if (g_cfg.visStyle == 6) {
        REAL cx = rect.X + rect.Width * 0.5f, cy = rect.Y + rect.Height * 0.5f;
        REAL maxR = std::min(innerW, innerH) * 0.45f;
        REAL baseR = maxR * (0.72f + g_visBandLow * 0.16f);
        int nPts = isBg ? 72 : (innerH > 100.0f ? 140 : 64);
        float cosY = std::cos(g_visRotY), sinY = std::sin(g_visRotY);
        float cosX = std::cos(g_visRotX), sinX = std::sin(g_visRotX);

        Color cMain = GetVisualizerBarColor(0, 3, t, alpha);
        Color cSec  = GetVisualizerBarColor(1, 3, t, alpha);
        Color cPeak = GetVisualizerBarColor(2, 3, t, std::min(255, (int)alpha + 40));

        // Soft pulsing core glow
        REAL glowR = baseR * (0.85f + g_visBandLow * 0.35f);
        for (int gStep = 3; gStep >= 1; --gStep) {
            REAL gr = glowR * ((REAL)gStep / 3.0f);
            SolidBrush gb(Color((BYTE)std::clamp((int)(alpha * (0.06f + g_visBandLow * 0.08f) * (4 - gStep) / 3.0f), 4, 70), cMain.GetR(), cMain.GetG(), cMain.GetB()));
            g.FillEllipse(&gb, cx - gr, cy - gr, gr * 2.0f, gr * 2.0f);
        }

        struct SpherePt { REAL x, y, sz; float z; Color col; };
        std::vector<SpherePt> pts;
        pts.reserve((size_t)nPts);

        for (int i = 0; i < nPts; ++i) {
            float y0 = 1.0f - ((float)i / (float)(nPts - 1)) * 2.0f;
            float rSlice = std::sqrt(std::max(0.0f, 1.0f - y0 * y0));
            float theta = (float)i * 2.3999632f; // Golden angle
            float x0 = std::cos(theta) * rSlice;
            float z0 = std::sin(theta) * rSlice;

            float band = std::fabs(std::sin(y0 * 3.5f + g_visPhase * 0.9f) * std::cos(theta * 2.0f - g_visPhase * 0.6f));
            float disp = 1.0f + g_visBandMid * 0.18f * band + g_visBandHigh * 0.14f * std::sin((float)i * 0.7f + g_visPhase);
            float rad = baseR * disp;

            float x1 = x0 * cosY - z0 * sinY, z1 = z0 * cosY + x0 * sinY;
            float y2 = y0 * cosX - z1 * sinX, z2 = z1 * cosX + y0 * sinX;
            float fov = 420.0f / std::max(140.0f, 420.0f + z2 * baseR);
            REAL px = cx + x1 * rad * fov;
            REAL py = cy + y2 * rad * fov;

            float depth = std::clamp((1.0f - z2) * 0.5f, 0.0f, 1.0f); // 1=front, 0=back
            BYTE pa = (BYTE)std::clamp((int)((float)alpha * (0.20f + 0.80f * depth)), 18, 255);
            Color baseC = (band > 0.55f && g_visBandHigh > 0.35f) ? cPeak : (y0 > 0.0f ? cMain : cSec);
            REAL dotSz = std::clamp((maxR * 0.048f) * (0.45f + 0.85f * depth) * (1.0f + g_visBandLow * 0.3f), 1.8f, 6.5f);
            pts.push_back({px, py, dotSz, z2, Color(pa, baseC.GetR(), baseC.GetG(), baseC.GetB())});
        }
        std::sort(pts.begin(), pts.end(), [](const SpherePt& a, const SpherePt& b) { return a.z > b.z; });
        for (const auto& p : pts) {
            SolidBrush pb(p.col);
            g.FillEllipse(&pb, p.x - p.sz * 0.5f, p.y - p.sz * 0.5f, p.sz, p.sz);
        }
        return;
    }

    if (g_cfg.visStyle == 7) {
        REAL cx = rect.X + rect.Width * 0.5f, cy = rect.Y + rect.Height * 0.5f;
        REAL maxR = std::min(innerW, innerH) * 0.44f;
        REAL baseR = maxR * (0.68f + g_visBandLow * 0.14f);
        int ptsCount = std::clamp(count * 2, 24, 48);

        // Soft pulsing core
        REAL coreR = baseR * (0.75f + g_visBandLow * 0.30f);
        Color cGlow = GetVisualizerBarColor(0, 3, t, (BYTE)std::clamp((int)(alpha * 0.22f), 12, 80));
        SolidBrush glowB(cGlow);
        g.FillEllipse(&glowB, cx - coreR, cy - coreR, coreR * 2.0f, coreR * 2.0f);

        // 3 overlapping organic plasma waves (Spicetify Orb style)
        for (int layer = 0; layer < 3; ++layer) {
            std::vector<PointF> ringPts;
            ringPts.reserve((size_t)ptsCount);
            float dir = (layer % 2 == 0) ? 1.0f : -1.2f;
            float phaseOff = g_visPhase * dir + (float)layer * 2.094f;
            float energy = (layer == 0) ? g_visBandLow : ((layer == 1) ? g_visBandMid : g_visBandHigh);
            REAL amp = maxR * (0.14f + energy * 0.30f);

            for (int i = 0; i < ptsCount; ++i) {
                float u = (float)i / (float)ptsCount;
                float theta = 6.283185f * u + g_visRotY * (0.35f * dir);
                float h1 = std::sin(6.283185f * (float)(3 + layer) * u + phaseOff);
                float h2 = 0.55f * std::cos(6.283185f * (float)(5 + layer * 2) * u - phaseOff * 0.8f);
                REAL r = std::max(4.0f, baseR * (0.94f - (REAL)layer * 0.06f) + (h1 + h2) * amp * 0.5f);
                ringPts.push_back(PointF(cx + std::cos(theta) * r, cy + std::sin(theta) * r));
            }
            Color lc = GetVisualizerBarColor(layer, 3, t, alpha);
            SolidBrush fillB(Color((BYTE)std::clamp((int)(alpha * 0.16f), 10, 65), lc.GetR(), lc.GetG(), lc.GetB()));
            Pen strokeP(lc, isBg ? 2.2f : 1.8f);
            g.FillClosedCurve(&fillB, ringPts.data(), (INT)ringPts.size());
            g.DrawClosedCurve(&strokeP, ringPts.data(), (INT)ringPts.size());
        }
        return;
    }

    if (g_cfg.visStyle == 5) {
        REAL cx = rect.X + rect.Width * 0.5f, cy = rect.Y + rect.Height * 0.5f;
        REAL baseR = std::min(innerW, innerH) * 0.28f;
        REAL maxBar = std::min(innerW, innerH) * 0.20f;
        Pen ringP(GetVisualizerBarColor(0, count, t, (BYTE)(alpha / 2)), 1.5f);
        g.DrawEllipse(&ringP, cx - baseR, cy - baseR, baseR * 2.0f, baseR * 2.0f);
        for (int i = 0; i < count; ++i) {
            int srcIdx = (i * (VIS_MAX_BARS - 1)) / std::max(1, count - 1);
            float v = std::max(0.08f, g_visBars[srcIdx]);
            float ang = ((float)i / (float)count) * 6.283185f - 1.570796f;
            REAL r1 = baseR + 2.0f, r2 = baseR + 2.0f + maxBar * v;
            Pen bp(GetVisualizerBarColor(i, count, t, alpha), isBg ? 2.5f : std::max(1.8f, baseR * 0.14f));
            bp.SetStartCap(g_cfg.visRounded ? LineCapRound : LineCapFlat);
            bp.SetEndCap(g_cfg.visRounded ? LineCapRound : LineCapFlat);
            g.DrawLine(&bp, cx + std::cos(ang) * r1, cy + std::sin(ang) * r1, cx + std::cos(ang) * r2, cy + std::sin(ang) * r2);
        }
        return;
    }

    if (g_cfg.visStyle == 4) {
        std::vector<PointF> topPts, botPts;
        topPts.reserve((size_t)count); botPts.reserve((size_t)count);
        REAL stepX = innerW / (REAL)std::max(1, count - 1);
        REAL midY = y0 + innerH * 0.5f;
        for (int i = 0; i < count; ++i) {
            int srcIdx = (i * (VIS_MAX_BARS - 1)) / std::max(1, count - 1);
            float v = std::max(0.05f, g_visBars[srcIdx]);
            REAL px = x0 + (REAL)i * stepX;
            REAL amp = v * (innerH * 0.45f);
            topPts.push_back(PointF(px, midY - amp));
            botPts.push_back(PointF(px, midY + amp));
        }
        if (topPts.size() >= 2) {
            Color c1 = GetVisualizerBarColor(0, count, t, alpha);
            Color c2 = GetVisualizerBarColor(count - 1, count, t, alpha);
            Pen p1(c1, isBg ? 2.2f : 1.8f), p2(c2, isBg ? 2.2f : 1.8f);
            g.DrawCurve(&p1, topPts.data(), (INT)topPts.size(), 0.45f);
            g.DrawCurve(&p2, botPts.data(), (INT)botPts.size(), 0.45f);
        }
        return;
    }

    if (g_cfg.visStyle == 2) {
        std::vector<PointF> pts;
        pts.reserve((size_t)count);
        REAL stepX = innerW / (REAL)std::max(1, count - 1);
        REAL midY = y0 + innerH * 0.5f;
        for (int i = 0; i < count; ++i) {
            int srcIdx = (i * (VIS_MAX_BARS - 1)) / std::max(1, count - 1);
            float v = g_visBars[srcIdx];
            float dir = (i % 2 == 0) ? -1.0f : 1.0f;
            REAL py = midY + dir * v * (innerH * 0.46f);
            pts.push_back(PointF(x0 + (REAL)i * stepX, py));
        }
        if (pts.size() >= 2) {
            Color lc = GetVisualizerBarColor(count / 2, count, t, alpha);
            Pen wp(lc, isBg ? 2.2f : 1.8f);
            g.DrawCurve(&wp, pts.data(), (INT)pts.size(), 0.45f);
            GraphicsPath area;
            area.AddCurve(pts.data(), (INT)pts.size(), 0.45f);
            area.AddLine(pts.back().X, y0 + innerH, pts.front().X, y0 + innerH);
            area.CloseFigure();
            SolidBrush fb(Color((BYTE)(alpha / 4), lc.GetR(), lc.GetG(), lc.GetB()));
            g.FillPath(&fb, &area);
        }
        return;
    }

    REAL gap = isBg ? 4.0f : 2.0f;
    REAL barW = std::max(2.0f, (innerW - gap * (REAL)(count - 1)) / (REAL)count);
    REAL rad = g_cfg.visRounded ? std::min(barW * 0.5f, 3.0f) : 0.0f;

    for (int i = 0; i < count; ++i) {
        int srcIdx = (i * (VIS_MAX_BARS - 1)) / std::max(1, count - 1);
        float v = std::max(0.06f, g_visBars[srcIdx]);
        float pk = g_visPeaks[srcIdx];
        REAL bx = x0 + (REAL)i * (barW + gap);
        Color col = GetVisualizerBarColor(i, count, t, alpha);
        SolidBrush br(col);

        if (g_cfg.visStyle == 1) {
            REAL bh = std::max(2.0f, innerH * v);
            REAL by = y0 + (innerH - bh) * 0.5f;
            DrawRoundedRect(g, &br, nullptr, RectF(bx, by, barW, bh), rad);
            if (g_cfg.visShowPeaks && pk > 0.08f) {
                REAL pOff = (innerH * 0.5f) * pk;
                SolidBrush pkb(Color(alpha, 245, 248, 255));
                g.FillRectangle(&pkb, bx, y0 + innerH * 0.5f - pOff, barW, 1.5f);
                g.FillRectangle(&pkb, bx, y0 + innerH * 0.5f + pOff - 1.5f, barW, 1.5f);
            }
        } else if (g_cfg.visStyle == 3) {
            int segs = std::max(3, (int)(innerH / 4.0f));
            int activeSegs = std::max(1, (int)(v * (float)segs + 0.5f));
            REAL segGap = 1.5f;
            REAL segH = std::max(1.5f, (innerH - segGap * (REAL)(segs - 1)) / (REAL)segs);
            for (int s = 0; s < activeSegs; ++s) {
                REAL sy = y0 + innerH - (REAL)(s + 1) * segH - (REAL)s * segGap;
                DrawRoundedRect(g, &br, nullptr, RectF(bx, sy, barW, segH), rad * 0.5f);
            }
            if (g_cfg.visShowPeaks && pk > 0.08f) {
                int pSeg = std::clamp((int)(pk * (float)segs), 0, segs - 1);
                REAL py = y0 + innerH - (REAL)(pSeg + 1) * segH - (REAL)pSeg * segGap;
                SolidBrush pkb(Color(alpha, 245, 248, 255));
                g.FillRectangle(&pkb, bx, py, barW, std::min(2.0f, segH));
            }
        } else {
            REAL bh = std::max(2.0f, innerH * v);
            REAL by = y0 + innerH - bh;
            DrawRoundedRect(g, &br, nullptr, RectF(bx, by, barW, bh), rad);
            if (g_cfg.visShowPeaks && pk > 0.08f) {
                REAL py = std::max(y0, y0 + innerH - innerH * pk - 2.0f);
                SolidBrush pkb(Color(alpha, 245, 248, 255));
                g.FillRectangle(&pkb, bx, py, barW, 1.8f);
            }
        }
    }
}

void RenderPanel(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int width, int height) {
        ThemeColors t = GetActiveTheme();
        SolidBrush bgBrush(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB()));
        Color borderCol = (g_cfg.borderStyle == BORDER_ACCENT) ? t.accent : t.border;
        Pen topPen(borderCol, 1.0f);
        Pen* activeBorder = (g_cfg.borderStyle == BORDER_NONE) ? nullptr : &topPen;
        REAL rad = (REAL)g_cfg.cornerRadius;

        if (g_cfg.panelStyle == PSTYLE_FLOATING) {
            DrawRoundedRect(g, &bgBrush, activeBorder, RectF(0, 0, (REAL)width - 1, (REAL)height - 1), rad);
            if (g_cfg.enableVisualizer && g_cfg.visPosition == 1) DrawVisualizer(g, RectF(6, 2, (REAL)width - 12, (REAL)height - 4), t, true);
        } else if (g_cfg.panelStyle == PSTYLE_CLASSIC) {
            g.FillRectangle(&bgBrush, 0, 0, width, height);
            if (g_cfg.enableVisualizer && g_cfg.visPosition == 1) DrawVisualizer(g, RectF(6, 2, (REAL)width - 12, (REAL)height - 4), t, true);
            if (activeBorder) {
                REAL ly = g_cfg.panelTop ? (REAL)(height - 1) : 0.0f;
                g.DrawLine(activeBorder, 0.0f, ly, (REAL)width, ly);
            }
        }

        FontFamily ff(g_cfg.monoFont ? L"Consolas" : L"Segoe UI");
        Font font(&ff, 11.5f, FontStyleRegular, UnitPixel), boldFont(&ff, 11.5f, FontStyleBold, UnitPixel), monoFont(&ff, 11.0f, FontStyleRegular, UnitPixel);
        Color effPill = g_cfg.flatButtons ? Color(0, 0, 0, 0) : t.pill;
        SolidBrush textBrush(t.text), iconBrush(GetIconColor(t)), modTextBrush(g_cfg.colorizeAllText ? GetIconColor(t) : t.text), pillBrush(effPill), hoverBrush(Color(std::min(255, (int)t.pill.GetA() + 45), 255, 255, 255));
        Pen pillPen(t.border, 1.0f);
        Pen* pPillPen = (g_cfg.borderStyle == BORDER_NONE || g_cfg.flatButtons) ? nullptr : &pillPen;

        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);

        int padY = 4; REAL btnH = (REAL)(height - padY * 2);
        REAL rBtn = GetEffectiveBtnRadius(btnH);

        SYSTEMTIME st; GetLocalTime(&st);
        wchar_t timeBuf[48];
        if (g_cfg.showSeconds && g_cfg.showDate) swprintf_s(timeBuf, L"%02d:%02d:%02d  %02d.%02d", st.wHour, st.wMinute, st.wSecond, st.wDay, st.wMonth);
        else if (g_cfg.showSeconds) swprintf_s(timeBuf, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        else if (g_cfg.showDate) swprintf_s(timeBuf, L"%02d:%02d  %02d.%02d", st.wHour, st.wMinute, st.wDay, st.wMonth);
        else swprintf_s(timeBuf, L"%02d:%02d", st.wHour, st.wMinute);

        REAL clockW = g_cfg.showSeconds ? (g_cfg.showDate ? 104.0f : 68.0f) : (g_cfg.showDate ? 86.0f : 52.0f);
        bool anyMonPart = g_cfg.showMonCpu || g_cfg.showMonRam || g_cfg.showMonNet;
        bool showMonBlock = g_cfg.enableMonitoring && anyMonPart;
        std::wstring sMonCpu, sMonRam, sMonNet, monText;
        if (g_cfg.showMonCpu) {
            if (g_cfg.monPanelStyle == 2) sMonCpu = L"\u26A1" + std::to_wstring(g_cpuPercent) + L"%";
            else if (g_cfg.monPanelStyle == 1 || g_cfg.monPanelStyle == 3) sMonCpu = std::to_wstring(g_cpuPercent) + L"%";
            else sMonCpu = L"CPU " + std::to_wstring(g_cpuPercent) + L"%";
        }
        if (g_cfg.showMonRam && g_cfg.monPanelStyle != 4) {
            if (g_cfg.monPanelStyle == 2) sMonRam = L"\u25A4" + std::to_wstring(g_ramPercent) + L"%";
            else if (g_cfg.monPanelStyle == 1 || g_cfg.monPanelStyle == 3) sMonRam = std::to_wstring(g_ramPercent) + L"%";
            else sMonRam = L"RAM " + std::to_wstring(g_ramPercent) + L"%";
        }
        if (g_cfg.showMonNet && (g_cfg.monPanelStyle == 0 || g_cfg.monPanelStyle == 1)) {
            sMonNet = L"\u2193" + FormatNetSpeed(g_netDownKB);
        }
        int monParts = (!sMonCpu.empty() ? 1 : 0) + (!sMonRam.empty() ? 1 : 0) + (!sMonNet.empty() ? 1 : 0);
        if (!sMonCpu.empty()) monText += sMonCpu;
        if (!sMonRam.empty()) monText += (monText.empty() ? L"" : L"  ") + sMonRam;
        if (!sMonNet.empty()) monText += (monText.empty() ? L"" : L"  ") + sMonNet;
        if (monParts == 0) showMonBlock = false;
        REAL monW = showMonBlock ? std::max(48.0f, (REAL)(monText.length() * 6.8f + 16.0f)) : 0.0f;

        REAL rightTotalW = clockW + 6.0f;
        if (g_cfg.showPeekDesktop) rightTotalW += 12.0f;
        if (g_cfg.showNotifications) rightTotalW += 33.0f;
        if (g_cfg.showQuickSettings) rightTotalW += (g_cfg.volIconStyle == VOL_PERCENT ? 46.0f : 33.0f);
        if (g_cfg.showLang) rightTotalW += 35.0f;
        int pinTrayCnt = 0;
        for (const auto& ta : g_trayApps) if (IsTrayAppPinned(ta.name)) pinTrayCnt++;
        if (g_cfg.showTray) rightTotalW += 31.0f + (REAL)pinTrayCnt * 24.0f;
        if (showMonBlock) rightTotalW += monW + 6.0f;
        REAL visModW = (g_cfg.enableVisualizer && (g_cfg.visPosition == 0 || g_cfg.visPosition == 2)) ? (REAL)g_cfg.visWidth : 0.0f;
        if (g_cfg.enableVisualizer && g_cfg.visPosition == 0) rightTotalW += visModW + 6.0f;

        for (auto& w : g_windowItems) if (w.ownsIcon && w.hIcon) DestroyIcon(w.hIcon);
        g_windowItems.clear();
        EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&g_windowItems));

        REAL pinW = btnH + 4.0f;
        REAL totalPinW = (g_cfg.showPinnedOnPanel && !g_pinnedApps.empty()) ? ((REAL)g_pinnedApps.size() * (pinW + 4.0f) + 8.0f) : 0.0f;
        REAL baseW = (g_cfg.panelStyle == PSTYLE_DOCK || g_cfg.windowMode == WIN_ICONS) ? (btnH + 8.0f) :
                     (g_cfg.windowMode == WIN_SHORT ? 95.0f : (g_cfg.windowMode == WIN_FULL ? 230.0f : 150.0f));

        REAL leftBlockW = 36.0f + 32.0f + totalPinW + (g_cfg.enableVisualizer && g_cfg.visPosition == 2 ? (visModW + 6.0f) : 0.0f) + (REAL)g_windowItems.size() * (baseW + 5.0f);

        auto drawRightModules = [&](REAL& rightX) {
            if (g_cfg.showPeekDesktop) {
                REAL pw = 8.0f; rightX -= pw;
                RectF pr(rightX, (REAL)padY + 2.0f, pw, btnH - 4.0f);
                g_peekBtnRect = {(LONG)rightX, padY, (LONG)(rightX + pw), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(pr) ? &hoverBrush : &pillBrush, pPillPen, pr, 3.0f);
                rightX -= 4.0f;
            } else g_peekBtnRect = {0};

            if (g_cfg.showNotifications) {
                REAL nw = 28.0f; rightX -= nw;
                RectF nr(rightX, (REAL)padY, nw, btnH); g_notifBtnRect = {(LONG)rightX, padY, (LONG)(rightX + nw), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(nr) ? &hoverBrush : &pillBrush, pPillPen, nr, rBtn);
                DrawNotifEmblem(g, nr, GetElemColor(8, t), g_cfg.notifIconStyle, g_cfg.doNotDisturb);
                rightX -= 5.0f;
            } else g_notifBtnRect = {0};

            rightX -= clockW;
            RectF cr(rightX, (REAL)padY, clockW, btnH); g_clockBtnRect = {(LONG)rightX, padY, (LONG)(rightX + clockW), padY + (int)btnH};
            DrawRoundedRect(g, IsHoverRect(cr) ? &hoverBrush : &pillBrush, pPillPen, cr, rBtn);
            SolidBrush clkB(GetElemColor(7, t)); g.DrawString(timeBuf, -1, &boldFont, cr, &sfC, &clkB); rightX -= 5.0f;

            if (g_cfg.showQuickSettings) {
                REAL qw = (g_cfg.volIconStyle == VOL_PERCENT) ? 41.0f : 28.0f; rightX -= qw;
                RectF qr(rightX, (REAL)padY, qw, btnH); g_quickBtnRect = {(LONG)rightX, padY, (LONG)(rightX + qw), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(qr) ? &hoverBrush : &pillBrush, pPillPen, qr, rBtn);
                DrawVolEmblem(g, qr, GetElemColor(6, t), g_cfg.volIconStyle, GetMasterMute(), (int)(GetMasterVolume() * 100.0f + 0.5f));
                rightX -= 5.0f;
            } else g_quickBtnRect = {0};

            if (g_cfg.showLang) {
                REAL lw = 30.0f; rightX -= lw;
                RectF lr(rightX, (REAL)padY, lw, btnH); g_langBtnRect = {(LONG)rightX, padY, (LONG)(rightX + lw), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(lr) ? &hoverBrush : &pillBrush, pPillPen, lr, rBtn);
                SolidBrush lngB(GetElemColor(5, t)); g.DrawString(GetCurrentKeyboardLang().c_str(), -1, &boldFont, lr, &sfC, &lngB); rightX -= 5.0f;
            } else g_langBtnRect = {0};

            if (g_cfg.showTray) {
                for (auto& ta : g_trayApps) {
                    if (!IsTrayAppPinned(ta.name)) { ta.hitRect = {0}; continue; }
                    REAL pw = 22.0f; rightX -= pw;
                    RectF pr(rightX, (REAL)padY, pw, btnH);
                    ta.hitRect = {(LONG)rightX, padY, (LONG)(rightX + pw), padY + (int)btnH};
                    if (IsHoverRect(pr)) DrawRoundedRect(g, &hoverBrush, nullptr, pr, rBtn);
                    DrawCleanIcon(g, ta.hIcon, rightX + 3.0f, (REAL)padY + (btnH - 16.0f) / 2.0f, 16.0f);
                    rightX -= 2.0f;
                }
                REAL tw = 26.0f; rightX -= tw;
                RectF tr(rightX, (REAL)padY, tw, btnH); g_trayBtnRect = {(LONG)rightX, padY, (LONG)(rightX + tw), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(tr) ? &hoverBrush : &pillBrush, pPillPen, tr, rBtn);
                DrawTrayEmblem(g, tr, GetElemColor(4, t), g_cfg.trayIconStyle, g_cfg.panelTop); rightX -= 5.0f;
            } else { g_trayBtnRect = {0}; for (auto& ta : g_trayApps) ta.hitRect = {0}; }

            if (showMonBlock) {
                rightX -= monW;
                RectF mr(rightX, (REAL)padY, monW, btnH); g_monBtnRect = {(LONG)rightX, padY, (LONG)(rightX + monW), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(mr) ? &hoverBrush : &pillBrush, pPillPen, mr, rBtn);
                SolidBrush cpuB(GetElemColor(1, t)), ramB(GetElemColor(2, t)), netB(GetElemColor(3, t));
                REAL slotW = mr.Width / (REAL)std::max(1, monParts);
                REAL sx = mr.X;
                if (!sMonCpu.empty()) { g.DrawString(sMonCpu.c_str(), -1, &monoFont, RectF(sx, mr.Y, slotW, mr.Height), &sfC, &cpuB); sx += slotW; }
                if (!sMonRam.empty()) { g.DrawString(sMonRam.c_str(), -1, &monoFont, RectF(sx, mr.Y, slotW, mr.Height), &sfC, &ramB); sx += slotW; }
                if (!sMonNet.empty()) { g.DrawString(sMonNet.c_str(), -1, &monoFont, RectF(sx, mr.Y, slotW, mr.Height), &sfC, &netB); }
                rightX -= 6.0f;
            } else g_monBtnRect = {0};

            if (g_cfg.enableVisualizer && g_cfg.visPosition == 0) {
                rightX -= visModW;
                RectF vr(rightX, (REAL)padY, visModW, btnH);
                g_visBtnRect = {(LONG)rightX, padY, (LONG)(rightX + visModW), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(vr) ? &hoverBrush : &pillBrush, pPillPen, vr, rBtn);
                DrawVisualizer(g, vr, t, false);
                rightX -= 6.0f;
            } else if (!g_cfg.enableVisualizer || g_cfg.visPosition != 2) {
                g_visBtnRect = {0};
            }
        };

        if (g_cfg.panelStyle == PSTYLE_DOCK) {
            REAL dockW = std::min((REAL)width - 24.0f, leftBlockW + rightTotalW + 22.0f);
            REAL dockX = ((REAL)width - dockW) / 2.0f;
            DrawRoundedRect(g, &bgBrush, activeBorder, RectF(dockX, 0, dockW, (REAL)height - 1), std::max(rad, 12.0f));
            if (g_cfg.enableVisualizer && g_cfg.visPosition == 1) DrawVisualizer(g, RectF(dockX + 8.0f, 2.0f, dockW - 16.0f, (REAL)height - 4.0f), t, true);
            REAL rx = dockX + dockW - 8.0f;
            drawRightModules(rx);
            REAL curX = dockX + 8.0f;
            REAL avail = rx - curX - 68.0f - totalPinW;
            if (!g_windowItems.empty() && avail < (REAL)g_windowItems.size() * (baseW + 5.0f)) baseW = std::max(btnH + 4.0f, (avail / (REAL)g_windowItems.size()) - 5.0f);

            RectF sr(curX, (REAL)padY, 32.0f, btnH); g_startBtnRect = {(LONG)curX, padY, (LONG)(curX + 32), padY + (int)btnH};
            SolidBrush sb(Color(g_startHover ? 110 : 75, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()));
            if (g_cfg.startIconStyle != ICON_CUSTOM) DrawRoundedRect(g, &sb, pPillPen, sr, rBtn);
            DrawStartEmblem(g, sr, GetElemColor(0, t)); curX += 36.0f;

            if (g_cfg.showSettingsBtn) {
                RectF cr(curX, (REAL)padY, 26.0f, btnH); g_settingsBtnRect = {(LONG)curX, padY, (LONG)(curX + 26), padY + (int)btnH};
                DrawRoundedRect(g, IsHoverRect(cr) ? &hoverBrush : &pillBrush, pPillPen, cr, rBtn); g.DrawString(L"\u2699", -1, &font, cr, &sfC, &textBrush); curX += 32.0f;
            } else g_settingsBtnRect = {0};

            if (g_cfg.showPinnedOnPanel) {
                for (auto& app : g_pinnedApps) {
                    if (curX + pinW > rx) break;
                    RectF pr(curX, (REAL)padY, pinW, btnH); app.hitRect = {(LONG)curX, padY, (LONG)(curX + pinW), padY + (int)btnH};
                    DrawRoundedRect(g, IsHoverRect(pr) ? &hoverBrush : &pillBrush, nullptr, pr, rBtn); DrawCleanIcon(g, app.hIcon, curX + (pinW - 16.0f) / 2.0f, (REAL)padY + (btnH - 16.0f) / 2.0f, 16.0f);
                    curX += pinW + 4.0f;
                }
                if (!g_pinnedApps.empty()) { Pen sp(t.border, 1.0f); g.DrawLine(&sp, curX + 2.0f, (REAL)padY + 4.0f, curX + 2.0f, (REAL)padY + btnH - 4.0f); curX += 8.0f; }
            }
            for (auto& item : g_windowItems) {
                if (curX + baseW > rx) break;
                RectF ir(curX, (REAL)padY, baseW, btnH); item.hitRect = {(LONG)curX, padY, (LONG)(curX + baseW), padY + (int)btnH};
                Color ic = item.isActive ? (g_cfg.activeStyle == ACT_PILL ? t.accent : (g_cfg.activeStyle == ACT_OUTLINE ? Color(35, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()) : t.activePill)) : (IsHoverRect(ir) ? Color(65, 255, 255, 255) : effPill);
                SolidBrush ib(ic); Pen actPen(t.accent, 2.0f);
                Pen* irPen = (item.isActive && g_cfg.activeStyle == ACT_OUTLINE) ? &actPen : pPillPen;
                DrawRoundedRect(g, &ib, irPen, ir, rBtn);
                if (item.isActive && g_cfg.activeStyle == ACT_UNDERLINE) { SolidBrush ab(t.accent); g.FillRectangle(&ab, curX + 6.0f, (REAL)padY + btnH - 2.5f, baseW - 12.0f, 2.5f); }
                DrawCleanIcon(g, item.hIcon, curX + (baseW - 16.0f) / 2.0f, (REAL)padY + (btnH - 16.0f) / 2.0f, 16.0f);
                curX += baseW + 5.0f;
            }
            return;
        }

        REAL rightX = (REAL)width - 8.0f;
        if (g_cfg.panelStyle == PSTYLE_ISLANDS) {
            REAL rIslandW = rightTotalW + 10.0f;
            DrawRoundedRect(g, &bgBrush, activeBorder, RectF(rightX - rIslandW + 4.0f, 0, rIslandW, (REAL)height - 1), std::max(rad, 10.0f));
        }

        drawRightModules(rightX);

        REAL maxRight = rightX - 6.0f;
        REAL startExtraW = (g_cfg.alignMode == ALIGN_CENTER_ALL) ? 38.0f : 0.0f;
        REAL availForWin = maxRight - 76.0f - startExtraW - totalPinW;
        REAL itemW = baseW;
        if (!g_windowItems.empty() && g_cfg.windowMode != WIN_ICONS) {
            REAL needed = (REAL)g_windowItems.size() * (itemW + 5.0f);
            if (needed > availForWin && availForWin > 80.0f) itemW = std::max(60.0f, (availForWin / (REAL)g_windowItems.size()) - 5.0f);
        }

        if (g_cfg.panelStyle == PSTYLE_ISLANDS) {
            REAL lIslandW = 74.0f + totalPinW + std::min(availForWin, (REAL)g_windowItems.size() * (itemW + 5.0f)) + 8.0f;
            if (g_cfg.alignMode == ALIGN_LEFT) DrawRoundedRect(g, &bgBrush, activeBorder, RectF(4.0f, 0, lIslandW, (REAL)height - 1), std::max(rad, 10.0f));
            else {
                DrawRoundedRect(g, &bgBrush, activeBorder, RectF(4.0f, 0, (g_cfg.alignMode == ALIGN_CENTER_ALL ? 38.0f : 72.0f), (REAL)height - 1), std::max(rad, 10.0f));
                REAL cW = startExtraW + totalPinW + std::min(availForWin, (REAL)g_windowItems.size() * (itemW + 5.0f)) + 12.0f;
                REAL cX = ((REAL)width - cW) / 2.0f;
                if (cX > 82.0f && cX + cW < maxRight) DrawRoundedRect(g, &bgBrush, activeBorder, RectF(cX, 0, cW, (REAL)height - 1), std::max(rad, 10.0f));
            }
        }

        REAL curX = 8.0f;
        if (g_cfg.alignMode != ALIGN_CENTER_ALL) {
            RectF startRect(curX, (REAL)padY, 32.0f, btnH); g_startBtnRect = {(LONG)curX, padY, (LONG)(curX + 32), padY + (int)btnH};
            if (g_cfg.startIconStyle != ICON_CUSTOM) {
                SolidBrush startBg(Color(g_startHover ? 110 : 75, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()));
                DrawRoundedRect(g, &startBg, pPillPen, startRect, rBtn);
            } else if (g_startHover) DrawRoundedRect(g, &hoverBrush, nullptr, startRect, rBtn);
            DrawStartEmblem(g, startRect, GetElemColor(0, t));
            curX += 36.0f;
        }

        if (g_cfg.showSettingsBtn) {
            RectF cfgRect(curX, (REAL)padY, 26.0f, btnH); g_settingsBtnRect = {(LONG)curX, padY, (LONG)(curX + 26), padY + (int)btnH};
            DrawRoundedRect(g, IsHoverRect(cfgRect) ? &hoverBrush : &pillBrush, pPillPen, cfgRect, rBtn);
            g.DrawString(L"\u2699", -1, &font, cfgRect, &sfC, &textBrush);
            curX += 32.0f;
        } else g_settingsBtnRect = {0};

        if (g_cfg.alignMode != ALIGN_LEFT) {
            REAL totalCenterW = startExtraW + totalPinW + (REAL)g_windowItems.size() * (itemW + 5.0f);
            REAL idealStart = ((REAL)width - totalCenterW) / 2.0f;
            if (idealStart > curX && idealStart + totalCenterW < maxRight) curX = idealStart;
        }

        if (g_cfg.alignMode == ALIGN_CENTER_ALL) {
            RectF startRect(curX, (REAL)padY, 32.0f, btnH); g_startBtnRect = {(LONG)curX, padY, (LONG)(curX + 32), padY + (int)btnH};
            if (g_cfg.startIconStyle != ICON_CUSTOM) {
                SolidBrush startBg(Color(g_startHover ? 110 : 75, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()));
                DrawRoundedRect(g, &startBg, pPillPen, startRect, rBtn);
            } else if (g_startHover) DrawRoundedRect(g, &hoverBrush, nullptr, startRect, rBtn);
            DrawStartEmblem(g, startRect, GetElemColor(0, t));
            curX += 38.0f;
        }

        std::vector<bool> winHandled(g_windowItems.size(), false);
        if (g_cfg.showPinnedOnPanel) {
            for (auto& app : g_pinnedApps) {
                if (curX + pinW > maxRight) break;
                std::vector<int> wIdxs = g_cfg.combinePinnedAndOpen ? FindAllWindowsForPinned(app) : std::vector<int>{};
                bool hasOpen = !wIdxs.empty();
                bool isAct = false;
                for (int wi : wIdxs) { winHandled[wi] = true; if (g_windowItems[wi].isActive) isAct = true; }
                RectF pr(curX, (REAL)padY, pinW, btnH); app.hitRect = {(LONG)curX, padY, (LONG)(curX + pinW), padY + (int)btnH};
                Color pc = isAct ? t.activePill : (IsHoverRect(pr) ? Color(65, 255, 255, 255) : effPill);
                SolidBrush pb(pc); DrawRoundedRect(g, &pb, nullptr, pr, rBtn);
                DrawCleanIcon(g, app.hIcon, curX + (pinW - 16.0f) / 2.0f, (REAL)padY + (btnH - 16.0f) / 2.0f, 16.0f);
                if (g_cfg.showWinIndicators && hasOpen) {
                    bool topBar = g_cfg.indTop || g_cfg.panelTop;
                    REAL iy = topBar ? (REAL)padY : ((REAL)padY + btnH - 2.5f);
                    REAL iw = isAct ? (pinW - 10.0f) : 6.0f;
                    Color ic9 = GetElemColor(9, t, true);
                    SolidBrush indB(isAct ? ic9 : Color(145, ic9.GetR(), ic9.GetG(), ic9.GetB()));
                    g.FillRectangle(&indB, curX + (pinW - iw) / 2.0f, iy, iw, 2.5f);
                }
                curX += pinW + 4.0f;
            }
            if (!g_pinnedApps.empty() && !g_cfg.combinePinnedAndOpen) { Pen sepPen(t.border, 1.0f); g.DrawLine(&sepPen, curX + 2.0f, (REAL)padY + 4.0f, curX + 2.0f, (REAL)padY + btnH - 4.0f); curX += 8.0f; }
        } else for (auto& app : g_pinnedApps) app.hitRect = {0};

        if (g_cfg.enableVisualizer && g_cfg.visPosition == 2 && curX + visModW < maxRight) {
            RectF vr(curX, (REAL)padY, visModW, btnH);
            g_visBtnRect = {(LONG)curX, padY, (LONG)(curX + visModW), padY + (int)btnH};
            DrawRoundedRect(g, IsHoverRect(vr) ? &hoverBrush : &pillBrush, pPillPen, vr, rBtn);
            DrawVisualizer(g, vr, t, false);
            curX += visModW + 6.0f;
        }
        for (size_t wi = 0; wi < g_windowItems.size(); ++wi) {
            auto& item = g_windowItems[wi];
            if (winHandled[wi]) { item.hitRect = {0}; continue; }
            if (g_cfg.combinePinnedAndOpen && !item.exePath.empty()) {
                std::wstring eb = ToLowerStr(GetFileNameFromPath(item.exePath));
                for (size_t wj = wi + 1; wj < g_windowItems.size(); ++wj) {
                    if (!winHandled[wj] && ToLowerStr(GetFileNameFromPath(g_windowItems[wj].exePath)) == eb) {
                        winHandled[wj] = true;
                        if (g_windowItems[wj].isActive) item.isActive = true;
                    }
                }
            }
            if (curX + itemW > maxRight) break;
            RectF ir(curX, (REAL)padY, itemW, btnH); item.hitRect = {(LONG)curX, padY, (LONG)(curX + itemW), padY + (int)btnH};
            Color ic = item.isActive ? (g_cfg.activeStyle == ACT_PILL ? t.accent : (g_cfg.activeStyle == ACT_OUTLINE ? Color(35, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()) : t.activePill)) : (IsHoverRect(ir) ? Color(65, 255, 255, 255) : effPill);
            SolidBrush ib(ic);
            Pen actPen(t.accent, 2.0f);
            Pen* irPen = (item.isActive && g_cfg.activeStyle == ACT_OUTLINE) ? &actPen : pPillPen;
            DrawRoundedRect(g, &ib, irPen, ir, rBtn);
            if (g_cfg.showWinIndicators) {
                bool topBar = g_cfg.indTop || g_cfg.panelTop;
                REAL iy = topBar ? (REAL)padY : ((REAL)padY + btnH - 2.5f);
                if (item.isActive && g_cfg.activeStyle == ACT_UNDERLINE) {
                    SolidBrush ab(GetElemColor(9, t, true)); g.FillRectangle(&ab, curX + 6.0f, iy, itemW - 12.0f, 2.5f);
                } else if (!item.isActive) {
                    Color ic9 = GetElemColor(9, t, true); SolidBrush ib2(Color(145, ic9.GetR(), ic9.GetG(), ic9.GetB())); g.FillRectangle(&ib2, curX + (itemW - 6.0f) / 2.0f, iy, 6.0f, 2.0f);
                }
            }
            bool brightPill = (item.isActive && g_cfg.activeStyle == ACT_PILL && (t.accent.GetR() + t.accent.GetG() + t.accent.GetB()) > 420);
            SolidBrush wTxt(brightPill ? Color(255, 18, 20, 26) : ((item.isActive && g_cfg.activeStyle == ACT_PILL) ? Color(255, 255, 255, 255) : t.text));
            REAL iconSz = 16.0f, iconY = (REAL)padY + (btnH - iconSz) / 2.0f;
            if (g_cfg.windowMode == WIN_ICONS) DrawCleanIcon(g, item.hIcon, curX + (itemW - iconSz) / 2.0f, iconY, iconSz);
            else {
                REAL textOff = item.hIcon ? 26.0f : 8.0f;
                if (item.hIcon) DrawCleanIcon(g, item.hIcon, curX + 6.0f, iconY, iconSz);
                g.DrawString(item.title.c_str(), -1, item.isActive ? &boldFont : &font, RectF(curX + textOff, (REAL)padY, itemW - textOff - 6.0f, btnH), &sfL, &wTxt);
            }
            curX += itemW + 5.0f;
        }
    });
}

void RenderStartMenu(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_startZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f), accP(t.accent, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 10.0f);

        FontFamily ff(L"Segoe UI");
        Font titleF(&ff, 12.5f, FontStyleBold, UnitPixel), font(&ff, 11.5f, FontStyleRegular, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap); sfC.SetTrimming(StringTrimmingEllipsisCharacter);

        RectF searchR(16, 12, (REAL)w - 224.0f, 28.0f);
        DrawRoundedRect(g, &pillB, g_startSearchQuery.empty() ? &borderP : &accP, searchR, 7.0f);
        std::wstring sTxt = g_startSearchQuery.empty() ? Loc(L"Поиск (печатайте)...", L"Search (type)...", L"Пошук (друкуйте)...", L"Suchen...") : g_startSearchQuery;
        g.DrawString(sTxt.c_str(), -1, &font, RectF(26, 12, searchR.Width - 16, 28), &sfL, g_startSearchQuery.empty() ? &mutedB : &textB);

        RectF phoneBtn((REAL)w - 200.0f, 12.0f, 96.0f, 28.0f);
        DrawRoundedRect(g, &pillB, &borderP, phoneBtn, 7.0f); g.DrawString(L"Телефон", -1, &smallF, phoneBtn, &sfC, &textB);
        g_startZones.push_back({{(LONG)phoneBtn.X, 12, (LONG)(phoneBtn.X + 96), 40}, 905});

        RectF winBtn((REAL)w - 98.0f, 12.0f, 82.0f, 28.0f);
        DrawRoundedRect(g, &pillB, &borderP, winBtn, 7.0f); g.DrawString(L"Win Пуск", -1, &smallF, winBtn, &sfC, &mutedB);
        g_startZones.push_back({{(LONG)winBtn.X, 12, (LONG)(winBtn.X + 82), 40}, 900});

        g.DrawString(Loc(L"Закреплено", L"Pinned", L"Закріплено", L"Angeheftet"), -1, &titleF, RectF(16, 48, 200, 22), &sfL, &textB);
        REAL startY = 74.0f; int shownPin = 0; std::wstring q = ToLowerStr(g_startSearchQuery);
        for (size_t i = 0; i < g_pinnedApps.size() && shownPin < 12; ++i) {
            if (!q.empty() && ToLowerStr(g_pinnedApps[i].name).find(q) == std::wstring::npos) continue;
            int col = shownPin % 3, row = shownPin / 3;
            REAL cw = 82.0f, ch = 56.0f, x = 16.0f + (REAL)col * (cw + 8.0f), y = startY + (REAL)row * (ch + 8.0f);
            DrawRoundedRect(g, &pillB, &borderP, RectF(x, y, cw, ch), 7.0f);
            DrawCleanIcon(g, g_pinnedApps[i].hIcon, x + (cw - 24.0f) / 2.0f, y + 10.0f, 24.0f);
            g.DrawString(g_pinnedApps[i].name.c_str(), -1, &smallF, RectF(x + 4, y + 40, cw - 8, 20), &sfC, &textB);
            g_startZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + cw), (LONG)(y + ch)}, 100 + (int)i});
            shownPin++;
        }

        g.DrawLine(&borderP, 286.0f, 48.0f, 286.0f, (REAL)h - 52.0f);
        g.DrawString(Loc(L"Все приложения", L"All Apps", L"Усі програми", L"Alle Apps"), -1, &titleF, RectF(296, 48, 175, 22), &sfL, &textB);
        for (int r = 0; r < 8; ++r) {
            int idxPos = g_allAppsScroll + r;
            if (idxPos >= (int)g_filteredAppIdx.size()) break;
            int appIdx = g_filteredAppIdx[idxPos];
            auto& app = g_allApps[appIdx];
            if (!app.iconLoaded) { app.hIcon = ExtractCleanIcon(app.path); app.iconLoaded = true; }
            REAL ry = 74.0f + (REAL)r * 31.0f;
            RectF rowR(296.0f, ry, (REAL)w - 310.0f, 25.0f);
            DrawRoundedRect(g, &pillB, nullptr, rowR, 5.0f);
            DrawCleanIcon(g, app.hIcon, 302.0f, ry + 4.5f, 16.0f);
            g.DrawString(app.name.c_str(), -1, &font, RectF(324.0f, ry, rowR.Width - 32.0f, 25.0f), &sfL, &textB);
            g_startZones.push_back({{(LONG)rowR.X, (LONG)ry, (LONG)(rowR.X + rowR.Width), (LONG)(ry + 27)}, 500 + appIdx});
        }

        REAL footY = (REAL)h - 42.0f;
        g.DrawString(g_userName.c_str(), -1, &titleF, RectF(16, footY, 96, 28), &sfL, &mutedB);
        const wchar_t* actions[] = {L"Проводник", L"Терминал", L"Настройки", L"Питание"};
        int ids[] = {901, 902, 903, 904};
        for (int i = 0; i < 4; ++i) {
            REAL bx = 118.0f + (REAL)i * 89.0f;
            RectF br(bx, footY, 84.0f, 28.0f);
            SolidBrush b(i == 3 ? Color(70, 235, 70, 90) : t.pill);
            DrawRoundedRect(g, &b, &borderP, br, 6.0f);
            g.DrawString(actions[i], -1, &smallF, br, &sfC, &textB);
            g_startZones.push_back({{(LONG)bx, (LONG)footY, (LONG)(bx + 84), (LONG)(footY + 28)}, ids[i]});
        }
    });
}

void RenderQuickSettings(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_quickZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 10.0f);

        FontFamily ff(L"Segoe UI");
        Font titleF(&ff, 12.5f, FontStyleBold, UnitPixel), font(&ff, 11.0f, FontStyleRegular, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);

        g.DrawString(Loc(L"Центр управления", L"Control Center", L"Центр керування", L"Kontrollzentrum"), -1, &titleF, RectF(14, 10, 200, 20), &sfL, &textB);

        const wchar_t* tiles[] = {L"Связь с телефоном", L"Сеть и Wi-Fi", L"Bluetooth", L"Ночной свет", L"Энергосбережение", L"Параметры Win"};
        for (int i = 0; i < 6; ++i) {
            int col = i % 2, row = i / 2;
            REAL cw = ((REAL)w - 36.0f) / 2.0f, ch = 32.0f, x = 14.0f + (REAL)col * (cw + 8.0f), y = 36.0f + (REAL)row * (ch + 6.0f);
            RectF r(x, y, cw, ch);
            SolidBrush b(i == 0 ? Color(75, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()) : t.pill);
            DrawRoundedRect(g, &b, &borderP, r, 7.0f);
            g.DrawString(tiles[i], -1, &font, r, &sfC, &textB);
            g_quickZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + cw), (LONG)(y + ch)}, 10 + i});
        }

        float vol = GetMasterVolume(); bool muted = GetMasterMute(); int pct = (int)(vol * 100.0f + 0.5f);
        REAL vy = 154.0f;
        RectF muteBtn(14, vy, 30, 28);
        DrawRoundedRect(g, &pillB, &borderP, muteBtn, 6.0f);
        DrawVolEmblem(g, muteBtn, t.text, VOL_SPEAKER, muted, pct);
        g_quickZones.push_back({{14, (LONG)vy, 44, (LONG)(vy + 28)}, 20});

        REAL sx = 52.0f, sw = (REAL)w - 104.0f, sy = vy + 11.0f;
        g_volSliderRect = {(LONG)sx, (LONG)vy, (LONG)(sx + sw), (LONG)(vy + 28)};
        DrawRoundedRect(g, &pillB, &borderP, RectF(sx, sy, sw, 6.0f), 3.0f);
        REAL fillW = std::max(6.0f, sw * vol);
        SolidBrush accB(muted ? t.muted : t.accent);
        DrawRoundedRect(g, &accB, nullptr, RectF(sx, sy, fillW, 6.0f), 3.0f);
        SolidBrush knob(Color(255, 245, 248, 255));
        g.FillEllipse(&knob, sx + fillW - 6.0f, sy - 3.5f, 13.0f, 13.0f);
        wchar_t vb[16]; swprintf_s(vb, L"%d%%", pct);
        g.DrawString(vb, -1, &font, RectF((REAL)w - 46.0f, vy, 36.0f, 28.0f), &sfC, &textB);

        g.DrawLine(&borderP, 14.0f, 190.0f, (REAL)w - 14.0f, 190.0f);
        g.DrawString(Loc(L"Микшер громкости", L"Volume Mixer", L"Мікшер гучності", L"Lautstärkemixer"), -1, &titleF, RectF(14, 196, 200, 18), &sfL, &mutedB);

        REAL my = 218.0f;
        if (g_audioSessions.empty()) {
            g.DrawString(L"Нет активных аудиопотоков", -1, &smallF, RectF(14, my, (REAL)w - 28, 26), &sfC, &mutedB);
        } else {
            for (size_t i = 0; i < g_audioSessions.size() && i < 5; ++i) {
                auto& s = g_audioSessions[i];
                REAL ry = my + (REAL)i * 34.0f;
                RectF mBtn(14, ry + 2, 24, 24);
                DrawRoundedRect(g, &pillB, &borderP, mBtn, 5.0f);
                if (s.hIcon) DrawCleanIcon(g, s.hIcon, 18.0f, ry + 6.0f, 16.0f);
                g_quickZones.push_back({{14, (LONG)(ry + 2), 38, (LONG)(ry + 26)}, 100 + (int)i});

                g.DrawString(s.name.c_str(), -1, &smallF, RectF(44, ry, 86, 28), &sfL, s.muted ? &mutedB : &textB);
                REAL asx = 132.0f, asw = (REAL)w - 180.0f, asy = ry + 11.0f;
                s.sliderRect = {(LONG)asx, (LONG)ry, (LONG)(asx + asw), (LONG)(ry + 28)};
                DrawRoundedRect(g, &pillB, &borderP, RectF(asx, asy, asw, 5.0f), 2.5f);
                REAL afw = std::max(5.0f, asw * s.volume);
                SolidBrush ab(s.muted ? t.muted : t.accent);
                DrawRoundedRect(g, &ab, nullptr, RectF(asx, asy, afw, 5.0f), 2.5f);
                g.FillEllipse(&knob, asx + afw - 5.0f, asy - 3.0f, 11.0f, 11.0f);
                wchar_t sv[16]; swprintf_s(sv, s.muted ? L"Mute" : L"%d%%", (int)(s.volume * 100.0f + 0.5f));
                g.DrawString(sv, -1, &smallF, RectF((REAL)w - 44.0f, ry, 34.0f, 28.0f), &sfC, s.muted ? &mutedB : &textB);
            }
        }
    });
}

void DrawMonitorGraph(Graphics& g, int pct, const std::deque<int>& data, RectF rect, Color lineCol, bool segmented) {
    if (segmented) {
        int segs = 26, filled = (pct * segs + 50) / 100;
        REAL gap = 3.0f, segW = (rect.Width - (REAL)(segs - 1) * gap) / (REAL)segs;
        SolidBrush onB(lineCol), offB(Color(45, lineCol.GetR(), lineCol.GetG(), lineCol.GetB()));
        for (int i = 0; i < segs; ++i) g.FillRectangle(i < filled ? &onB : &offB, rect.X + (REAL)i * (segW + gap), rect.Y + 4.0f, segW, rect.Height - 8.0f);
        return;
    }
    if (data.size() < 2) return;
    std::vector<PointF> pts; REAL stepX = rect.Width / (REAL)(data.size() - 1);
    for (size_t i = 0; i < data.size(); ++i) pts.push_back(PointF(rect.X + (REAL)i * stepX, rect.Y + rect.Height - ((REAL)data[i] / 100.0f) * (rect.Height - 4.0f) - 2.0f));
    GraphicsPath area; area.AddLines(pts.data(), (INT)pts.size());
    area.AddLine(pts.back().X, rect.Y + rect.Height, pts.front().X, rect.Y + rect.Height); area.CloseFigure();
    SolidBrush fillB(Color(45, lineCol.GetR(), lineCol.GetG(), lineCol.GetB()));
    g.FillPath(&fillB, &area);
    Pen p(lineCol, 2.0f); g.DrawLines(&p, pts.data(), (INT)pts.size());
}

void RenderMonitor(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_monZones.clear();
        ThemeColors pt = GetActiveTheme(); int mt = g_cfg.monitorTheme, ml = g_cfg.monitorLayout;
        bool isRetroCol = (mt == MON_TH_GREEN || mt == MON_TH_AMBER);
        bool segmented = (ml == MON_TERMINAL);
        Color bg = Color((BYTE)g_cfg.panelOpacity, pt.bg.GetR(), pt.bg.GetG(), pt.bg.GetB()), border = pt.border, text = pt.text, box = pt.pill;
        Color cpuC = pt.accent, ramC = Color(255, 115, 225, 135), netC = Color(255, 95, 200, 255);
        if (mt == MON_TH_GREEN) { bg = Color(244, 4, 14, 7); border = Color(180, 0, 255, 100); text = Color(255, 40, 255, 120); box = Color(28, 0, 255, 100); cpuC = Color(255, 0, 255, 100); ramC = Color(255, 0, 220, 90); netC = Color(255, 80, 255, 160); }
        else if (mt == MON_TH_AMBER) { bg = Color(244, 16, 10, 2); border = Color(180, 255, 175, 0); text = Color(255, 255, 185, 30); box = Color(28, 255, 175, 0); cpuC = Color(255, 255, 180, 0); ramC = Color(255, 255, 135, 0); netC = Color(255, 255, 210, 80); }
        else if (mt == MON_TH_SYNTH) { bg = Color(244, 18, 10, 32); border = Color(150, 255, 45, 145); text = Color(255, 245, 230, 255); box = Color(40, 255, 45, 145); cpuC = Color(255, 255, 45, 145); ramC = Color(255, 0, 240, 255); netC = Color(255, 190, 90, 255); }
        SolidBrush bgB(bg), boxB(box), textB(text); Pen borderP(border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), isRetroCol ? 3.0f : 10.0f);
        FontFamily ff(L"Consolas"); Font titleF(&ff, 12.5f, FontStyleBold, UnitPixel), font(&ff, 11.0f, FontStyleRegular, UnitPixel), bigF(&ff, 16.0f, FontStyleBold, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);

        ULONGLONG upSec = GetTickCount64() / 1000;
        wchar_t hdr[80]; swprintf_s(hdr, L"Мониторинг // %lluh %llum", upSec / 3600, (upSec % 3600) / 60);
        g.DrawString(hdr, -1, &titleF, RectF(14, 10, 200, 22), &sfL, &textB);

        const wchar_t* lNames[] = {L"Волны", L"Кольца", L"Полосы", L"Терм."};
        RectF layBtn((REAL)w - 178.0f, 10.0f, 64.0f, 22.0f);
        DrawRoundedRect(g, &boxB, &borderP, layBtn, 4.0f); g.DrawString(lNames[ml], -1, &font, layBtn, &sfC, &textB);
        g_monZones.push_back({{(LONG)layBtn.X, 10, (LONG)(layBtn.X + 64), 32}, 4});

        const wchar_t* bNames[] = {L"Glass", L"CRT", L"Amber", L"Synth"};
        RectF thBtn((REAL)w - 108.0f, 10.0f, 66.0f, 22.0f);
        DrawRoundedRect(g, &boxB, &borderP, thBtn, 4.0f); g.DrawString(bNames[mt], -1, &font, thBtn, &sfC, &textB);
        g_monZones.push_back({{(LONG)thBtn.X, 10, (LONG)(thBtn.X + 66), 32}, 3});

        RectF closeR((REAL)w - 34.0f, 10.0f, 22.0f, 22.0f);
        DrawRoundedRect(g, &boxB, &borderP, closeR, 4.0f); g.DrawString(L"x", -1, &titleF, closeR, &sfC, &textB);
        g_monZones.push_back({{(LONG)closeR.X, 10, (LONG)(closeR.X + 22), 32}, 1});

        if (ml == MON_RINGS) {
            auto drawRing = [&](REAL cx, REAL cy, int pct, Color col, const wchar_t* lbl, const wchar_t* sub) {
                Pen bgP(Color(45, col.GetR(), col.GetG(), col.GetB()), 7.0f), fgP(col, 7.0f);
                g.DrawArc(&bgP, cx - 38.0f, cy - 38.0f, 76.0f, 76.0f, 0, 360);
                g.DrawArc(&fgP, cx - 38.0f, cy - 38.0f, 76.0f, 76.0f, -90.0f, 360.0f * ((REAL)pct / 100.0f));
                wchar_t pb[16]; swprintf_s(pb, L"%d%%", pct);
                g.DrawString(pb, -1, &bigF, RectF(cx - 34, cy - 12, 68, 24), &sfC, &textB);
                g.DrawString(lbl, -1, &titleF, RectF(cx - 46, cy + 46, 92, 18), &sfC, &textB);
                g.DrawString(sub, -1, &font, RectF(cx - 56, cy + 64, 112, 16), &sfC, &textB);
            };
            wchar_t cSub[32], rSub[32], dSub[32];
            swprintf_s(cSub, L"%d потоков", g_cpuCores);
            swprintf_s(rSub, L"%.1f/%.0f GB", g_ramUsedGB, g_ramTotalGB);
            int dPct = g_diskTotalGB > 0 ? (int)(g_diskUsedGB * 100.0 / g_diskTotalGB) : 0;
            swprintf_s(dSub, L"C: %.0f/%.0fG", g_diskUsedGB, g_diskTotalGB);
            drawRing(74.0f, 98.0f, g_cpuPercent, cpuC, L"CPU", cSub);
            drawRing(190.0f, 98.0f, g_ramPercent, ramC, L"RAM", rSub);
            drawRing(306.0f, 98.0f, dPct, netC, L"DISK", dSub);

            DrawRoundedRect(g, &boxB, &borderP, RectF(14, 190, (REAL)w - 28, 66), 7.0f);
            std::wstring netStr = L"NET: \u2193" + FormatNetSpeed(g_netDownKB) + L"/s  \u2191" + FormatNetSpeed(g_netUpKB) + L"/s";
            g.DrawString(netStr.c_str(), -1, &font, RectF(22, 198, 220, 20), &sfL, &textB);
        } else if (ml == MON_BARS) {
            auto drawBarCard = [&](REAL y, const wchar_t* lbl, int pct, Color col) {
                DrawRoundedRect(g, &boxB, &borderP, RectF(14, y, (REAL)w - 28, 46), 7.0f);
                g.DrawString(lbl, -1, &font, RectF(22, y + 4, (REAL)w - 44, 18), &sfL, &textB);
                RectF track(22, y + 26, (REAL)w - 44, 10);
                SolidBrush tb(Color(40, col.GetR(), col.GetG(), col.GetB())), fb(col);
                DrawRoundedRect(g, &tb, nullptr, track, 5.0f);
                DrawRoundedRect(g, &fb, nullptr, RectF(22, y + 26, std::max(8.0f, track.Width * ((REAL)pct / 100.0f)), 10), 5.0f);
            };
            wchar_t cB[64], rB[64], dB[64];
            swprintf_s(cB, L"CPU: %d%% (%d потоков)", g_cpuPercent, g_cpuCores);
            swprintf_s(rB, L"RAM: %d%% (%.1f / %.1f GB)", g_ramPercent, g_ramUsedGB, g_ramTotalGB);
            int dPct = g_diskTotalGB > 0 ? (int)(g_diskUsedGB * 100.0 / g_diskTotalGB) : 0;
            swprintf_s(dB, L"Диск C: %d%% (%.0f / %.0f GB)", dPct, g_diskUsedGB, g_diskTotalGB);
            drawBarCard(42, cB, g_cpuPercent, cpuC);
            drawBarCard(94, rB, g_ramPercent, ramC);
            drawBarCard(146, dB, dPct, netC);
            std::wstring netStr = L"Сеть: \u2193" + FormatNetSpeed(g_netDownKB) + L"/s  \u2191" + FormatNetSpeed(g_netUpKB) + L"/s";
            DrawRoundedRect(g, &boxB, &borderP, RectF(14, 198, (REAL)w - 28, 52), 7.0f);
            g.DrawString(netStr.c_str(), -1, &font, RectF(22, 212, 220, 24), &sfL, &textB);
        } else {
            DrawRoundedRect(g, &boxB, &borderP, RectF(14, 42, (REAL)w - 28, 68), isRetroCol ? 3.0f : 7.0f);
            wchar_t cBuf[64]; swprintf_s(cBuf, L"CPU: %d%% (%d потоков)", g_cpuPercent, g_cpuCores);
            g.DrawString(cBuf, -1, &font, RectF(22, 46, 260, 18), &sfL, &textB);
            DrawMonitorGraph(g, g_cpuPercent, g_cpuHist, RectF(22, 68, (REAL)w - 44, 34), cpuC, segmented);

            DrawRoundedRect(g, &boxB, &borderP, RectF(14, 116, (REAL)w - 28, 68), isRetroCol ? 3.0f : 7.0f);
            wchar_t rBuf[64]; swprintf_s(rBuf, L"RAM: %d%% (%.1f / %.1f GB)", g_ramPercent, g_ramUsedGB, g_ramTotalGB);
            g.DrawString(rBuf, -1, &font, RectF(22, 120, 280, 18), &sfL, &textB);
            DrawMonitorGraph(g, g_ramPercent, g_ramHist, RectF(22, 142, (REAL)w - 44, 34), ramC, segmented);

            DrawRoundedRect(g, &boxB, &borderP, RectF(14, 190, (REAL)w - 28, 72), isRetroCol ? 3.0f : 7.0f);
            std::wstring netStr = L"NET: \u2193" + FormatNetSpeed(g_netDownKB) + L"/s  \u2191" + FormatNetSpeed(g_netUpKB) + L"/s";
            g.DrawString(netStr.c_str(), -1, &font, RectF(22, 194, 210, 18), &sfL, &textB);
            DrawMonitorGraph(g, g_netHist.back(), g_netHist, RectF(22, 218, (REAL)w - 165, 34), netC, segmented);
        }

        RectF tmBtn((REAL)w - 134.0f, 222.0f, 110.0f, 28.0f);
        DrawRoundedRect(g, &boxB, &borderP, tmBtn, 5.0f);
        g.DrawString(Loc(L"Диспетчер", L"Task Mgr", L"Диспетчер", L"Task-Mgr"), -1, &font, tmBtn, &sfC, &textB);
        g_monZones.push_back({{(LONG)tmBtn.X, 222, (LONG)(tmBtn.X + 110), 250}, 2});
    });
}

void RenderTrayPopup(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_trayZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 8.0f);
        FontFamily ff(L"Segoe UI"); Font titleF(&ff, 12.5f, FontStyleBold, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap); sfC.SetTrimming(StringTrimmingEllipsisCharacter);

        if (g_cfg.compactTray) {
            if (g_trayApps.empty()) g.DrawString(L"Пусто", -1, &smallF, RectF(0, 0, (REAL)w, (REAL)h), &sfC, &mutedB);
            else {
                for (size_t i = 0; i < g_trayApps.size() && i < 12; ++i) {
                    int col = (int)(i % 4), row = (int)(i / 4);
                    REAL cw = 26.0f, ch = 26.0f, x = 6.0f + (REAL)col * (cw + 4.0f), y = 6.0f + (REAL)row * (ch + 4.0f);
                    DrawRoundedRect(g, &pillB, nullptr, RectF(x, y, cw, ch), 5.0f);
                    DrawCleanIcon(g, g_trayApps[i].hIcon, x + 5.0f, y + 5.0f, 16.0f);
                    g_trayZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + cw), (LONG)(y + ch)}, 100 + (int)i});
                }
            }
            return;
        }

        g.DrawString(L"Фоновые программы", -1, &titleF, RectF(14, 10, 200, 22), &sfL, &textB);
        if (g_trayApps.empty()) g.DrawString(L"Нет фоновых программ", -1, &smallF, RectF(14, 48, (REAL)w - 28, 30), &sfC, &mutedB);
        else {
            for (size_t i = 0; i < g_trayApps.size() && i < 9; ++i) {
                int col = (int)(i % 3), row = (int)(i / 3);
                REAL cw = 82.0f, ch = 58.0f, x = 14.0f + (REAL)col * (cw + 8.0f), y = 38.0f + (REAL)row * (ch + 8.0f);
                DrawRoundedRect(g, &pillB, &borderP, RectF(x, y, cw, ch), 7.0f);
                DrawCleanIcon(g, g_trayApps[i].hIcon, x + (cw - 24.0f) / 2.0f, y + 8.0f, 24.0f);
                g.DrawString(g_trayApps[i].name.c_str(), -1, &smallF, RectF(x + 4, y + 36, cw - 8, 18), &sfC, &textB);
                g_trayZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + cw), (LONG)(y + ch)}, 100 + (int)i});
            }
        }
        REAL footY = (REAL)h - 38.0f;
        RectF r1(14, footY, 130, 26), r2(152, footY, 130, 26);
        DrawRoundedRect(g, &pillB, &borderP, r1, 6.0f); g.DrawString(L"Скриншот", -1, &smallF, r1, &sfC, &textB); g_trayZones.push_back({{14, (LONG)footY, 144, (LONG)(footY + 26)}, 1});
        DrawRoundedRect(g, &pillB, &borderP, r2, 6.0f); g.DrawString(L"Звук / Микшер", -1, &smallF, r2, &sfC, &textB); g_trayZones.push_back({{152, (LONG)footY, 282, (LONG)(footY + 26)}, 2});
    });
}

void RenderNotifPopup(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_notifZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 10.0f);
        FontFamily ff(L"Segoe UI"); Font titleF(&ff, 12.5f, FontStyleBold, UnitPixel), font(&ff, 11.0f, FontStyleBold, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);

        g.DrawString(Loc(L"Уведомления", L"Notifications", L"Сповіщення", L"Mitteilungen"), -1, &titleF, RectF(14, 10, 120, 22), &sfL, &textB);
        RectF dndR((REAL)w - 166.0f, 10.0f, 78.0f, 22.0f), clrR((REAL)w - 82.0f, 10.0f, 68.0f, 22.0f);
        SolidBrush dndB(g_cfg.doNotDisturb ? t.activePill : t.pill);
        DrawRoundedRect(g, &dndB, &borderP, dndR, 5.0f); g.DrawString(L"Не бесп.", -1, &smallF, dndR, &sfC, &textB); g_notifZones.push_back({{(LONG)dndR.X, 10, (LONG)(dndR.X + 78), 32}, 1});
        DrawRoundedRect(g, &pillB, &borderP, clrR, 5.0f); g.DrawString(L"Очистить", -1, &smallF, clrR, &sfC, &textB); g_notifZones.push_back({{(LONG)clrR.X, 10, (LONG)(clrR.X + 68), 32}, 2});

        if (g_notifs.empty()) g.DrawString(Loc(L"Нет новых уведомлений", L"No new notifications", L"Немає нових сповіщень", L"Keine Mitteilungen"), -1, &smallF, RectF(14, 80, (REAL)w - 28, 30), &sfC, &mutedB);
        else {
            for (size_t i = 0; i < g_notifs.size() && i < 4; ++i) {
                REAL ny = 42.0f + (REAL)i * 54.0f;
                DrawRoundedRect(g, &pillB, &borderP, RectF(14, ny, (REAL)w - 28, 48), 7.0f);
                g.DrawString(g_notifs[i].title.c_str(), -1, &font, RectF(22, ny + 4, (REAL)w - 90, 18), &sfL, &textB);
                g.DrawString(g_notifs[i].timeStr.c_str(), -1, &smallF, RectF((REAL)w - 64, ny + 4, 44, 18), &sfC, &mutedB);
                g.DrawString(g_notifs[i].body.c_str(), -1, &smallF, RectF(22, ny + 24, (REAL)w - 44, 18), &sfL, &mutedB);
            }
        }
    });
}

void RenderCalendar(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_calZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), accB(t.accent), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 10.0f);
        FontFamily ff(L"Segoe UI"); Font titleF(&ff, 13.0f, FontStyleBold, UnitPixel), font(&ff, 11.0f, FontStyleRegular, UnitPixel);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);

        const wchar_t* months[] = {L"Январь",L"Февраль",L"Март",L"Апрель",L"Май",L"Июнь",L"Июль",L"Август",L"Сентябрь",L"Октябрь",L"Ноябрь",L"Декабрь"};
        wchar_t hdr[64]; swprintf_s(hdr, L"%s %d", months[g_calMonth - 1], g_calYear);
        g.DrawString(hdr, -1, &titleF, RectF(46, 12, (REAL)w - 92, 24), &sfC, &textB);
        DrawRoundedRect(g, &pillB, &borderP, RectF(14, 12, 26, 24), 5.0f); g.DrawString(L"<", -1, &font, RectF(14, 12, 26, 24), &sfC, &textB); g_calZones.push_back({{14, 12, 40, 36}, 1});
        DrawRoundedRect(g, &pillB, &borderP, RectF((REAL)w - 40, 12, 26, 24), 5.0f); g.DrawString(L">", -1, &font, RectF((REAL)w - 40, 12, 26, 24), &sfC, &textB); g_calZones.push_back({{w - 40, 12, w - 14, 36}, 2});

        const wchar_t* wd[] = {L"Пн",L"Вт",L"Ср",L"Чт",L"Пт",L"Сб",L"Вс"};
        REAL cellW = ((REAL)w - 28.0f) / 7.0f;
        for (int i = 0; i < 7; ++i) g.DrawString(wd[i], -1, &font, RectF(14 + (REAL)i * cellW, 44, cellW, 20), &sfC, &mutedB);

        SYSTEMTIME st = {}; st.wYear = (WORD)g_calYear; st.wMonth = (WORD)g_calMonth; st.wDay = 1;
        FILETIME ft; SystemTimeToFileTime(&st, &ft); FileTimeToSystemTime(&ft, &st);
        int startDow = (st.wDayOfWeek == 0) ? 6 : (st.wDayOfWeek - 1);
        int daysInM[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        if (g_calMonth == 2 && ((g_calYear % 4 == 0 && g_calYear % 100 != 0) || g_calYear % 400 == 0)) daysInM[1] = 29;

        SYSTEMTIME now; GetLocalTime(&now);
        for (int d = 1; d <= daysInM[g_calMonth - 1]; ++d) {
            int pos = startDow + d - 1, col = pos % 7, row = pos / 7;
            RectF cr(14 + (REAL)col * cellW + 2, 68 + (REAL)row * 28.0f, cellW - 4, 24);
            bool isToday = (d == now.wDay && g_calMonth == now.wMonth && g_calYear == now.wYear);
            if (isToday) DrawRoundedRect(g, &accB, nullptr, cr, 6.0f);
            wchar_t db[8]; swprintf_s(db, L"%d", d);
            g.DrawString(db, -1, &font, cr, &sfC, isToday ? &bgB : &textB);
        }
    });
}

void RenderSettingsWindow(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_settingsZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)g_cfg.panelOpacity, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(t.pill), textB(t.text), mutedB(t.muted), accB(t.accent);
        Pen borderP(t.border, 1.0f), accP(t.accent, 1.5f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 10.0f);

        FontFamily ff(L"Segoe UI");
        Font titleF(&ff, 13.5f, FontStyleBold, UnitPixel), secF(&ff, 11.5f, FontStyleBold, UnitPixel), font(&ff, 11.5f, FontStyleRegular, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);

        auto addBtn = [&](REAL x, REAL y, REAL bw, REAL bh, const wchar_t* label, bool active, int id) {
            RectF r(x, y, bw, bh);
            bool hov = (g_settingsHoverId == id);
            SolidBrush b(active ? t.activePill : (hov ? Color(std::min(255, (int)t.pill.GetA() + 40), 255, 255, 255) : t.pill));
            Pen p((active || hov) ? t.accent : t.border, 1.0f);
            DrawRoundedRect(g, &b, &p, r, 6.0f);
            g.DrawString(label, -1, &smallF, r, &sfC, &textB);
            g_settingsZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + bw), (LONG)(y + bh)}, id});
        };

        auto addToggle = [&](REAL x, REAL y, REAL tw, const wchar_t* label, bool on, int id) {
            RectF r(x, y, tw, 28.0f);
            bool hov = (g_settingsHoverId == id);
            SolidBrush b(hov ? Color(std::min(255, (int)t.pill.GetA() + 35), 255, 255, 255) : t.pill);
            Pen p(hov ? t.accent : t.border, 1.0f);
            DrawRoundedRect(g, &b, &p, r, 7.0f);
            g.DrawString(label, -1, &font, RectF(x + 10, y, tw - 54, 28), &sfL, &textB);
            DrawToggleSwitch(g, x + tw - 42, y + 5, on, t);
            g_settingsZones.push_back({{(LONG)x, (LONG)y, (LONG)(x + tw), (LONG)(y + 28)}, id});
        };

        REAL sideW = 162.0f;
        SolidBrush sideBg(Color(35, 0, 0, 0));
        g.FillRectangle(&sideBg, 1.0f, 1.0f, sideW, (REAL)h - 2.0f);
        g.DrawLine(&borderP, sideW, 1.0f, sideW, (REAL)h - 1.0f);

        g.DrawString(Loc(L"Настройки панели", L"Panel Settings", L"Налаштування панелі", L"Leisten-Einstellungen"), -1, &titleF, RectF(14, 12, 140, 24), &sfL, &textB);
        const wchar_t* nav[] = {Loc(L"Форма и Стили", L"Shape & Style", L"Форма і Стилі", L"Form & Stil"), Loc(L"Темы и Вид", L"Themes & Look", L"Теми і Вигляд", L"Themen"), Loc(L"Значки панели", L"Panel Icons", L"Значки панелі", L"Symbole"), Loc(L"Цвета панели", L"Panel Colors", L"Кольори панелі", L"Farben"), Loc(L"Мониторинг и Часы", L"Monitor & Clock", L"Моніторинг і Годинник", L"Monitor & Uhr"), Loc(L"Модули и Система", L"Modules & System", L"Модулі і Система", L"Module & System"), Loc(L"Закреплённые", L"Pinned Apps", L"Закріплені", L"Angeheftet"), Loc(L"Значки трея", L"Tray Icons", L"Значки трею", L"Tray-Symbole"), Loc(L"Визуализатор", L"Visualizer", L"Візуалізатор", L"Visualizer")};
        for (int i = 0; i < 9; ++i) {
            REAL ny = 48.0f + (REAL)i * 36.0f;
            RectF nr(10, ny, sideW - 20.0f, 30.0f);
            bool act = (g_settingsTab == i);
            if (act) { DrawRoundedRect(g, &pillB, &accP, nr, 6.0f); g.FillRectangle(&accB, 10.0f, ny + 6.0f, 3.0f, 18.0f); }
            g.DrawString(nav[i], -1, act ? &secF : &font, RectF(20, ny, sideW - 34.0f, 30.0f), &sfL, &textB);
            g_settingsZones.push_back({{10, (LONG)ny, (LONG)(sideW - 10), (LONG)(ny + 30)}, 200 + i});
        }

        REAL cx = sideW + 16.0f, cw = (REAL)w - cx - 16.0f;
        addBtn((REAL)w - 36.0f, 10.0f, 24.0f, 24.0f, L"x", false, 1);
        g.DrawString(nav[g_settingsTab], -1, &titleF, RectF(cx, 10, 260, 24), &sfL, &textB);

        REAL y0 = 44.0f;
        if (g_settingsTab == 0) { // Форма и Стили
            g.DrawString(Loc(L"Быстрые стили (в 1 клик):", L"Quick Presets (1-click):", L"Швидкі стилі:", L"Schnellvorlagen:"), -1, &secF, RectF(cx, y0, 200, 18), &sfL, &mutedB);
            const wchar_t* pres[] = {L"Плоский Win", L"Win11", L"Waybar", L"Mac Dock", L"Polybar"};
            REAL pbW = (cw - 24.0f) / 5.0f; REAL fbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 5; ++i) addBtn(cx + (REAL)i * (pbW + 6.0f), y0 + 20, pbW, 25, pres[i], false, 360 + i);

            g.DrawString(Loc(L"Форма панели и кнопок:", L"Panel & Button Shape:", L"Форма панелі та кнопок:", L"Leisten- & Tastenform:"), -1, &secF, RectF(cx, y0 + 52, 220, 18), &sfL, &mutedB);
            const wchar_t* forms[] = {L"Классика", L"Плавающая", L"Док-станция", L"Островки"};
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (fbW + 6.0f), y0 + 72, fbW, 25, forms[i], g_cfg.panelStyle == i, 300 + i);
            const wchar_t* shapes[] = {L"Прямые", L"Мягкие", L"Скруглённые", L"Пилюли"};
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (fbW + 6.0f), y0 + 102, fbW, 25, shapes[i], g_cfg.buttonShape == i, 370 + i);

            g.DrawString(Loc(L"Позиция и Выравнивание:", L"Position & Alignment:", L"Позиція та Вирівнювання:", L"Position & Ausrichtung:"), -1, &secF, RectF(cx, y0 + 134, 220, 18), &sfL, &mutedB);
            addBtn(cx, y0 + 154, 80, 25, L"Снизу", !g_cfg.panelTop, 140);
            addBtn(cx + 86, y0 + 154, 80, 25, L"Сверху", g_cfg.panelTop, 144);
            const wchar_t* al[] = {L"Слева", L"Окна центр", L"Всё центр"};
            for (int i = 0; i < 3; ++i) addBtn(cx + 178.0f + (REAL)i * 92.0f, y0 + 154, 86, 25, al[i], g_cfg.alignMode == i, 120 + i);

            wchar_t hTxt[32], rTxt[32], oTxt[32], bTxt[32];
            swprintf_s(hTxt, L"Выс: %dpx", g_cfg.panelHeight); swprintf_s(rTxt, L"Углы: %dpx", g_cfg.cornerRadius);
            g.DrawString(hTxt, -1, &font, RectF(cx, y0 + 188, 74, 24), &sfL, &textB);
            addBtn(cx + 74, y0 + 188, 24, 24, L"-", false, 30); addBtn(cx + 101, y0 + 188, 24, 24, L"+", false, 31);
            g.DrawString(rTxt, -1, &font, RectF(cx + 140, y0 + 188, 74, 24), &sfL, &textB);
            addBtn(cx + 214, y0 + 188, 24, 24, L"-", false, 34); addBtn(cx + 241, y0 + 188, 24, 24, L"+", false, 35);
            addBtn(cx + 280, y0 + 188, cw - 280.0f, 24, g_cfg.flatButtons ? L"Фон кнопок: Нет" : L"Фон кнопок: Есть", g_cfg.flatButtons, 145);

            g.DrawString(Loc(L"Рамки:", L"Borders:", L"Рамки:", L"Rahmen:"), -1, &font, RectF(cx, y0 + 220, 52, 24), &sfL, &mutedB);
            addBtn(cx + 54, y0 + 220, 74, 24, L"Тонкая", g_cfg.borderStyle == 0, 130);
            addBtn(cx + 134, y0 + 220, 66, 24, L"Неон", g_cfg.borderStyle == 1, 131);
            addBtn(cx + 206, y0 + 220, 82, 24, L"Без рамок", g_cfg.borderStyle == 2, 132);

            auto drawSetSlider = [&](REAL sy, const wchar_t* lbl, float norm, const wchar_t* valStr, RECT& outR) {
                g.DrawString(lbl, -1, &font, RectF(cx, sy, 92, 22), &sfL, &textB);
                REAL sx = cx + 96.0f, sw = cw - 150.0f, ty = sy + 8.0f;
                outR = {(LONG)sx, (LONG)sy, (LONG)(sx + sw), (LONG)(sy + 22)};
                DrawRoundedRect(g, &pillB, &borderP, RectF(sx, ty, sw, 6.0f), 3.0f);
                REAL fw = std::max(6.0f, sw * norm);
                DrawRoundedRect(g, &accB, nullptr, RectF(sx, ty, fw, 6.0f), 3.0f);
                SolidBrush kn(Color(255, 245, 248, 255));
                g.FillEllipse(&kn, sx + fw - 6.0f, ty - 3.5f, 13.0f, 13.0f);
                g.DrawString(valStr, -1, &smallF, RectF(cx + cw - 48.0f, sy, 48.0f, 22), &sfC, &mutedB);
            };
            swprintf_s(oTxt, L"%d%%", (g_cfg.panelOpacity * 100) / 255);
            swprintf_s(bTxt, g_cfg.blurLevel == 0 ? L"Выкл" : L"%d%%", g_cfg.blurLevel);
            drawSetSlider(y0 + 256, Loc(L"Прозрачность:", L"Opacity:", L"Прозорість:", L"Transparenz:"), (float)(g_cfg.panelOpacity - 30) / 225.0f, oTxt, g_opacitySliderRect);
            drawSetSlider(y0 + 286, Loc(L"Блюр фона:", L"Blur:", L"Розмиття:", L"Unschärfe:"), (float)g_cfg.blurLevel / 100.0f, bTxt, g_blurSliderRect);
        } else if (g_settingsTab == 1) { // Темы и Вид
            g.DrawString(Loc(L"Тема оформления (10 пресетов):", L"Color Theme (10 presets):", L"Тема оформлення (10 пресетів):", L"Farbthema (10 Vorlagen):"), -1, &secF, RectF(cx, y0, 240, 18), &sfL, &mutedB);
            REAL tbW = (cw - 24.0f) / 5.0f;
            for (int i = 0; i < 10; ++i) addBtn(cx + (REAL)(i % 5) * (tbW + 6.0f), y0 + 22 + (i >= 5 ? 30.0f : 0.0f), tbW, 25, g_themes[i].name, g_cfg.themePreset == i, 10 + i);

            g.DrawString(Loc(L"Цвет акцента:", L"Accent Color:", L"Колір акценту:", L"Akzentfarbe:"), -1, &secF, RectF(cx, y0 + 86, 100, 22), &sfL, &mutedB);
            for (int i = 0; i < 8; ++i) {
                REAL ax = cx + 104.0f + (REAL)i * 30.0f;
                SolidBrush cb(g_accentChoices[i]);
                Pen cp(g_cfg.customAccentIdx == i ? t.text : t.border, g_cfg.customAccentIdx == i ? 2.0f : 1.0f);
                g.FillEllipse(&cb, ax, y0 + 88.0f, 18.0f, 18.0f); g.DrawEllipse(&cp, ax, y0 + 88.0f, 18.0f, 18.0f);
                g_settingsZones.push_back({{(LONG)ax, (LONG)(y0 + 88), (LONG)(ax + 18), (LONG)(y0 + 106)}, 20 + i});
            }

            g.DrawString(Loc(L"Индикатор активного окна:", L"Active Window Indicator:", L"Індикатор активного вікна:", L"Fenster-Indikator:"), -1, &secF, RectF(cx, y0 + 122, 220, 18), &sfL, &mutedB);
            addBtn(cx, y0 + 144, 130, 26, L"Линия снизу", g_cfg.activeStyle == 0, 150);
            addBtn(cx + 136, y0 + 144, 130, 26, L"Яркая заливка", g_cfg.activeStyle == 1, 151);
            addBtn(cx + 272, y0 + 144, 130, 26, L"Неон-рамка", g_cfg.activeStyle == 2, 152);

            g.DrawString(Loc(L"Вид кнопок окон:", L"Window Button Style:", L"Вигляд кнопок вікон:", L"Fenster-Schaltflächen:"), -1, &secF, RectF(cx, y0 + 182, 200, 18), &sfL, &mutedB);
            const wchar_t* wModes[] = {Loc(L"Только иконки", L"Icons only", L"Лише іконки", L"Nur Symbole"), Loc(L"Коротко", L"Short", L"Коротко", L"Kurz"), Loc(L"Средне", L"Medium", L"Середньо", L"Mittel"), Loc(L"Полностью", L"Full", L"Повністю", L"Voll")};
            REAL qbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 204, qbW, 26, wModes[i], g_cfg.windowMode == i, 50 + i);

            addToggle(cx, y0 + 244, cw, Loc(L"Моноширинный шрифт (Consolas)", L"Monospace font (Consolas)", L"Моноширинний шрифт (Consolas)", L"Monospace-Schrift (Consolas)"), g_cfg.monoFont, 141);
        } else if (g_settingsTab == 2) { // Значки панели
            g.DrawString(Loc(L"Значок кнопки Пуск:", L"Start Button Icon:", L"Значок кнопки Пуск:", L"Start-Symbol:"), -1, &secF, RectF(cx, y0, 200, 18), &sfL, &mutedB);
            const wchar_t* sNames[] = {L"Сетка", L">_ Терм.", L"Орбита", L"Ромб", L"Молния", L"Свой PNG"};
            REAL sbW = (cw - 30.0f) / 6.0f;
            for (int i = 0; i < 6; ++i) addBtn(cx + (REAL)i * (sbW + 6.0f), y0 + 22, sbW, 26, sNames[i], g_cfg.startIconStyle == i, 40 + i);

            g.DrawString(Loc(L"Значок Уведомлений:", L"Notifications Icon:", L"Значок Сповіщень:", L"Mitteilungs-Symbol:"), -1, &secF, RectF(cx, y0 + 60, 200, 18), &sfL, &mutedB);
            const wchar_t* nNames[] = {L"Контур", L"Залитый", L"Конверт", L"Индикатор"};
            REAL qbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 82, qbW, 26, nNames[i], g_cfg.notifIconStyle == i, 310 + i);

            g.DrawString(Loc(L"Значок Звука и Управления:", L"Volume & Control Icon:", L"Значок Гучності:", L"Lautstärke-Symbol:"), -1, &secF, RectF(cx, y0 + 120, 220, 18), &sfL, &mutedB);
            const wchar_t* vNames[] = {L"Динамик", L"Эквалайзер", L"Наушники", L"Процент %"};
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 142, qbW, 26, vNames[i], g_cfg.volIconStyle == i, 320 + i);

            g.DrawString(Loc(L"Значок Трея (Фоновые программы):", L"Tray Arrow Icon:", L"Значок Трею:", L"Tray-Symbol:"), -1, &secF, RectF(cx, y0 + 180, 240, 18), &sfL, &mutedB);
            const wchar_t* tNames[] = {L"Стрелка ^", L"4 точки", L"Слои", L"Плюс +"};
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 202, qbW, 26, tNames[i], g_cfg.trayIconStyle == i, 330 + i);

            g.DrawString(Loc(L"Формат мониторинга:", L"Panel Monitor Format:", L"Формат моніторингу:", L"Monitor-Format:"), -1, &secF, RectF(cx, y0 + 236, 180, 18), &sfL, &mutedB);
            const wchar_t* mNames[] = {L"Полный", L"Цифры", L"Иконки", L"[Полосы]", L"Только CPU"};
            REAL mbW = (cw - 24.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) addBtn(cx + (REAL)i * (mbW + 6.0f), y0 + 256, mbW, 24, mNames[i], g_cfg.monPanelStyle == i, 340 + i);


                } else if (g_settingsTab == 3) { // Цвета панели (каждого элемента отдельно)
            const wchar_t* elNames[] = {L"Кнопка Пуск", L"ЦП (CPU)", L"ОЗУ (RAM)", L"Сеть (КБ)", L"Трей (^)", L"Язык (RU)", L"Динамик", L"Часы и Дата", Loc(L"Уведомления", L"Notifications", L"Сповіщення", L"Mitteilungen"), L"Полоски окон"};
            for (int r = 0; r < 10; ++r) {
                REAL ry = y0 + (REAL)r * 31.0f;
                g.DrawString(elNames[r], -1, &font, RectF(cx, ry, 108, 24), &sfL, &textB);
                addBtn(cx + 110, ry + 1, 56, 22, L"Сброс", g_cfg.elemColors[r] == -1, 500 + r * 10 + 9);
                for (int c = 0; c < 8; ++c) {
                    REAL ax = cx + 176.0f + (REAL)c * 29.0f;
                    SolidBrush cb(g_accentChoices[c]);
                    Pen cp(g_cfg.elemColors[r] == c ? t.text : t.border, g_cfg.elemColors[r] == c ? 2.0f : 1.0f);
                    g.FillEllipse(&cb, ax, ry + 3.0f, 18.0f, 18.0f); g.DrawEllipse(&cp, ax, ry + 3.0f, 18.0f, 18.0f);
                    g_settingsZones.push_back({{(LONG)ax, (LONG)(ry + 3), (LONG)(ax + 18), (LONG)(ry + 21)}, 500 + r * 10 + c});
                }
            }
        } else if (g_settingsTab == 4) { // Мониторинг и Часы
            g.DrawString(Loc(L"Вид окна Системного мониторинга:", L"System Monitor Layout:", L"Вигляд Системного моніторингу:", L"Monitor-Layout:"), -1, &secF, RectF(cx, y0, 260, 18), &sfL, &mutedB);
            const wchar_t* mlNames[] = {L"Волны", L"Кольца", L"Полосы + Диск", L"Терминал"};
            REAL qbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 22, qbW, 28, mlNames[i], g_cfg.monitorLayout == i, 350 + i);

            g.DrawString(Loc(L"Цветовая тема мониторинга:", L"Monitor Color Theme:", L"Колірна тема моніторингу:", L"Monitor-Farbthema:"), -1, &secF, RectF(cx, y0 + 64, 240, 18), &sfL, &mutedB);
            const wchar_t* mtNames[] = {L"Glass", L"Retro CRT", L"Retro Amber", L"Synthwave"};
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 86, qbW, 28, mtNames[i], g_cfg.monitorTheme == i, 110 + i);

            g.DrawString(Loc(L"Часы и Дата:", L"Clock & Date:", L"Годинник і Дата:", L"Uhr & Datum:"), -1, &secF, RectF(cx, y0 + 130, 200, 18), &sfL, &mutedB);
            addToggle(cx, y0 + 154, cw, Loc(L"Показывать секунды в часах (ЧЧ:ММ:СС)", L"Show seconds in clock (HH:MM:SS)", L"Показувати секунди (ГГ:ХХ:СС)", L"Sekunden anzeigen (HH:MM:SS)"), g_cfg.showSeconds, 142);
            addToggle(cx, y0 + 188, cw, Loc(L"Показывать дату рядом со временем", L"Show date next to time", L"Показувати дату поруч із часом", L"Datum neben Uhrzeit anzeigen"), g_cfg.showDate, 143);
            g.DrawString(Loc(L"Элементы мониторинга на панели:", L"Panel Monitor Elements:", L"Елементи моніторингу:", L"Monitor-Elemente:"), -1, &secF, RectF(cx, y0 + 226, 260, 18), &sfL, &mutedB);
            REAL tw3 = (cw - 12.0f) / 3.0f;
            addToggle(cx, y0 + 248, tw3, L"ЦП (CPU)", g_cfg.showMonCpu, 146);
            addToggle(cx + tw3 + 6, y0 + 248, tw3, L"ОЗУ (RAM)", g_cfg.showMonRam, 147);
            addToggle(cx + (tw3 + 6) * 2, y0 + 248, tw3, L"Сеть (КБ)", g_cfg.showMonNet, 148);
        } else if (g_settingsTab == 5) { // Модули и Система
            const wchar_t* langs[] = {L"Русский", L"English", L"Українська", L"Deutsch"};
            REAL lbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (lbW + 6.0f), y0, lbW, 24, langs[i], g_cfg.uiLang == i, 460 + i);
            y0 += 32.0f;
            REAL hw = (cw - 8.0f) / 2.0f;
            addToggle(cx, y0,       hw, L"Мониторинг", g_cfg.enableMonitoring, 60);
            addToggle(cx + hw + 8, y0, hw, L"Трей программ", g_cfg.showTray, 62);
            addToggle(cx, y0 + 34,  hw, L"Микшер / Центр", g_cfg.showQuickSettings, 72);
            addToggle(cx + hw + 8, y0 + 34, hw, Loc(L"Уведомления", L"Notifications", L"Сповіщення", L"Mitteilungen"), g_cfg.showNotifications, 63);
            addToggle(cx, y0 + 68,  hw, L"Язык (RU / EN)", g_cfg.showLang, 64);
            addToggle(cx + hw + 8, y0 + 68, hw, L"Закреплённые", g_cfg.showPinnedOnPanel, 66);
            addToggle(cx, y0 + 102, hw, L"Кнопка настроек ⚙", g_cfg.showSettingsBtn, 68);
            addToggle(cx + hw + 8, y0 + 102, hw, L"Свернуть всё", g_cfg.showPeekDesktop, 67);
            addToggle(cx, y0 + 136, cw, Loc(L"Объединять закреплённые и открытые (как в Windows)", L"Combine pinned & open apps (like Windows)", L"Об’єднувати закріплені та відкриті", L"Angeheftete & offene kombinieren"), g_cfg.combinePinnedAndOpen, 69);
            addToggle(cx, y0 + 170, hw, L"Полоски окон", g_cfg.showWinIndicators, 74);
            addToggle(cx + hw + 8, y0 + 170, hw, L"Полоски сверху", g_cfg.indTop, 76);
            addToggle(cx, y0 + 204, cw, L"Компактный трей (только иконки)", g_cfg.compactTray, 75);
            addToggle(cx, y0 + 238, cw, Loc(L"Скрывать стандартную панель Windows", L"Hide native Windows taskbar", L"Приховувати стандартну панель Windows", L"Windows-Taskleiste ausblenden"), g_cfg.hideNativeTaskbar, 61);
        } else if (g_settingsTab == 6) { // Закреплённые
            addBtn(cx, y0, 128, 28, L"+ Программа", false, 70);
            addBtn(cx + 134, y0, 110, 28, L"+ Gmail / Сайт", false, 73);
            addBtn(cx + 250, y0, 180, 28, L"Импорт с панели Win", false, 71);
            for (size_t i = 0; i < g_pinnedApps.size() && i < 7; ++i) {
                REAL ry = y0 + 38.0f + (REAL)i * 34.0f;
                DrawRoundedRect(g, &pillB, &borderP, RectF(cx, ry, cw, 30.0f), 6.0f);
                DrawCleanIcon(g, g_pinnedApps[i].hIcon, cx + 6, ry + 7.0f, 16.0f);
                g.DrawString(g_pinnedApps[i].name.c_str(), -1, &font, RectF(cx + 28, ry, cw - 110, 30), &sfL, &textB);
                addBtn(cx + cw - 76, ry + 4, 70, 22, L"Удалить", false, 80 + (int)i);
            }
        } else if (g_settingsTab == 7) { // Значки трея (как в Windows 11)
            g.DrawString(L"Показывать на панели справа (возле стрелки ^):", -1, &secF, RectF(cx, y0, cw, 18), &sfL, &mutedB);
            if (g_trayApps.empty()) {
                g.DrawString(L"Нет активных фоновых программ", -1, &font, RectF(cx, y0 + 40, cw, 28), &sfC, &mutedB);
            } else {
                for (size_t i = 0; i < g_trayApps.size() && i < 8; ++i) {
                    REAL ry = y0 + 26.0f + (REAL)i * 34.0f;
                    DrawRoundedRect(g, &pillB, &borderP, RectF(cx, ry, cw, 30.0f), 6.0f);
                    DrawCleanIcon(g, g_trayApps[i].hIcon, cx + 8, ry + 7.0f, 16.0f);
                    g.DrawString(g_trayApps[i].name.c_str(), -1, &font, RectF(cx + 32, ry, cw - 90, 30), &sfL, &textB);
                    DrawToggleSwitch(g, cx + cw - 42, ry + 6, IsTrayAppPinned(g_trayApps[i].name), t);
                    g_settingsZones.push_back({{(LONG)(cx + cw - 50), (LONG)ry, (LONG)(cx + cw), (LONG)(ry + 30)}, 400 + (int)i});
                }
            }
        } else { // Визуализатор
            addToggle(cx, y0, cw, Loc(L"Включить аудио-визуализатор", L"Enable audio visualizer", L"Увімкнути аудіо-візуалізатор", L"Audio-Visualizer aktivieren"), g_cfg.enableVisualizer, 600);

            g.DrawString(Loc(L"Стиль (8 вариаций):", L"Style (8 variations):", L"Стиль (8 варіацій):", L"Stil (8 Varianten):"), -1, &secF, RectF(cx, y0 + 32, 220, 16), &sfL, &mutedB);
            const wchar_t* vStyles[] = {L"Столбики", L"Зеркало", L"Волна", L"LED", L"2-Волна", L"Кольцо", L"3D Сфера", L"Плазма-Шар"};
            REAL qbW = (cw - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + (REAL)i * (qbW + 6.0f), y0 + 50, qbW, 22, vStyles[i], g_cfg.visStyle == i, 610 + i);
            for (int i = 4; i < 8; ++i) addBtn(cx + (REAL)(i - 4) * (qbW + 6.0f), y0 + 75, qbW, 22, vStyles[i], g_cfg.visStyle == i, 610 + i);

            g.DrawString(Loc(L"Где отображать:", L"Placement:", L"Де відображати:", L"Platzierung:"), -1, &secF, RectF(cx, y0 + 102, 220, 16), &sfL, &mutedB);
            const wchar_t* vPos[] = {L"Панель >", L"Фон панели", L"< Панель", L"Рабочий стол", L"Поверх окон"};
            REAL pb5W = (cw - 24.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) addBtn(cx + (REAL)i * (pb5W + 6.0f), y0 + 120, pb5W, 22, vPos[i], g_cfg.visPosition == i, 620 + i);

            g.DrawString(Loc(L"Режим звука:", L"Audio Mode:", L"Режим звуку:", L"Audiomodus:"), -1, &secF, RectF(cx, y0 + 148, 96, 22), &sfL, &mutedB);
            REAL gmW = (cw - 106.0f) / 2.0f;
            addBtn(cx + 100.0f, y0 + 148, gmW, 22, Loc(L"Авто (от музыки)", L"Auto (AGC)", L"Авто (від музики)", L"Auto (AGC)"), g_cfg.visGainMode == 0, 670);
            addBtn(cx + 106.0f + gmW, y0 + 148, gmW, 22, Loc(L"От громкости", L"By Volume", L"Від гучності", L"Nach Lautstärke"), g_cfg.visGainMode == 1, 671);

            g.DrawString(Loc(L"Цвет:", L"Color:", L"Колір:", L"Farbe:"), -1, &secF, RectF(cx, y0 + 176, 50, 22), &sfL, &mutedB);
            const wchar_t* vCols[] = {L"Акцент", L"Радуга", L"Неон", L"Свой"};
            REAL cb4W = 58.0f;
            for (int i = 0; i < 4; ++i) addBtn(cx + 50.0f + (REAL)i * (cb4W + 4.0f), y0 + 176, cb4W, 22, vCols[i], g_cfg.visColorMode == i, 630 + i);
            for (int i = 0; i < 8; ++i) {
                REAL ax = cx + 300.0f + (REAL)i * 21.0f;
                SolidBrush cb(g_accentChoices[i]);
                Pen cp((g_cfg.visColorMode == 3 && g_cfg.visCustomColor == i) ? t.text : t.border, (g_cfg.visColorMode == 3 && g_cfg.visCustomColor == i) ? 2.0f : 1.0f);
                g.FillEllipse(&cb, ax, y0 + 179.0f, 16.0f, 16.0f); g.DrawEllipse(&cp, ax, y0 + 179.0f, 16.0f, 16.0f);
                g_settingsZones.push_back({{(LONG)ax, (LONG)(y0 + 179), (LONG)(ax + 16), (LONG)(y0 + 195)}, 640 + i});
            }

            bool isDesk = (g_cfg.visPosition >= 3);
            wchar_t bTxt[32], wTxt[32], sTxt[32], oTxt[32];
            swprintf_s(bTxt, L"Полосы: %d", g_cfg.visBarCount);
            swprintf_s(wTxt, isDesk ? L"Разм: %dx%d" : L"Ширина: %d", isDesk ? g_cfg.visDeskW : g_cfg.visWidth, g_cfg.visDeskH);
            swprintf_s(sTxt, L"Чувств: %d%%", g_cfg.visSensitivity);
            swprintf_s(oTxt, L"Яркость: %d%%", (g_cfg.visOpacity * 100) / 255);

            REAL hw = (cw - 12.0f) / 2.0f;
            g.DrawString(bTxt, -1, &font, RectF(cx, y0 + 204, hw - 58, 22), &sfL, &textB);
            addBtn(cx + hw - 54, y0 + 204, 24, 22, L"-", false, 650); addBtn(cx + hw - 26, y0 + 204, 24, 22, L"+", false, 651);
            g.DrawString(wTxt, -1, &font, RectF(cx + hw + 12, y0 + 204, hw - 58, 22), &sfL, &textB);
            addBtn(cx + cw - 54, y0 + 204, 24, 22, L"-", false, 652); addBtn(cx + cw - 26, y0 + 204, 24, 22, L"+", false, 653);

            g.DrawString(sTxt, -1, &font, RectF(cx, y0 + 230, hw - 58, 22), &sfL, &textB);
            addBtn(cx + hw - 54, y0 + 230, 24, 22, L"-", false, 654); addBtn(cx + hw - 26, y0 + 230, 24, 22, L"+", false, 655);
            g.DrawString(oTxt, -1, &font, RectF(cx + hw + 12, y0 + 230, hw - 58, 22), &sfL, &textB);
            addBtn(cx + cw - 54, y0 + 230, 24, 22, L"-", false, 656); addBtn(cx + cw - 26, y0 + 230, 24, 22, L"+", false, 657);

            addToggle(cx, y0 + 258, hw, Loc(L"Пиковые точки", L"Peak caps", L"Пікові точки", L"Spitzen"), g_cfg.visShowPeaks, 660);
            addToggle(cx + hw + 12, y0 + 258, hw, Loc(L"Скруглённые края", L"Rounded bars", L"Заокруглені", L"Abgerundet"), g_cfg.visRounded, 661);

            if (isDesk) {
                addToggle(cx, y0 + 290, hw, g_cfg.visDeskLocked ? L"Закреплён (клик сквозь)" : L"Свободно (тяни мышкой)", g_cfg.visDeskLocked, 662);
                addToggle(cx + hw + 12, y0 + 290, hw, L"Фон-подложка окна", g_cfg.visDeskBg, 663);
                REAL b3w = (cw - 12.0f) / 3.0f;
                addBtn(cx, y0 + 322, b3w, 24, L"Центрировать", false, 664);
                addBtn(cx + b3w + 6, y0 + 322, b3w, 24, L"Шар 340x340", false, 666);
                addBtn(cx + (b3w + 6) * 2, y0 + 322, b3w, 24, L"Высота + / -", false, 665);
            } else {
                RectF visPrevR(cx, y0 + 292, cw, 48);
                DrawRoundedRect(g, &pillB, &borderP, visPrevR, 7.0f);
                DrawVisualizer(g, visPrevR, t, false);
            }
        }
        auto getSettingHint = [](int id) -> const wchar_t* {
            if (id >= 360 && id <= 364) return L"Быстрый пресет: применяет готовую форму, скругления и расположение панели в 1 клик.";
            if (id >= 300 && id <= 303) return L"Форма панели: классическая на всю ширину, парящая, док-станция или отдельные островки.";
            if (id >= 370 && id <= 373) return L"Форма кнопок: меняет скругление всех кнопок и индикаторов на панели.";
            if (id == 145) return L"Фон кнопок: убирает или добавляет полупрозрачную подложку у значков панели.";
            if (id >= 10 && id <= 19) return L"Цветовая тема: меняет палитру фона, текста и рамок всей панели и всплывающих окон.";
            if (id >= 20 && id <= 27) return L"Цвет акцента: основной цвет активных кнопок, переключателей и полосок окон.";
            if (id == 146 || id == 147 || id == 148) return L"Отдельный элемент мониторинга: позволяет скрыть ЦП, ОЗУ или скорость сети с панели.";
            if (id == 60) return L"Мониторинг: включает или полностью скрывает виджет нагрузки ЦП, ОЗУ и сети.";
            if (id == 61) return L"Скрыть панель Windows: убирает стандартную панель задач, оставляя только Custom Panel Pro.";
            if (id == 69) return L"Объединение: закреплённые и открытые окна одного приложения группируются в одну иконку.";
            if (id == 600) return L"Аудио-визуализатор: включает или отключает реакцию на музыку на панели или рабочем столе.";
            if (id >= 610 && id <= 617) return L"Стиль визуализации: классические полосы, LED-сегменты или 3D-сфера и орбита из Jarvis.";
            if (id >= 620 && id <= 622) return L"Размещение на панели: справа, слева или во всю ширину под иконками панели.";
            if (id == 623) return L"Рабочий стол: визуализатор лежит на обоях под всеми окнами (окна его перекрывают).";
            if (id == 624) return L"Поверх окон: визуализатор отображается поверх всех программ как HUD-оверлей.";
            if (id == 670) return L"Авто (от музыки): компенсирует низкую громкость Windows — двигается живо даже на 5-15% звука.";
            if (id == 671) return L"От громкости: высота волн напрямую зависит от текущей системной громкости.";
            if (id == 662) return L"Закреплён (клик сквозь): мышка проходит сквозь визуализатор; отключите, чтобы перетащить его.";
            if (id == 663) return L"Фон-подложка: добавляет полупрозрачную стеклянную карточку под настольный визуализатор.";
            if (id == 664) return L"Центрировать: возвращает окно визуализатора точно в центр экрана.";
            if (id == 665) return L"Высота окна: циклически меняет высоту настольного визуализатора (от 100 до 380 px).";
            if (id == 666) return L"Шар 340x340: выставляет большой квадратный размер по центру для 3D Сферы и Плазма-Шара.";
            return L"Наведите курсор на любой параметр, чтобы увидеть подробную подсказку.";
        };
        RectF hintR(cx, (REAL)h - 34.0f, cw, 24.0f);
        SolidBrush hintBg(Color(40, 0, 0, 0));
        DrawRoundedRect(g, &hintBg, &borderP, hintR, 6.0f);
        g.DrawString(getSettingHint(g_settingsHoverId), -1, &smallF, RectF(cx + 8.0f, (REAL)h - 34.0f, cw - 16.0f, 24.0f), &sfL, g_settingsHoverId ? &textB : &mutedB);
    });
}

void ClearPreviewThumbnails() {
    for (auto& c : g_previewCards) if (c.thumb) { DwmUnregisterThumbnail(c.thumb); c.thumb = nullptr; }
}

void RenderPreviewPopup(HWND hwnd) {
    ClearPreviewThumbnails();
    if (g_previewCards.empty()) { ShowWindow(hwnd, SW_HIDE); return; }
    for (size_t i = 0; i < g_previewCards.size(); ++i) {
        auto& c = g_previewCards[i];
        int cw = 224, ch = 154;
        int x0 = 6 + (int)i * (cw + 6);
        c.cardRect = {x0, 6, x0 + cw, ch - 6};
        c.closeRect = {x0 + cw - 24, 10, x0 + cw - 4, 30};
        if (IsWindow(c.hwnd) && !IsIconic(c.hwnd)) {
            if (SUCCEEDED(DwmRegisterThumbnail(hwnd, c.hwnd, &c.thumb)) && c.thumb) {
                SIZE srcSz = {0, 0}; DwmQueryThumbnailSourceSize(c.thumb, &srcSz);
                RECT dst = {x0 + 6, 34, x0 + cw - 6, ch - 12};
                if (srcSz.cx > 0 && srcSz.cy > 0) {
                    double fw = (double)(dst.right - dst.left), fh = (double)(dst.bottom - dst.top);
                    double sc = std::min(fw / (double)srcSz.cx, fh / (double)srcSz.cy);
                    int dw = (int)((double)srcSz.cx * sc), dh = (int)((double)srcSz.cy * sc);
                    dst.left = (x0 + 6) + (int)((fw - dw) / 2.0); dst.top = 34 + (int)((fh - dh) / 2.0);
                    dst.right = dst.left + dw; dst.bottom = dst.top + dh;
                }
                DWM_THUMBNAIL_PROPERTIES props = {};
                props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
                props.rcDestination = dst; props.fVisible = TRUE; props.opacity = 255; props.fSourceClientAreaOnly = FALSE;
                DwmUpdateThumbnailProperties(c.thumb, &props);
            }
        }
    }
    InvalidateRect(hwnd, nullptr, TRUE);
    UpdateWindow(hwnd);
}

void ClearCtxItems() {
    for (auto& it : g_ctxItems) if (it.hIcon) { DestroyIcon(it.hIcon); it.hIcon = nullptr; }
    g_ctxItems.clear();
}

void RenderCtxMenu(HWND hwnd) {
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        g_ctxZones.clear();
        ThemeColors t = GetActiveTheme();
        SolidBrush bgB(Color((BYTE)std::min(255, g_cfg.panelOpacity + 30), t.bg.GetR(), t.bg.GetG(), t.bg.GetB()));
        SolidBrush hovB(t.activePill), textB(t.text), mutedB(t.muted);
        Pen borderP(t.border, 1.0f);
        DrawRoundedRect(g, &bgB, &borderP, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 9.0f);

        FontFamily ff(L"Segoe UI");
        Font font(&ff, 11.5f, FontStyleRegular, UnitPixel), boldF(&ff, 11.5f, FontStyleBold, UnitPixel);
        StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);

        REAL y = 6.0f;
        for (size_t i = 0; i < g_ctxItems.size(); ++i) {
            auto& it = g_ctxItems[i];
            if (it.id == 0) {
                g.DrawLine(&borderP, 10.0f, y + 3.0f, (REAL)w - 10.0f, y + 3.0f);
                y += 7.0f;
                continue;
            }
            RectF r(6.0f, y, (REAL)w - 12.0f, 26.0f);
            if ((int)i == g_ctxHoverIdx) DrawRoundedRect(g, &hovB, nullptr, r, 6.0f);
            REAL tx = 14.0f;
            if (it.hIcon) { DrawCleanIcon(g, it.hIcon, 12.0f, y + 5.0f, 16.0f); tx = 34.0f; }
            g.DrawString(it.label.c_str(), -1, it.bold ? &boldF : &font, RectF(tx, y, (REAL)w - tx - 10.0f, 26.0f), &sfL, it.id < 0 ? &mutedB : &textB);
            it.rect = {(LONG)r.X, (LONG)r.Y, (LONG)(r.X + r.Width), (LONG)(r.Y + r.Height)};
            if (it.id > 0) g_ctxZones.push_back({it.rect, it.id});
            y += 28.0f;
        }
    });
}

void ShowCustomCtxMenu(int mode, int anchorX) {
    if (!g_ctxMenuHwnd) return;
    g_ctxMode = mode; g_ctxHoverIdx = -1;
    int h = 12;
    for (const auto& it : g_ctxItems) h += (it.id == 0) ? 7 : 28;
    int w = (mode == 1) ? 248 : 230;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int x = std::clamp(anchorX, 6, sw - w - 6);
    int gap = (g_cfg.panelStyle != PSTYLE_CLASSIC) ? 10 : 6;
    int y = g_cfg.panelTop ? (g_cfg.panelHeight + gap) : (sh - g_cfg.panelHeight - h - gap);
    SetWindowPos(g_ctxMenuHwnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    SetForegroundWindow(g_ctxMenuHwnd);
    RenderCtxMenu(g_ctxMenuHwnd);
}

void ShowWinXMenu(int anchorX) {
    ClearCtxItems();
    g_ctxItems = {
        {L"Приложения и возможности", 1, false},
        {L"Система", 2, false},
        {L"Диспетчер устройств", 3, false},
        {L"Сетевые подключения", 4, false},
        {L"Управление дисками", 5, false},
        {L"", 0},
        {L"Терминал", 6, false},
        {L"Терминал (Администратор)", 7, false},
        {L"", 0},
        {L"Диспетчер задач", 8, false},
        {L"Параметры", 9, false},
        {L"Проводник", 10, false},
        {L"Выполнить", 11, false},
        {L"", 0},
        {L"Рабочий стол", 12, false},
        {L"Выключение / Сон", 13, false}
    };
    ShowCustomCtxMenu(1, anchorX);
}

void HideAllPopupsExcept(HWND keep) {
    HWND popups[] = {g_startMenuHwnd, g_monHwnd, g_calendarHwnd, g_settingsHwnd, g_trayHwnd, g_notifHwnd, g_quickHwnd, g_previewHwnd, g_ctxMenuHwnd};
    for (HWND p : popups) if (p && p != keep && IsWindowVisible(p)) ShowWindow(p, SW_HIDE);
}

void ApplyWindowBlur(HWND hwnd);

void TogglePopupWindow(HWND popup, int w, int h, int xPos, void (*renderFn)(HWND)) {
    if (!popup) return;
    if (IsWindowVisible(popup)) { ShowWindow(popup, SW_HIDE); return; }
    if (popup == g_lastHiddenPopup && (GetTickCount() - g_lastHideTick) < 350) { g_lastHiddenPopup = nullptr; return; }
    HideAllPopupsExcept(popup);
    if (popup == g_trayHwnd) RefreshTrayApps();
    if (popup == g_quickHwnd) RefreshAudioSessions();
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    xPos = std::clamp(xPos, 6, sw - w - 6);
    int gap = (g_cfg.panelStyle != PSTYLE_CLASSIC) ? 10 : 6;
    int yPos = g_cfg.panelTop ? (g_cfg.panelHeight + gap) : (sh - g_cfg.panelHeight - h - gap);
    ApplyWindowBlur(popup);
    SetWindowPos(popup, HWND_TOPMOST, xPos, yPos, w, h, SWP_SHOWWINDOW);
    SetForegroundWindow(popup);
    renderFn(popup);
}

void ShowSteamContextMenu(HWND owner) {
    ClearCtxItems();
    POINT pt; GetCursorPos(&pt);
    g_ctxTargetName = L"steam";
    g_ctxItems = {
        {L"Магазин", 1, false},
        {L"Библиотека", 2, false},
        {L"Друзья и чат", 3, false},
        {L"Настройки Steam", 4, false},
        {L"Big Picture", 5, false},
        {L"", 0},
        {IsTrayAppPinned(L"steam") ? L"Убрать с панели трея" : L"Показать в трее на панели", 6, false},
        {L"Выйти из Steam", 7, false}
    };
    ShowCustomCtxMenu(5, pt.x - 110);
}

void ShowTrayGenericContextMenu(HWND owner, const TrayAppItem& app) {
    ClearCtxItems();
    POINT pt; GetCursorPos(&pt);
    g_ctxTargetName = app.name; g_ctxTargetPath = app.exePath; g_ctxTargetHwnd = app.hwnd;
    std::wstring low = ToLowerStr(app.name);
    std::wstring openLbl = L"Открыть " + app.name;
    g_ctxItems = {
        {openLbl, 1, true, app.hIcon ? CopyIcon(app.hIcon) : nullptr},
        {L"", 0},
        {IsTrayAppPinned(app.name) ? L"Убрать с панели трея" : L"Показать в трее на панели", 6, false},
        {L"Закрепить как приложение", 2, false},
        {L"Скрыть из трея", 5, false},
        {L"", 0},
        {L"Закрыть окно", 3, false},
        {L"Выйти (завершить процесс)", 4, false}
    };
    ShowCustomCtxMenu(6, pt.x - 110);
}

void ShowStartAppContextMenu(HWND owner, const std::wstring& name, const std::wstring& path, int pinnedIdx) {
    g_inPopupContextMenu = true;
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 1, L"Открыть");
    AppendMenuW(hMenu, MF_STRING, 2, L"Запуск от имени администратора");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    if (pinnedIdx >= 0) AppendMenuW(hMenu, MF_STRING, 3, L"Открепить");
    else AppendMenuW(hMenu, MF_STRING, 4, L"Закрепить в Пуске и на панели");
    POINT pt; GetCursorPos(&pt); SetForegroundWindow(owner);
    int cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, owner, nullptr);
    DestroyMenu(hMenu);
    g_inPopupContextMenu = false;
    if (cmd == 1) { ShowWindow(owner, SW_HIDE); ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOW); }
    else if (cmd == 2) { ShowWindow(owner, SW_HIDE); ShellExecuteW(nullptr, L"runas", path.c_str(), nullptr, nullptr, SW_SHOW); }
    else if (cmd == 3 && pinnedIdx >= 0 && pinnedIdx < (int)g_pinnedApps.size()) {
        if (g_pinnedApps[pinnedIdx].hIcon) DestroyIcon(g_pinnedApps[pinnedIdx].hIcon);
        g_pinnedApps.erase(g_pinnedApps.begin() + pinnedIdx);
        SavePinnedAppsToIni(); RenderStartMenu(owner); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0);
    } else if (cmd == 4 && g_pinnedApps.size() < 12) {
        g_pinnedApps.push_back({name, path, ExtractCleanIcon(path), {0}});
        SavePinnedAppsToIni(); RenderStartMenu(owner); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0);
    }
}

void ShowPowerContextMenu(HWND owner) {
    g_inPopupContextMenu = true;
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 1, L"Блокировка");
    AppendMenuW(hMenu, MF_STRING, 2, L"Сон");
    AppendMenuW(hMenu, MF_STRING, 3, L"Перезагрузка");
    AppendMenuW(hMenu, MF_STRING, 4, L"Завершение работы");
    POINT pt; GetCursorPos(&pt); SetForegroundWindow(owner);
    int cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, owner, nullptr);
    DestroyMenu(hMenu);
    g_inPopupContextMenu = false;
    if (cmd == 1) LockWorkStation();
    else if (cmd == 2) ShellExecuteW(nullptr, L"open", L"rundll32.exe", L"powrprof.dll,SetSuspendState 0,1,0", nullptr, SW_HIDE);
    else if (cmd == 3) ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/r /t 0", nullptr, SW_HIDE);
    else if (cmd == 4) ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/s /t 0", nullptr, SW_HIDE);
}

struct ACCENT_POLICY_CUSTOM { int AccentState; int AccentFlags; DWORD GradientColor; int AnimationId; };
struct WINCOMPATTR_DATA_CUSTOM { int Attrib; PVOID pvData; SIZE_T cbData; };
void ApplyWindowBlur(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    static auto fn = (BOOL(WINAPI*)(HWND, WINCOMPATTR_DATA_CUSTOM*))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
    if (!fn) return;
    ACCENT_POLICY_CUSTOM pol = {};
    if (g_cfg.blurLevel > 0) {
        pol.AccentState = (g_cfg.blurLevel > 50) ? 4 : 3; // 3=BlurBehind, 4=Acrylic
        pol.AccentFlags = 2;
        BYTE a = (BYTE)std::clamp(g_cfg.blurLevel * 2, 10, 180);
        pol.GradientColor = ((DWORD)a << 24) | 0x00121318;
    } else {
        pol.AccentState = 0;
    }
    WINCOMPATTR_DATA_CUSTOM data = {19, &pol, sizeof(pol)};
    fn(hwnd, &data);
}

void UpdateDesktopVisualizerWindow() {
    if (!g_visHwnd) return;
    bool showDesk = g_cfg.enableVisualizer && (g_cfg.visPosition == 3 || g_cfg.visPosition == 4);
    if (!showDesk) {
        if (IsWindowVisible(g_visHwnd)) ShowWindow(g_visHwnd, SW_HIDE);
        return;
    }
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (g_cfg.visDeskX < 0 || g_cfg.visDeskY < 0) {
        g_cfg.visDeskX = (sw - g_cfg.visDeskW) / 2;
        g_cfg.visDeskY = (sh - g_cfg.visDeskH) / 2;
    }
    LONG_PTR ex = GetWindowLongPtrW(g_visHwnd, GWL_EXSTYLE);
    ex = (ex & ~WS_EX_TRANSPARENT) | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    if (g_cfg.visDeskLocked) ex |= WS_EX_TRANSPARENT;
    SetWindowLongPtrW(g_visHwnd, GWL_EXSTYLE, ex);

    bool overWin = (g_cfg.visPosition == 4);
    UINT flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW;
    if (overWin) {
        SetWindowPos(g_visHwnd, HWND_TOPMOST, g_cfg.visDeskX, g_cfg.visDeskY, g_cfg.visDeskW, g_cfg.visDeskH, flags);
    } else {
        SetWindowPos(g_visHwnd, HWND_NOTOPMOST, g_cfg.visDeskX, g_cfg.visDeskY, g_cfg.visDeskW, g_cfg.visDeskH, flags);
        SetWindowPos(g_visHwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    void RenderDesktopVisualizer(HWND hwnd);
    RenderDesktopVisualizer(g_visHwnd);
}

void RenderDesktopVisualizer(HWND hwnd) {
    if (!hwnd || !IsWindowVisible(hwnd)) return;
    RenderLayeredSurface(hwnd, [](Graphics& g, int w, int h) {
        ThemeColors t = GetActiveTheme();
        if (g_cfg.visDeskBg) {
            SolidBrush bgB(Color((BYTE)std::min(220, g_cfg.panelOpacity), t.bg.GetR(), t.bg.GetG(), t.bg.GetB()));
            Pen bp(t.border, 1.0f);
            DrawRoundedRect(g, &bgB, &bp, RectF(0, 0, (REAL)w - 1, (REAL)h - 1), 12.0f);
        }
        if (!g_cfg.visDeskLocked) {
            Pen dragP(Color(160, t.accent.GetR(), t.accent.GetG(), t.accent.GetB()), 1.5f);
            dragP.SetDashStyle(DashStyleDash);
            DrawRoundedRect(g, nullptr, &dragP, RectF(1, 1, (REAL)w - 3, (REAL)h - 3), 10.0f);
        }
        DrawVisualizer(g, RectF(6, 6, (REAL)w - 12, (REAL)h - 12), t, false);
    });
}

LRESULT CALLBACK DesktopVisWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            if (!g_cfg.visDeskLocked) {
                g_visDragging = true;
                POINT pt; GetCursorPos(&pt);
                RECT rc; GetWindowRect(hwnd, &rc);
                g_visDragOffset = {pt.x - rc.left, pt.y - rc.top};
                SetCapture(hwnd);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (g_visDragging) {
                POINT pt; GetCursorPos(&pt);
                g_cfg.visDeskX = pt.x - g_visDragOffset.x;
                g_cfg.visDeskY = pt.y - g_visDragOffset.y;
                SetWindowPos(hwnd, nullptr, g_cfg.visDeskX, g_cfg.visDeskY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            return 0;
        case WM_LBUTTONUP:
            if (g_visDragging) {
                g_visDragging = false;
                ReleaseCapture();
                SaveGuiConfigToIni();
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void UpdatePanelPosition(HWND hwnd);

LRESULT CALLBACK PopupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_PAINT:
            if (hwnd == g_previewHwnd) {
                PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
                RECT rc; GetClientRect(hwnd, &rc);
                int w = rc.right, h = rc.bottom;
                Graphics g(hdc);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                ThemeColors t = GetActiveTheme();
                SolidBrush bgB(Color(255, t.bg.GetR(), t.bg.GetG(), t.bg.GetB())), pillB(Color(255, 42, 44, 54)), textB(t.text), mutedB(t.muted);
                Pen borderP(t.border, 1.0f);
                g.FillRectangle(&bgB, 0, 0, w, h);
                g.DrawRectangle(&borderP, 0, 0, w - 1, h - 1);
                FontFamily ff(L"Segoe UI");
                Font titleF(&ff, 11.0f, FontStyleBold, UnitPixel), smallF(&ff, 10.5f, FontStyleRegular, UnitPixel);
                StringFormat sfL; sfL.SetAlignment(StringAlignmentNear); sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);
                StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter); sfC.SetFormatFlags(StringFormatFlagsNoWrap);
                for (const auto& c : g_previewCards) {
                    if (!IsWindow(c.hwnd)) continue;
                    RectF cr((REAL)c.cardRect.left, (REAL)c.cardRect.top, (REAL)(c.cardRect.right - c.cardRect.left), (REAL)(c.cardRect.bottom - c.cardRect.top));
                    DrawRoundedRect(g, &pillB, &borderP, cr, 6.0f);
                    wchar_t title[256] = {}; GetWindowTextW(c.hwnd, title, 256);
                    HICON hIc = nullptr;
                    for (const auto& wi : g_windowItems) if (wi.hwnd == c.hwnd) { hIc = wi.hIcon; break; }
                    if (!hIc) hIc = (HICON)SendMessageW(c.hwnd, WM_GETICON, ICON_SMALL2, 0);
                    if (!hIc) hIc = (HICON)GetClassLongPtrW(c.hwnd, GCLP_HICON);
                    if (hIc) DrawCleanIcon(g, hIc, cr.X + 6.0f, cr.Y + 4.0f, 16.0f);
                    g.DrawString(title, -1, &titleF, RectF(cr.X + 26.0f, cr.Y + 2.0f, cr.Width - 54.0f, 20.0f), &sfL, &textB);
                    RectF xr((REAL)c.closeRect.left, (REAL)c.closeRect.top, 20.0f, 20.0f);
                    DrawRoundedRect(g, &bgB, &borderP, xr, 4.0f);
                    g.DrawString(L"x", -1, &smallF, xr, &sfC, &textB);
                    if (IsIconic(c.hwnd)) {
                        if (hIc) DrawCleanIcon(g, hIc, cr.X + (cr.Width - 32.0f) / 2.0f, cr.Y + 48.0f, 32.0f);
                        g.DrawString(Loc(L"Окно свёрнуто", L"Minimized", L"Згорнуто", L"Minimiert"), -1, &smallF, RectF(cr.X + 6.0f, cr.Y + 86.0f, cr.Width - 12.0f, 20.0f), &sfC, &mutedB);
                    }
                }
                EndPaint(hwnd, &ps);
                return 0;
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE && !g_inPopupContextMenu &&
                (hwnd == g_startMenuHwnd || hwnd == g_calendarHwnd || hwnd == g_trayHwnd || hwnd == g_notifHwnd || hwnd == g_quickHwnd || hwnd == g_ctxMenuHwnd)) {
                g_lastHiddenPopup = hwnd;
                g_lastHideTick = GetTickCount();
                ShowWindow(hwnd, SW_HIDE);
            }
            return 0;

        case WM_CHAR:
            if (hwnd == g_startMenuHwnd) {
                wchar_t ch = (wchar_t)wParam;
                if (ch == VK_BACK) { if (!g_startSearchQuery.empty()) g_startSearchQuery.pop_back(); }
                else if (ch == VK_ESCAPE) { if (!g_startSearchQuery.empty()) g_startSearchQuery.clear(); else ShowWindow(hwnd, SW_HIDE); }
                else if (ch >= 32 && g_startSearchQuery.size() < 28) g_startSearchQuery.push_back(ch);
                UpdateFilteredApps(); RenderStartMenu(hwnd);
            }
            return 0;

        case WM_MOUSEWHEEL:
            if (hwnd == g_startMenuHwnd) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta < 0 && g_allAppsScroll + 10 < (int)g_filteredAppIdx.size()) g_allAppsScroll += 2;
                else if (delta > 0 && g_allAppsScroll > 0) g_allAppsScroll = std::max(0, g_allAppsScroll - 2);
                RenderStartMenu(hwnd);
            }
            return 0;

        case WM_LBUTTONDOWN:
            if (hwnd == g_settingsHwnd && g_settingsTab == 0) {
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                if (PtInRect(&g_opacitySliderRect, pt)) {
                    g_settingsDragSlider = 1; SetCapture(hwnd);
                    float n = std::clamp((float)(pt.x - g_opacitySliderRect.left) / (float)(g_opacitySliderRect.right - g_opacitySliderRect.left), 0.0f, 1.0f);
                    g_cfg.panelOpacity = 30 + (int)(n * 225.0f + 0.5f);
                    SaveGuiConfigToIni(); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); RenderSettingsWindow(hwnd);
                    return 0;
                } else if (PtInRect(&g_blurSliderRect, pt)) {
                    g_settingsDragSlider = 2; SetCapture(hwnd);
                    float n = std::clamp((float)(pt.x - g_blurSliderRect.left) / (float)(g_blurSliderRect.right - g_blurSliderRect.left), 0.0f, 1.0f);
                    g_cfg.blurLevel = (int)(n * 100.0f + 0.5f);
                    ApplyWindowBlur(hwnd); SaveGuiConfigToIni(); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); RenderSettingsWindow(hwnd);
                    return 0;
                }
            }
            if (hwnd == g_quickHwnd) {
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                if (PtInRect(&g_volSliderRect, pt)) {
                    g_volDragging = true; g_dragSessionIdx = -1; SetCapture(hwnd);
                    float v = (float)(pt.x - g_volSliderRect.left) / (float)(g_volSliderRect.right - g_volSliderRect.left);
                    SetMasterVolume(v); RenderQuickSettings(hwnd); RenderPanel(g_panelHwnd);
                } else {
                    for (size_t i = 0; i < g_audioSessions.size(); ++i) {
                        if (PtInRect(&g_audioSessions[i].sliderRect, pt)) {
                            g_volDragging = true; g_dragSessionIdx = (int)i; SetCapture(hwnd);
                            float v = std::clamp((float)(pt.x - g_audioSessions[i].sliderRect.left) / (float)(g_audioSessions[i].sliderRect.right - g_audioSessions[i].sliderRect.left), 0.0f, 1.0f);
                            g_audioSessions[i].volume = v;
                            if (g_audioSessions[i].pVol) g_audioSessions[i].pVol->SetMasterVolume(v, nullptr);
                            RenderQuickSettings(hwnd);
                            break;
                        }
                    }
                }
            }
            return 0;

        case WM_MOUSEMOVE:
            if (hwnd == g_ctxMenuHwnd) {
                POINT pt = {(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam)};
                int nh = -1;
                for (size_t i = 0; i < g_ctxItems.size(); ++i) if (g_ctxItems[i].id > 0 && PtInRect(&g_ctxItems[i].rect, pt)) { nh = (int)i; break; }
                if (nh != g_ctxHoverIdx) { g_ctxHoverIdx = nh; RenderCtxMenu(hwnd); }
                return 0;
            }
            if (hwnd == g_previewHwnd) {
                KillTimer(g_panelHwnd, TIMER_PREVIEW_HIDE_ID);
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
                return 0;
            }
            if (hwnd == g_settingsHwnd && g_settingsDragSlider == 0) {
                POINT pt = {(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam)};
                int nh = 0;
                for (const auto& z : g_settingsZones) if (PtInRect(&z.rect, pt)) { nh = z.id; break; }
                if (nh != g_settingsHoverId) { g_settingsHoverId = nh; RenderSettingsWindow(hwnd); }
            }
            if (hwnd == g_settingsHwnd && g_settingsDragSlider != 0) {
                POINT pt = {(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam)};
                if (g_settingsDragSlider == 1) {
                    float n = std::clamp((float)(pt.x - g_opacitySliderRect.left) / (float)(g_opacitySliderRect.right - g_opacitySliderRect.left), 0.0f, 1.0f);
                    g_cfg.panelOpacity = 30 + (int)(n * 225.0f + 0.5f);
                } else {
                    float n = std::clamp((float)(pt.x - g_blurSliderRect.left) / (float)(g_blurSliderRect.right - g_blurSliderRect.left), 0.0f, 1.0f);
                    g_cfg.blurLevel = (int)(n * 100.0f + 0.5f);
                    ApplyWindowBlur(hwnd);
                }
                SaveGuiConfigToIni(); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); RenderSettingsWindow(hwnd);
                return 0;
            }
            if (hwnd == g_quickHwnd && g_volDragging) {
                POINT pt = {(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam)};
                if (g_dragSessionIdx == -1) {
                    float v = (float)(pt.x - g_volSliderRect.left) / (float)(g_volSliderRect.right - g_volSliderRect.left);
                    SetMasterVolume(v); RenderQuickSettings(hwnd); RenderPanel(g_panelHwnd);
                } else if (g_dragSessionIdx >= 0 && g_dragSessionIdx < (int)g_audioSessions.size()) {
                    auto& s = g_audioSessions[g_dragSessionIdx];
                    float v = std::clamp((float)(pt.x - s.sliderRect.left) / (float)(s.sliderRect.right - s.sliderRect.left), 0.0f, 1.0f);
                    s.volume = v;
                    if (s.pVol) s.pVol->SetMasterVolume(v, nullptr);
                    RenderQuickSettings(hwnd);
                }
            }
            return 0;

        case WM_RBUTTONUP:
            if (hwnd == g_startMenuHwnd) {
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                for (const auto& z : g_startZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id >= 100 && z.id < 120) {
                            size_t idx = z.id - 100;
                            if (idx < g_pinnedApps.size()) ShowStartAppContextMenu(hwnd, g_pinnedApps[idx].name, g_pinnedApps[idx].path, (int)idx);
                        } else if (z.id >= 500 && z.id < 800) {
                            size_t idx = z.id - 500;
                            if (idx < g_allApps.size()) ShowStartAppContextMenu(hwnd, g_allApps[idx].name, g_allApps[idx].path, -1);
                        }
                        break;
                    }
                }
            } else if (hwnd == g_trayHwnd) {
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                for (const auto& z : g_trayZones) {
                    if (PtInRect(&z.rect, pt) && z.id >= 100 && z.id < 120) {
                        size_t idx = z.id - 100;
                        if (idx < g_trayApps.size()) {
                            if (ToLowerStr(g_trayApps[idx].name).find(L"steam") != std::wstring::npos) ShowSteamContextMenu(hwnd);
                            else ShowTrayGenericContextMenu(hwnd, g_trayApps[idx]);
                        }
                        break;
                    }
                }
            }
            return 0;



        case WM_MOUSELEAVE:
            if (hwnd == g_previewHwnd) {
                SetTimer(g_panelHwnd, TIMER_PREVIEW_HIDE_ID, 220, nullptr);
            }
            return 0;

        case WM_LBUTTONUP: {
            if (hwnd == g_ctxMenuHwnd) {
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                int cmd = 0;
                for (const auto& z : g_ctxZones) if (PtInRect(&z.rect, pt)) { cmd = z.id; break; }
                ShowWindow(hwnd, SW_HIDE);
                if (!cmd) return 0;
                if (g_ctxMode == 1) { // Win+X
                    if (cmd == 1) ShellExecuteW(nullptr, L"open", L"ms-settings:appsfeatures", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 2) ShellExecuteW(nullptr, L"open", L"ms-settings:about", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 3) ShellExecuteW(nullptr, L"open", L"devmgmt.msc", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 4) ShellExecuteW(nullptr, L"open", L"ncpa.cpl", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 5) ShellExecuteW(nullptr, L"open", L"diskmgmt.msc", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 6) ShellExecuteW(nullptr, L"open", L"wt.exe", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 7) ShellExecuteW(nullptr, L"runas", L"wt.exe", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 8) ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 9) ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 10) ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 11) { keybd_event(VK_LWIN, 0, 0, 0); keybd_event('R', 0, 0, 0); keybd_event('R', 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0); }
                    else if (cmd == 12) { keybd_event(VK_LWIN, 0, 0, 0); keybd_event('D', 0, 0, 0); keybd_event('D', 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0); }
                    else if (cmd == 13) ShowPowerContextMenu(g_panelHwnd);
                } else if (g_ctxMode == 2) { // Panel
                    if (cmd == 1) TogglePopupWindow(g_settingsHwnd, 660, 495, 42, RenderSettingsWindow);
                    else if (cmd == 2) TogglePopupWindow(g_quickHwnd, 320, 410, g_quickBtnRect.left - 160, RenderQuickSettings);
                    else if (cmd == 3) TogglePopupWindow(g_monHwnd, 380, 276, g_monBtnRect.left - 100, RenderMonitor);
                    else if (cmd == 4) ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 5) { g_cfg.panelTop = !g_cfg.panelTop; SaveGuiConfigToIni(); UpdatePanelPosition(g_panelHwnd); RenderPanel(g_panelHwnd); }
                    else if (cmd == 6) { g_cfg.hideNativeTaskbar = !g_cfg.hideNativeTaskbar; SetNativeTaskbarVisibility(!g_cfg.hideNativeTaskbar); SaveGuiConfigToIni(); }
                    else if (cmd == 7) ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOW);
                } else if (g_ctxMode == 3) { // Window
                    if (cmd == 1) {
                        bool rem = false;
                        for (size_t i = 0; i < g_pinnedApps.size(); ++i) if (_wcsicmp(g_pinnedApps[i].path.c_str(), g_ctxTargetPath.c_str()) == 0) {
                            if (g_pinnedApps[i].hIcon) DestroyIcon(g_pinnedApps[i].hIcon); g_pinnedApps.erase(g_pinnedApps.begin() + i); rem = true; break;
                        }
                        if (!rem && !g_ctxTargetPath.empty() && g_pinnedApps.size() < 12) g_pinnedApps.push_back({g_ctxTargetName, g_ctxTargetPath, ExtractCleanIcon(g_ctxTargetPath), {0}});
                        SavePinnedAppsToIni(); RenderPanel(g_panelHwnd);
                    } else if (cmd == 2 && IsWindow(g_ctxTargetHwnd)) ShowWindow(g_ctxTargetHwnd, SW_MINIMIZE);
                    else if (cmd == 3 && IsWindow(g_ctxTargetHwnd)) PostMessageW(g_ctxTargetHwnd, WM_CLOSE, 0, 0);
                } else if (g_ctxMode == 4) { // Pinned
                    if (cmd == 1) ShellExecuteW(nullptr, L"open", g_ctxTargetPath.c_str(), nullptr, nullptr, SW_SHOW);
                    else if (cmd == 2 && g_ctxPinnedIdx >= 0 && g_ctxPinnedIdx < (int)g_pinnedApps.size()) {
                        if (g_pinnedApps[g_ctxPinnedIdx].hIcon) DestroyIcon(g_pinnedApps[g_ctxPinnedIdx].hIcon);
                        g_pinnedApps.erase(g_pinnedApps.begin() + g_ctxPinnedIdx);
                        SavePinnedAppsToIni(); RenderPanel(g_panelHwnd);
                    } else if (cmd == 3 && IsWindow(g_ctxTargetHwnd)) PostMessageW(g_ctxTargetHwnd, WM_CLOSE, 0, 0);
                } else if (g_ctxMode == 5) { // Tray Steam
                    if (cmd == 1) ShellExecuteW(nullptr, L"open", L"steam://store", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 2) ShellExecuteW(nullptr, L"open", L"steam://open/games", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 3) ShellExecuteW(nullptr, L"open", L"steam://open/friends", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 4) ShellExecuteW(nullptr, L"open", L"steam://open/settings", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 5) ShellExecuteW(nullptr, L"open", L"steam://open/bigpicture", nullptr, nullptr, SW_SHOW);
                    else if (cmd == 6) { ToggleTrayAppPinned(L"steam"); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); }
                    else if (cmd == 7) ShellExecuteW(nullptr, L"open", L"steam://Exit", nullptr, nullptr, SW_SHOW);
                } else if (g_ctxMode == 6) { // Tray Generic
                    if (cmd == 1) OpenTrayAppSmart({g_ctxTargetName, g_ctxTargetPath, g_ctxTargetHwnd, nullptr, {0}});
                    else if (cmd == 2 && g_pinnedApps.size() < 12) { g_pinnedApps.push_back({g_ctxTargetName, g_ctxTargetPath, ExtractCleanIcon(g_ctxTargetPath), {0}}); SavePinnedAppsToIni(); RenderPanel(g_panelHwnd); }
                    else if (cmd == 3 && IsWindow(g_ctxTargetHwnd)) PostMessageW(g_ctxTargetHwnd, WM_CLOSE, 0, 0);
                    else if (cmd == 4 && IsWindow(g_ctxTargetHwnd)) { DWORD pid = 0; GetWindowThreadProcessId(g_ctxTargetHwnd, &pid); if (pid) { HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid); if (hp) { TerminateProcess(hp, 0); CloseHandle(hp); } } RefreshTrayApps(); }
                    else if (cmd == 5) { g_hiddenTrayApps.push_back(g_ctxTargetName); RefreshTrayApps(); }
                    else if (cmd == 6) { ToggleTrayAppPinned(g_ctxTargetName); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); }
                }
                return 0;
            }
            if (hwnd == g_previewHwnd) {
                KillTimer(g_panelHwnd, TIMER_PREVIEW_HIDE_ID);
                POINT pt = {LOWORD(lParam), HIWORD(lParam)};
                for (const auto& c : g_previewCards) {
                    if (PtInRect(&c.closeRect, pt)) {
                        if (IsWindow(c.hwnd)) PostMessageW(c.hwnd, WM_CLOSE, 0, 0);
                        ClearPreviewThumbnails(); g_previewCards.clear(); g_hoverPreviewGroupKey = nullptr; ShowWindow(hwnd, SW_HIDE);
                        return 0;
                    } else if (PtInRect(&c.cardRect, pt)) {
                        if (IsWindow(c.hwnd)) SwitchToThisWindow(c.hwnd, TRUE);
                        ClearPreviewThumbnails(); g_previewCards.clear(); g_hoverPreviewGroupKey = nullptr; ShowWindow(hwnd, SW_HIDE);
                        return 0;
                    }
                }
                return 0;
            }
            if (hwnd == g_settingsHwnd && g_settingsDragSlider != 0) { g_settingsDragSlider = 0; ReleaseCapture(); return 0; }
            if (hwnd == g_quickHwnd && g_volDragging) { g_volDragging = false; g_dragSessionIdx = -1; ReleaseCapture(); return 0; }
            POINT pt = {LOWORD(lParam), HIWORD(lParam)};
            if (hwnd == g_startMenuHwnd) {
                for (const auto& z : g_startZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 904) { ShowPowerContextMenu(hwnd); return 0; }
                        ShowWindow(hwnd, SW_HIDE);
                        if (z.id >= 100 && z.id < 120) {
                            size_t idx = z.id - 100;
                            if (idx < g_pinnedApps.size()) ShellExecuteW(nullptr, L"open", g_pinnedApps[idx].path.c_str(), nullptr, nullptr, SW_SHOW);
                        } else if (z.id >= 500 && z.id < 800) {
                            size_t idx = z.id - 500;
                            if (idx < g_allApps.size()) ShellExecuteW(nullptr, L"open", g_allApps[idx].path.c_str(), nullptr, nullptr, SW_SHOW);
                        } else if (z.id == 900) { keybd_event(VK_LWIN, 0, 0, 0); keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0); }
                        else if (z.id == 901) ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOW);
                        else if (z.id == 902) ShellExecuteW(nullptr, L"open", L"cmd.exe", nullptr, nullptr, SW_SHOW);
                        else if (z.id == 903) TogglePopupWindow(g_settingsHwnd, 660, 495, 42, RenderSettingsWindow);
                        else if (z.id == 905) ShellExecuteW(nullptr, L"open", L"ms-phone:", nullptr, nullptr, SW_SHOW);
                        break;
                    }
                }
            } else if (hwnd == g_quickHwnd) {
                for (const auto& z : g_quickZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 10) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-phone:", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 11) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-settings:network", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 12) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-settings:bluetooth", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 13) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-settings:nightlight", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 14) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-settings:batterysaver", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 15) { ShowWindow(hwnd, SW_HIDE); ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOW); }
                        else if (z.id == 20) { ToggleMasterMute(); RenderQuickSettings(hwnd); RenderPanel(g_panelHwnd); }
                        else if (z.id >= 100 && z.id < 110) {
                            size_t idx = z.id - 100;
                            if (idx < g_audioSessions.size() && g_audioSessions[idx].pVol) {
                                g_audioSessions[idx].muted = !g_audioSessions[idx].muted;
                                g_audioSessions[idx].pVol->SetMute(g_audioSessions[idx].muted ? TRUE : FALSE, nullptr);
                                RenderQuickSettings(hwnd);
                            }
                        }
                        break;
                    }
                }
            } else if (hwnd == g_monHwnd) {
                for (const auto& z : g_monZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 1) ShowWindow(hwnd, SW_HIDE);
                        else if (z.id == 2) ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOW);
                        else if (z.id == 3) { g_cfg.monitorTheme = (g_cfg.monitorTheme + 1) % 4; SaveGuiConfigToIni(); RenderMonitor(hwnd); if (IsWindowVisible(g_settingsHwnd)) RenderSettingsWindow(g_settingsHwnd); }
                        else if (z.id == 4) { g_cfg.monitorLayout = (g_cfg.monitorLayout + 1) % 4; SaveGuiConfigToIni(); RenderMonitor(hwnd); if (IsWindowVisible(g_settingsHwnd)) RenderSettingsWindow(g_settingsHwnd); }
                        break;
                    }
                }
            } else if (hwnd == g_trayHwnd) {
                for (const auto& z : g_trayZones) {
                    if (PtInRect(&z.rect, pt)) {
                        ShowWindow(hwnd, SW_HIDE);
                        if (z.id >= 100 && z.id < 120) {
                            size_t idx = z.id - 100;
                            if (idx < g_trayApps.size()) OpenTrayAppSmart(g_trayApps[idx]);
                        } else if (z.id == 1) {
                            keybd_event(VK_LWIN, 0, 0, 0); keybd_event(VK_SHIFT, 0, 0, 0); keybd_event('S', 0, 0, 0);
                            keybd_event('S', 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0);
                        } else if (z.id == 2) TogglePopupWindow(g_quickHwnd, 320, 410, g_quickBtnRect.left - 160, RenderQuickSettings);
                        break;
                    }
                }
            } else if (hwnd == g_notifHwnd) {
                for (const auto& z : g_notifZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 1) { g_cfg.doNotDisturb = !g_cfg.doNotDisturb; SaveGuiConfigToIni(); RenderNotifPopup(hwnd); RenderPanel(g_panelHwnd); }
                        else if (z.id == 2) { g_notifs.clear(); RenderNotifPopup(hwnd); }
                        break;
                    }
                }
            } else if (hwnd == g_calendarHwnd) {
                for (const auto& z : g_calZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 1) { if (--g_calMonth < 1) { g_calMonth = 12; g_calYear--; } }
                        else if (z.id == 2) { if (++g_calMonth > 12) { g_calMonth = 1; g_calYear++; } }
                        RenderCalendar(hwnd);
                        break;
                    }
                }
            } else if (hwnd == g_settingsHwnd) {
                for (const auto& z : g_settingsZones) {
                    if (PtInRect(&z.rect, pt)) {
                        if (z.id == 1) { ShowWindow(hwnd, SW_HIDE); return 0; }
                        else if (z.id >= 200 && z.id <= 208) { g_settingsTab = z.id - 200; if (g_settingsTab == 7) RefreshTrayApps(); }
                        else if (z.id >= 300 && z.id <= 303) g_cfg.panelStyle = z.id - 300;
                        else if (z.id >= 310 && z.id <= 313) g_cfg.notifIconStyle = z.id - 310;
                        else if (z.id >= 320 && z.id <= 323) g_cfg.volIconStyle = z.id - 320;
                        else if (z.id >= 330 && z.id <= 333) g_cfg.trayIconStyle = z.id - 330;
                        else if (z.id >= 340 && z.id <= 344) g_cfg.monPanelStyle = z.id - 340;
                        else if (z.id >= 350 && z.id <= 353) g_cfg.monitorLayout = z.id - 350;
                        else if (z.id >= 400 && z.id < 420) { size_t idx = z.id - 400; if (idx < g_trayApps.size()) ToggleTrayAppPinned(g_trayApps[idx].name); }
                        else if (z.id == 439) g_cfg.iconColorIdx = -1;
                        else if (z.id >= 440 && z.id <= 447) g_cfg.iconColorIdx = z.id - 440;
                        else if (z.id == 448) g_cfg.colorizeAllText = !g_cfg.colorizeAllText;
                        else if (z.id >= 360 && z.id <= 364) {
                            int p = z.id - 360;
                            if (p == 0) { g_cfg.panelStyle = PSTYLE_CLASSIC; g_cfg.buttonShape = SHAPE_SHARP; g_cfg.borderStyle = BORDER_NONE; g_cfg.flatButtons = true; g_cfg.cornerRadius = 0; g_cfg.panelTop = false; g_cfg.alignMode = ALIGN_LEFT; g_cfg.windowMode = WIN_MEDIUM; }
                            else if (p == 1) { g_cfg.panelStyle = PSTYLE_CLASSIC; g_cfg.buttonShape = SHAPE_SOFT; g_cfg.borderStyle = BORDER_SUBTLE; g_cfg.flatButtons = false; g_cfg.panelTop = false; g_cfg.alignMode = ALIGN_LEFT; g_cfg.windowMode = WIN_MEDIUM; }
                            else if (p == 2) { g_cfg.panelStyle = PSTYLE_FLOATING; g_cfg.buttonShape = SHAPE_PILL; g_cfg.borderStyle = BORDER_SUBTLE; g_cfg.flatButtons = false; g_cfg.panelTop = true; g_cfg.cornerRadius = 12; g_cfg.alignMode = ALIGN_LEFT; }
                            else if (p == 3) { g_cfg.panelStyle = PSTYLE_DOCK; g_cfg.buttonShape = SHAPE_PILL; g_cfg.borderStyle = BORDER_SUBTLE; g_cfg.flatButtons = false; g_cfg.panelTop = false; g_cfg.cornerRadius = 14; g_cfg.windowMode = WIN_ICONS; }
                            else if (p == 4) { g_cfg.panelStyle = PSTYLE_ISLANDS; g_cfg.buttonShape = SHAPE_ROUND; g_cfg.borderStyle = BORDER_SUBTLE; g_cfg.flatButtons = false; g_cfg.panelTop = true; g_cfg.cornerRadius = 12; g_cfg.monoFont = true; }
                        } else if (z.id >= 370 && z.id <= 373) g_cfg.buttonShape = z.id - 370;
                        else if (z.id >= 10 && z.id <= 19) {
                            g_cfg.themePreset = z.id - 10;
                        }
                        else if (z.id >= 110 && z.id <= 113) g_cfg.monitorTheme = z.id - 110;
                        else if (z.id >= 20 && z.id <= 27) g_cfg.customAccentIdx = z.id - 20;
                        else if (z.id >= 120 && z.id <= 122) g_cfg.alignMode = z.id - 120;
                        else if (z.id >= 130 && z.id <= 132) g_cfg.borderStyle = z.id - 130;
                        else if (z.id >= 150 && z.id <= 152) g_cfg.activeStyle = z.id - 150;
                        else if (z.id == 140) g_cfg.panelTop = false;
                        else if (z.id == 144) g_cfg.panelTop = true;
                        else if (z.id == 141) g_cfg.monoFont = !g_cfg.monoFont;
                        else if (z.id == 145) g_cfg.flatButtons = !g_cfg.flatButtons;
                        else if (z.id == 142) g_cfg.showSeconds = !g_cfg.showSeconds;
                        else if (z.id == 143) g_cfg.showDate = !g_cfg.showDate;
                        else if (z.id == 146) g_cfg.showMonCpu = !g_cfg.showMonCpu;
                        else if (z.id == 147) g_cfg.showMonRam = !g_cfg.showMonRam;
                        else if (z.id == 148) g_cfg.showMonNet = !g_cfg.showMonNet;
                        else if (z.id == 30) g_cfg.panelHeight = std::max(26, g_cfg.panelHeight - 2);
                        else if (z.id == 31) g_cfg.panelHeight = std::min(48, g_cfg.panelHeight + 2);
                        else if (z.id == 32) g_cfg.panelOpacity = std::max(30, g_cfg.panelOpacity - 15);
                        else if (z.id == 33) g_cfg.panelOpacity = std::min(255, g_cfg.panelOpacity + 15);
                        else if (z.id == 34) g_cfg.cornerRadius = std::max(0, g_cfg.cornerRadius - 2);
                        else if (z.id == 35) g_cfg.cornerRadius = std::min(16, g_cfg.cornerRadius + 2);
                        else if (z.id >= 40 && z.id <= 44) g_cfg.startIconStyle = z.id - 40;
                        else if (z.id == 45) {
                            std::wstring p = OpenFilePicker(hwnd, L"Images (*.png;*.ico;*.jpg)\0*.png;*.ico;*.jpg\0All Files\0*.*\0");
                            if (!p.empty()) { g_cfg.customIconPath = p; g_cfg.startIconStyle = ICON_CUSTOM; }
                        } else if (z.id >= 50 && z.id <= 53) g_cfg.windowMode = z.id - 50;
                        else if (z.id == 60) g_cfg.enableMonitoring = !g_cfg.enableMonitoring;
                        else if (z.id == 61) { g_cfg.hideNativeTaskbar = !g_cfg.hideNativeTaskbar; SetNativeTaskbarVisibility(!g_cfg.hideNativeTaskbar); }
                        else if (z.id == 62) g_cfg.showTray = !g_cfg.showTray;
                        else if (z.id == 63) g_cfg.showNotifications = !g_cfg.showNotifications;
                        else if (z.id == 64) g_cfg.showLang = !g_cfg.showLang;
                        else if (z.id == 66) g_cfg.showPinnedOnPanel = !g_cfg.showPinnedOnPanel;
                        else if (z.id == 67) g_cfg.showPeekDesktop = !g_cfg.showPeekDesktop;
                        else if (z.id == 68) g_cfg.showSettingsBtn = !g_cfg.showSettingsBtn;
                        else if (z.id == 69) g_cfg.combinePinnedAndOpen = !g_cfg.combinePinnedAndOpen;
                        else if (z.id == 74) g_cfg.showWinIndicators = !g_cfg.showWinIndicators;
                        else if (z.id == 75) g_cfg.compactTray = !g_cfg.compactTray;
                        else if (z.id == 76) g_cfg.indTop = !g_cfg.indTop;
                        else if (z.id >= 460 && z.id <= 463) g_cfg.uiLang = z.id - 460;
                        else if (z.id >= 500 && z.id < 600) { int r = (z.id - 500) / 10, c = (z.id - 500) % 10; if (r >= 0 && r < 10) g_cfg.elemColors[r] = (c == 9 ? -1 : c); }
                        else if (z.id == 600) { g_cfg.enableVisualizer = !g_cfg.enableVisualizer; UpdateDesktopVisualizerWindow(); }
                        else if (z.id >= 610 && z.id <= 617) g_cfg.visStyle = z.id - 610;
                        else if (z.id == 670 || z.id == 671) g_cfg.visGainMode = z.id - 670;
                        else if (z.id >= 620 && z.id <= 624) { g_cfg.visPosition = z.id - 620; UpdateDesktopVisualizerWindow(); }
                        else if (z.id >= 630 && z.id <= 633) g_cfg.visColorMode = z.id - 630;
                        else if (z.id >= 640 && z.id <= 647) { g_cfg.visColorMode = 3; g_cfg.visCustomColor = z.id - 640; }
                        else if (z.id == 650) g_cfg.visBarCount = std::max(6, g_cfg.visBarCount - 2);
                        else if (z.id == 651) g_cfg.visBarCount = std::min(32, g_cfg.visBarCount + 2);
                        else if (z.id == 652) { if (g_cfg.visPosition >= 3) { g_cfg.visDeskW = std::max(160, g_cfg.visDeskW - 40); UpdateDesktopVisualizerWindow(); } else g_cfg.visWidth = std::max(48, g_cfg.visWidth - 12); }
                        else if (z.id == 653) { if (g_cfg.visPosition >= 3) { g_cfg.visDeskW = std::min(1200, g_cfg.visDeskW + 40); UpdateDesktopVisualizerWindow(); } else g_cfg.visWidth = std::min(200, g_cfg.visWidth + 12); }
                        else if (z.id == 654) g_cfg.visSensitivity = std::max(50, g_cfg.visSensitivity - 20);
                        else if (z.id == 655) g_cfg.visSensitivity = std::min(300, g_cfg.visSensitivity + 20);
                        else if (z.id == 656) g_cfg.visOpacity = std::max(60, g_cfg.visOpacity - 20);
                        else if (z.id == 657) g_cfg.visOpacity = std::min(255, g_cfg.visOpacity + 20);
                        else if (z.id == 660) g_cfg.visShowPeaks = !g_cfg.visShowPeaks;
                        else if (z.id == 661) g_cfg.visRounded = !g_cfg.visRounded;
                        else if (z.id == 662) { g_cfg.visDeskLocked = !g_cfg.visDeskLocked; UpdateDesktopVisualizerWindow(); RenderDesktopVisualizer(g_visHwnd); }
                        else if (z.id == 663) { g_cfg.visDeskBg = !g_cfg.visDeskBg; RenderDesktopVisualizer(g_visHwnd); }
                        else if (z.id == 664) { g_cfg.visDeskX = -1; g_cfg.visDeskY = -1; UpdateDesktopVisualizerWindow(); RenderDesktopVisualizer(g_visHwnd); }
                        else if (z.id == 665) { g_cfg.visDeskH = (g_cfg.visDeskH >= 380) ? 100 : g_cfg.visDeskH + 40; UpdateDesktopVisualizerWindow(); RenderDesktopVisualizer(g_visHwnd); }
                        else if (z.id == 666) { g_cfg.visDeskW = 340; g_cfg.visDeskH = 340; g_cfg.visDeskX = -1; g_cfg.visDeskY = -1; UpdateDesktopVisualizerWindow(); RenderDesktopVisualizer(g_visHwnd); }
                        else if (z.id == 72) g_cfg.showQuickSettings = !g_cfg.showQuickSettings;
                        else if (z.id == 70) {
                            std::wstring p = OpenFilePicker(hwnd, L"Programs & Links (*.exe;*.lnk;*.url)\0*.exe;*.lnk;*.url\0All Files\0*.*\0");
                            if (!p.empty() && g_pinnedApps.size() < 12) { g_pinnedApps.push_back({GetFileNameFromPath(p), p, ExtractCleanIcon(p), {0}}); SavePinnedAppsToIni(); }
                        } else if (z.id == 73 && g_pinnedApps.size() < 12) {
                            g_pinnedApps.push_back({L"Gmail", L"https://mail.google.com", ExtractCleanIcon(L"https://mail.google.com"), {0}});
                            SavePinnedAppsToIni();
                        } else if (z.id == 71) { ImportWindowsTaskbarPinnedApps(); SavePinnedAppsToIni(); PushNotification(L"Импорт завершён", L"Закреплённые программы обновлены"); }
                        else if (z.id >= 80 && z.id < 95) {
                            size_t idx = z.id - 80;
                            if (idx < g_pinnedApps.size()) { if (g_pinnedApps[idx].hIcon) DestroyIcon(g_pinnedApps[idx].hIcon); g_pinnedApps.erase(g_pinnedApps.begin() + idx); SavePinnedAppsToIni(); }
                        }
                        SaveGuiConfigToIni(); SendMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0); RenderSettingsWindow(hwnd);
                        if (IsWindowVisible(g_monHwnd)) RenderMonitor(g_monHwnd);
                        break;
                    }
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void UpdatePanelPosition(HWND hwnd) {
    ApplyWindowBlur(hwnd);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int margin = (g_cfg.panelStyle == PSTYLE_FLOATING || g_cfg.panelStyle == PSTYLE_ISLANDS) ? 12 : 0;
    int gap = (g_cfg.panelStyle != PSTYLE_CLASSIC) ? 6 : 0;
    int yPos = g_cfg.panelTop ? gap : (sh - g_cfg.panelHeight - gap);
    SetWindowPos(hwnd, HWND_TOPMOST, margin, yPos, sw - margin * 2, g_cfg.panelHeight, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void ShowPanelContextMenu(HWND panelHwnd) {
    ClearCtxItems();
    POINT pt; GetCursorPos(&pt);
    g_ctxItems = {
        {L"Настройки панели", 1, true},
        {L"Центр управления и Микшер", 2, false},
        {L"Системный мониторинг", 3, false},
        {L"Диспетчер задач", 4, false},
        {L"", 0},
        {g_cfg.panelTop ? L"\u2713 Панель сверху" : L"Панель сверху", 5, false},
        {g_cfg.hideNativeTaskbar ? L"\u2713 Скрыть панель Windows" : L"Скрыть панель Windows", 6, false},
        {L"Параметры Windows", 7, false}
    };
    ShowCustomCtxMenu(2, pt.x - 100);
}

void ShowWindowContextMenu(HWND panelHwnd, const WindowItem& item) {
    ClearCtxItems();
    POINT pt; GetCursorPos(&pt);
    g_ctxTargetHwnd = item.hwnd; g_ctxTargetPath = item.exePath; g_ctxTargetName = GetFileNameFromPath(item.exePath);
    bool isPinned = false;
    for (const auto& p : g_pinnedApps) if (_wcsicmp(p.path.c_str(), item.exePath.c_str()) == 0) { isPinned = true; break; }
    g_ctxItems = {
        {g_ctxTargetName, -1, true, item.hIcon ? CopyIcon(item.hIcon) : nullptr},
        {L"", 0},
        {isPinned ? L"Открепить от панели задач" : L"Закрепить на панели задач", 1, false},
        {L"Свернуть окно", 2, false},
        {L"Закрыть окно", 3, false}
    };
    ShowCustomCtxMenu(3, pt.x - 100);
}

void ShowPinnedContextMenu(HWND panelHwnd, size_t idx) {
    ClearCtxItems();
    if (idx >= g_pinnedApps.size()) return;
    POINT pt; GetCursorPos(&pt);
    g_ctxPinnedIdx = (int)idx; g_ctxTargetPath = g_pinnedApps[idx].path; g_ctxTargetName = g_pinnedApps[idx].name;
    int wIdx = FindOpenWindowForPinned(g_pinnedApps[idx]);
    g_ctxTargetHwnd = (wIdx >= 0) ? g_windowItems[wIdx].hwnd : nullptr;
    g_ctxItems = {
        {g_pinnedApps[idx].name, -1, true, g_pinnedApps[idx].hIcon ? CopyIcon(g_pinnedApps[idx].hIcon) : nullptr},
        {L"", 0},
        {L"Запустить", 1, false},
        {L"Открепить от панели задач", 2, false}
    };
    if (g_ctxTargetHwnd) g_ctxItems.push_back({L"Закрыть окно", 3, false});
    ShowCustomCtxMenu(4, pt.x - 100);
}

LRESULT CALLBACK PanelWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TIMER:
            if (wParam == TIMER_VIS_ID) {
                if (g_cfg.enableVisualizer) {
                    if (UpdateVisualizer()) {
                        if (g_cfg.visPosition <= 2) RenderPanel(hwnd);
                        else RenderDesktopVisualizer(g_visHwnd);
                        if (IsWindowVisible(g_settingsHwnd) && g_settingsTab == 8) RenderSettingsWindow(g_settingsHwnd);
                    }
                }
            } else if (wParam == TIMER_REFRESH_ID) {
                static int s_tick = 0; if (++s_tick % 4 == 0 && !IsWindowVisible(g_trayHwnd) && !IsWindowVisible(g_settingsHwnd) && !IsWindowVisible(g_ctxMenuHwnd)) RefreshTrayApps();
                if (!IsWindowVisible(hwnd)) ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                UpdateSystemStats(); RenderPanel(hwnd);
                if (IsWindowVisible(g_monHwnd)) RenderMonitor(g_monHwnd);
            } else if (wParam == TIMER_PREVIEW_HIDE_ID) {
                KillTimer(hwnd, TIMER_PREVIEW_HIDE_ID);
                POINT cpt; GetCursorPos(&cpt);
                RECT prc = {}, wrc = {};
                if (g_previewHwnd) GetWindowRect(g_previewHwnd, &prc);
                GetWindowRect(hwnd, &wrc);
                if ((!g_previewHwnd || !PtInRect(&prc, cpt)) && !PtInRect(&wrc, cpt)) {
                    ClearPreviewThumbnails(); g_previewCards.clear(); if (g_previewHwnd) ShowWindow(g_previewHwnd, SW_HIDE);
                    g_hoverPreviewGroupKey = nullptr;
                }
            }
            return 0;

        case WM_APP_QUIT:
            PostQuitMessage(0);
            return 0;

        case WM_APP_RELOAD:
            UpdatePanelPosition(hwnd); UpdateDesktopVisualizerWindow(); RenderPanel(hwnd); RenderDesktopVisualizer(g_visHwnd);
            if (IsWindowVisible(g_settingsHwnd)) RenderSettingsWindow(g_settingsHwnd);
            return 0;

        case WM_MOUSEMOVE: {
            g_mousePos = {(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam)};
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme); g_trackingMouse = true;
            }
            if (g_dragPinIdx >= 0 && g_dragPinIdx < (int)g_pinnedApps.size()) {
                if (!g_isDraggingPin && std::abs(g_mousePos.x - g_dragStartX) > 6) { g_isDraggingPin = true; SetCapture(hwnd); }
                if (g_isDraggingPin) {
                    for (size_t i = 0; i < g_pinnedApps.size(); ++i) {
                        if ((int)i != g_dragPinIdx && g_mousePos.x >= g_pinnedApps[i].hitRect.left && g_mousePos.x <= g_pinnedApps[i].hitRect.right) {
                            std::swap(g_pinnedApps[g_dragPinIdx], g_pinnedApps[i]);
                            g_dragPinIdx = (int)i;
                            break;
                        }
                    }
                }
            }
            g_startHover = PtInRect(&g_startBtnRect, g_mousePos) != FALSE;
            HWND newGroupKey = nullptr; RECT targetRect = {0};
            std::vector<HWND> groupHwnds;
            if (!g_isDraggingPin) {
                for (const auto& item : g_windowItems) {
                    if (item.hitRect.right > item.hitRect.left && PtInRect(&item.hitRect, g_mousePos)) {
                        newGroupKey = item.hwnd; targetRect = item.hitRect;
                        groupHwnds = g_cfg.combinePinnedAndOpen ? FindAllWindowsForExe(item.exePath) : std::vector<HWND>{item.hwnd};
                        break;
                    }
                }
                if (!newGroupKey && g_cfg.combinePinnedAndOpen) {
                    for (const auto& p : g_pinnedApps) {
                        if (PtInRect(&p.hitRect, g_mousePos)) {
                            auto idxs = FindAllWindowsForPinned(p);
                            if (!idxs.empty()) {
                                newGroupKey = g_windowItems[idxs[0]].hwnd; targetRect = p.hitRect;
                                for (int wi : idxs) groupHwnds.push_back(g_windowItems[wi].hwnd);
                            }
                            break;
                        }
                    }
                }
            }
            if (newGroupKey) KillTimer(hwnd, TIMER_PREVIEW_HIDE_ID);
            if (newGroupKey != g_hoverPreviewGroupKey) {
                if (newGroupKey && g_previewHwnd && !groupHwnds.empty()) {
                    g_hoverPreviewGroupKey = newGroupKey;
                    ClearPreviewThumbnails(); g_previewCards.clear();
                    for (size_t i = 0; i < groupHwnds.size() && i < 4; ++i) g_previewCards.push_back({groupHwnds[i]});
                    int pw = 6 + (int)g_previewCards.size() * 230, ph = 154;
                    int sw = GetSystemMetrics(SM_CXSCREEN);
                    RECT prc = {}; GetWindowRect(hwnd, &prc);
                    int px = std::clamp((int)(prc.left + (targetRect.left + targetRect.right) / 2 - pw / 2), 6, sw - pw - 6);
                    int py = g_cfg.panelTop ? (prc.bottom + 2) : (prc.top - ph - 2);
                    SetWindowPos(g_previewHwnd, HWND_TOPMOST, px, py, pw, ph, SWP_NOACTIVATE | SWP_SHOWWINDOW);
                    RenderPreviewPopup(g_previewHwnd);
                } else if (g_previewHwnd && IsWindowVisible(g_previewHwnd)) {
                    SetTimer(hwnd, TIMER_PREVIEW_HIDE_ID, 220, nullptr);
                }
            }
            RenderPanel(hwnd);
            return 0;
        }
        case WM_MOUSELEAVE:
            g_trackingMouse = false; g_mousePos = {-100, -100};
            g_startHover = false; g_startPressed = false;
            if (g_previewHwnd && IsWindowVisible(g_previewHwnd)) SetTimer(hwnd, TIMER_PREVIEW_HIDE_ID, 220, nullptr);
            RenderPanel(hwnd);
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt = {LOWORD(lParam), HIWORD(lParam)};
            g_dragPinIdx = -1; g_isDraggingPin = false;
            if (PtInRect(&g_startBtnRect, pt)) { g_startPressed = true; RenderPanel(hwnd); }
            else {
                for (size_t i = 0; i < g_pinnedApps.size(); ++i) {
                    if (PtInRect(&g_pinnedApps[i].hitRect, pt)) { g_dragPinIdx = (int)i; g_dragStartX = pt.x; break; }
                }
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            if (g_previewHwnd && IsWindowVisible(g_previewHwnd)) { ClearPreviewThumbnails(); g_previewCards.clear(); g_hoverPreviewGroupKey = nullptr; ShowWindow(g_previewHwnd, SW_HIDE); }
            POINT pt = {LOWORD(lParam), HIWORD(lParam)};
            if (PtInRect(&g_startBtnRect, pt)) { ShowWinXMenu(g_startBtnRect.left); return 0; }
            for (const auto& item : g_windowItems) if (PtInRect(&item.hitRect, pt)) { ShowWindowContextMenu(hwnd, item); return 0; }
            for (size_t i = 0; i < g_pinnedApps.size(); ++i) if (PtInRect(&g_pinnedApps[i].hitRect, pt)) { ShowPinnedContextMenu(hwnd, i); return 0; }
            for (const auto& ta : g_trayApps) if (ta.hitRect.right > ta.hitRect.left && PtInRect(&ta.hitRect, pt)) { if (ToLowerStr(ta.name).find(L"steam") != std::wstring::npos) ShowSteamContextMenu(hwnd); else ShowTrayGenericContextMenu(hwnd, ta); return 0; }
            ShowPanelContextMenu(hwnd);
            return 0;
        }

        case WM_LBUTTONUP: {
            g_startPressed = false;
            if (g_previewHwnd && IsWindowVisible(g_previewHwnd)) { ClearPreviewThumbnails(); g_previewCards.clear(); g_hoverPreviewGroupKey = nullptr; ShowWindow(g_previewHwnd, SW_HIDE); }
            if (g_isDraggingPin) { g_isDraggingPin = false; g_dragPinIdx = -1; ReleaseCapture(); SavePinnedAppsToIni(); RenderPanel(hwnd); return 0; }
            g_dragPinIdx = -1;
            POINT pt = {LOWORD(lParam), HIWORD(lParam)};
            if (PtInRect(&g_startBtnRect, pt)) {
                g_startSearchQuery.clear(); UpdateFilteredApps();
                TogglePopupWindow(g_startMenuHwnd, 485, 360, g_startBtnRect.left, RenderStartMenu);
            } else if (PtInRect(&g_settingsBtnRect, pt)) {
                TogglePopupWindow(g_settingsHwnd, 660, 495, g_settingsBtnRect.left, RenderSettingsWindow);
            } else if (PtInRect(&g_visBtnRect, pt)) {
                g_settingsTab = 8;
                TogglePopupWindow(g_settingsHwnd, 660, 495, std::max(42, (int)g_visBtnRect.left - 300), RenderSettingsWindow);
            } else if (PtInRect(&g_monBtnRect, pt)) {
                TogglePopupWindow(g_monHwnd, 380, 276, g_monBtnRect.left - 100, RenderMonitor);
            } else if (PtInRect(&g_clockBtnRect, pt)) {
                SYSTEMTIME st; GetLocalTime(&st); g_calYear = st.wYear; g_calMonth = st.wMonth;
                TogglePopupWindow(g_calendarHwnd, 250, 245, g_clockBtnRect.right - 250, RenderCalendar);
            } else if (PtInRect(&g_quickBtnRect, pt)) {
                TogglePopupWindow(g_quickHwnd, 320, 410, g_quickBtnRect.left - 160, RenderQuickSettings);
            } else if (PtInRect(&g_langBtnRect, pt)) {
                keybd_event(VK_MENU, 0, 0, 0); keybd_event(VK_SHIFT, 0, 0, 0);
                keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
                RenderPanel(hwnd);
            } else if ([&]() { for (const auto& ta : g_trayApps) if (ta.hitRect.right > ta.hitRect.left && PtInRect(&ta.hitRect, pt)) { OpenTrayAppSmart(ta); return true; } return false; }()) {
            } else if (PtInRect(&g_trayBtnRect, pt)) {
                RefreshTrayApps();
                int tc = std::max(1, std::min(12, (int)g_trayApps.size()));
                int tCols = std::min(4, tc), tRows = (tc + 3) / 4;
                int tw = g_cfg.compactTray ? (12 + tCols * 30 - 4) : 296;
                int th = g_cfg.compactTray ? (12 + tRows * 30 - 4) : 290;
                TogglePopupWindow(g_trayHwnd, tw, th, g_trayBtnRect.left - (tw / 2) + 12, RenderTrayPopup);
            } else if (PtInRect(&g_notifBtnRect, pt)) {
                TogglePopupWindow(g_notifHwnd, 300, 275, g_notifBtnRect.right - 300, RenderNotifPopup);
            } else if (PtInRect(&g_peekBtnRect, pt)) {
                keybd_event(VK_LWIN, 0, 0, 0); keybd_event('D', 0, 0, 0);
                keybd_event('D', 0, KEYEVENTF_KEYUP, 0); keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0);
            } else {
                if (g_isDraggingPin) { g_isDraggingPin = false; g_dragPinIdx = -1; ReleaseCapture(); SavePinnedAppsToIni(); RenderPanel(hwnd); return 0; }
                g_dragPinIdx = -1;
                for (const auto& p : g_pinnedApps) {
                    if (PtInRect(&p.hitRect, pt)) {
                        if (g_cfg.combinePinnedAndOpen) {
                            int wIdx = FindOpenWindowForPinned(p);
                            if (wIdx >= 0) {
                                auto& item = g_windowItems[wIdx];
                                if (item.isActive) ShowWindow(item.hwnd, SW_MINIMIZE);
                                else { SwitchToThisWindow(item.hwnd, TRUE); }
                                RenderPanel(hwnd); return 0;
                            }
                        }
                        if (ToLowerStr(p.name).find(L"discord") != std::wstring::npos) {
                            ShellExecuteW(nullptr, L"open", L"discord://", nullptr, nullptr, SW_SHOW);
                            return 0;
                        }
                        ShellExecuteW(nullptr, L"open", p.path.c_str(), nullptr, nullptr, SW_SHOW);
                        return 0;
                    }
                }
                for (const auto& item : g_windowItems) {
                    if (PtInRect(&item.hitRect, pt)) {
                        if (item.isActive) ShowWindow(item.hwnd, SW_MINIMIZE);
                        else { SwitchToThisWindow(item.hwnd, TRUE); }
                        RenderPanel(hwnd); break;
                    }
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void PanelThreadProc() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    GdiplusStartupInput gdiInput; ULONG_PTR gdiToken = 0; GdiplusStartup(&gdiToken, &gdiInput, nullptr);
    wchar_t un[64] = {}; DWORD unSz = 64; if (GetUserNameW(un, &unSz)) g_userName = un;
    LoadPinnedAppsFromIni(); LoadPinnedTrayAppsFromIni(); LoadAllStartMenuApps(); RefreshTrayApps();
    PushNotification(L"Панель v15.1 активна", L"Доступны пресеты стилей, новые темы и фикс иконок");

    WNDCLASSEXW wc = {sizeof(wc)}; wc.lpfnWndProc = PanelWndProc; wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"CustomPanelProClass"; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassExW(&wc);

    WNDCLASSEXW pwc = {sizeof(pwc)}; pwc.lpfnWndProc = PopupWndProc; pwc.hInstance = GetModuleHandleW(nullptr);
    pwc.lpszClassName = L"CustomPanelPopupClass"; pwc.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassExW(&pwc);

    g_panelHwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"CustomPanelPro", WS_POPUP, 0, 0, 100, g_cfg.panelHeight, nullptr, nullptr, wc.hInstance, nullptr);

    auto mkPop = [&](const wchar_t* name) {
        return CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, pwc.lpszClassName, name, WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, pwc.hInstance, nullptr);
    };
    g_startMenuHwnd = mkPop(L"Start"); g_monHwnd = mkPop(L"Monitor"); g_calendarHwnd = mkPop(L"Calendar");
    g_settingsHwnd  = mkPop(L"Settings"); g_trayHwnd = mkPop(L"Tray"); g_notifHwnd = mkPop(L"Notif"); g_quickHwnd = mkPop(L"Quick");
    g_ctxMenuHwnd = mkPop(L"CtxMenu");
    WNDCLASSEXW vwc = {sizeof(vwc)}; vwc.lpfnWndProc = DesktopVisWndProc; vwc.hInstance = wc.hInstance;
    vwc.lpszClassName = L"CustomPanelVisOverlayClass"; vwc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL); RegisterClassExW(&vwc);
    g_visHwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
        vwc.lpszClassName, L"CustomPanelVis", WS_POPUP, 0, 0, 460, 150, nullptr, nullptr, wc.hInstance, nullptr);
    g_previewHwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, pwc.lpszClassName, L"Preview", WS_POPUP, 0, 0, 236, 158, nullptr, nullptr, pwc.hInstance, nullptr);
    { int cp = 2; DwmSetWindowAttribute(g_previewHwnd, 33, &cp, sizeof(cp)); }

    UpdatePanelPosition(g_panelHwnd);
    UpdateDesktopVisualizerWindow();
    if (g_cfg.hideNativeTaskbar) SetNativeTaskbarVisibility(false);
    UpdateSystemStats(); RenderPanel(g_panelHwnd);
    SetTimer(g_panelHwnd, TIMER_REFRESH_ID, 1000, nullptr);
    SetTimer(g_panelHwnd, TIMER_VIS_ID, 40, nullptr);

    MSG msg;
    while (g_running && GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

    KillTimer(g_panelHwnd, TIMER_REFRESH_ID);
    KillTimer(g_panelHwnd, TIMER_VIS_ID);
    ReleaseAudioMeter();
    ClearAudioSessions(); ClearCtxItems(); ClearPreviewThumbnails(); for (auto& w : g_windowItems) if (w.ownsIcon && w.hIcon) DestroyIcon(w.hIcon);
    for (HWND h : {g_startMenuHwnd, g_monHwnd, g_calendarHwnd, g_settingsHwnd, g_trayHwnd, g_notifHwnd, g_quickHwnd, g_previewHwnd, g_ctxMenuHwnd, g_visHwnd, g_panelHwnd}) if (h) DestroyWindow(h);
    for (auto& p : g_pinnedApps) if (p.hIcon) DestroyIcon(p.hIcon);
    for (auto& a : g_allApps) if (a.hIcon) DestroyIcon(a.hIcon);
    for (auto& t : g_trayApps) if (t.hIcon) DestroyIcon(t.hIcon);
    UnregisterClassW(wc.lpszClassName, wc.hInstance); UnregisterClassW(pwc.lpszClassName, pwc.hInstance); UnregisterClassW(vwc.lpszClassName, wc.hInstance);
    SetNativeTaskbarVisibility(true); GdiplusShutdown(gdiToken); CoUninitialize();
}

BOOL Wh_ModInit() {
    LoadSettings(true);
    g_running = true;
    g_uiThread = std::thread(PanelThreadProc);
    return TRUE;
}

void Wh_ModUninit() {
    g_running = false;
    if (g_panelHwnd) PostMessageW(g_panelHwnd, WM_APP_QUIT, 0, 0);
    if (g_uiThread.joinable()) g_uiThread.join();
}

void Wh_ModSettingsChanged() {
    LoadSettings(false);
    SaveGuiConfigToIni();
    if (g_panelHwnd) {
        SetNativeTaskbarVisibility(!g_cfg.hideNativeTaskbar);
        PostMessageW(g_panelHwnd, WM_APP_RELOAD, 0, 0);
    }
}