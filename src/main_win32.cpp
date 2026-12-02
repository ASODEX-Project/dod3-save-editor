/*
 * dod3-save-editor -- Copyright (c) 2026 dod3-save-editor contributors. MIT License.
 *
 * main_win32.cpp -- the Windows program: a Win32 window, Direct3D 11, the
 * native file dialogs and drag and drop around the ImGui editor panel.
 */
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include "ui_editor.h"
#include "ui_theme.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

namespace fs = std::filesystem;

namespace {

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapchain = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
UINT g_resize_w = 0, g_resize_h = 0;
bool g_occluded = false;
HWND g_hwnd = nullptr;
dod3ui::SaveEditor* g_editor = nullptr;
float g_pending_dpi = 0.0f;

std::wstring widen(const std::string& s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

void create_rtv()
{
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(g_swapchain->GetBuffer(0, IID_PPV_ARGS(&back))) && back) {
        g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
        back->Release();
    }
}

void destroy_rtv()
{
    if (g_rtv) {
        g_rtv->Release();
        g_rtv = nullptr;
    }
}

bool create_device(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
                                               &sd, &g_swapchain, &g_device, &got, &g_context);
    if (hr == DXGI_ERROR_UNSUPPORTED)   /* no GPU driver: the software rasteriser */
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd,
                                           &g_swapchain, &g_device, &got, &g_context);
    if (FAILED(hr)) return false;
    create_rtv();
    return true;
}

void destroy_device()
{
    destroy_rtv();
    if (g_swapchain) g_swapchain->Release();
    if (g_context) g_context->Release();
    if (g_device) g_device->Release();
    g_swapchain = nullptr;
    g_context = nullptr;
    g_device = nullptr;
}

void dark_titlebar(HWND hwnd)
{
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    /* Windows 11: the caption in the window's own obsidian, ivory text */
    const COLORREF caption = RGB(14, 14, 18), text = RGB(234, 230, 225);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof caption);
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &text, sizeof text);
}

const wchar_t kFilter[] = L"Drakengard 3 PAYLOAD\0PAYLOAD;*.PAYLOAD;*.bin;*.dat\0All files (*.*)\0*.*\0";

fs::path pick_open()
{
    wchar_t buf[MAX_PATH * 4] = L"";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = kFilter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = (DWORD)(sizeof buf / sizeof buf[0]);
    ofn.lpstrTitle = g_editor && g_editor->lang() == dod3ui::Lang::Ru ? L"Открыть PAYLOAD" : L"Open PAYLOAD";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&ofn) ? fs::path(buf) : fs::path();
}

fs::path pick_save(const fs::path& suggested)
{
    wchar_t buf[MAX_PATH * 4] = L"";
    const std::wstring name = suggested.filename().wstring();
    wcsncpy(buf, name.c_str(), sizeof buf / sizeof buf[0] - 1);
    const std::wstring dir = suggested.parent_path().wstring();
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = kFilter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = (DWORD)(sizeof buf / sizeof buf[0]);
    ofn.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
    ofn.lpstrTitle = g_editor && g_editor->lang() == dod3ui::Lang::Ru ? L"Сохранить PAYLOAD как" : L"Save PAYLOAD as";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
    return GetSaveFileNameW(&ofn) ? fs::path(buf) : fs::path();
}

/* Drag and drop through OLE, so the drop zone can light up while a file is
 * dragged over the window (WM_DROPFILES only reports the drop itself). */
class DropTarget final : public IDropTarget {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override
    {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IDropTarget)) {
            *out = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const LONG n = InterlockedDecrement(&refs_);
        if (!n) delete this;
        return (ULONG)n;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL, DWORD* effect) override
    {
        FORMATETC fmt = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        accept_ = data && data->QueryGetData(&fmt) == S_OK;
        *effect = accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        if (g_editor) g_editor->set_drag_over(accept_);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* effect) override
    {
        *effect = accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override
    {
        if (g_editor) g_editor->set_drag_over(false);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL, DWORD* effect) override
    {
        if (g_editor) g_editor->set_drag_over(false);
        *effect = DROPEFFECT_NONE;
        FORMATETC fmt = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM med = {};
        if (!accept_ || !data || FAILED(data->GetData(&fmt, &med))) return S_OK;
        if (HDROP drop = (HDROP)GlobalLock(med.hGlobal)) {
            const UINT n = DragQueryFileW(drop, 0, nullptr, 0);
            if (n) {
                std::wstring path((size_t)n + 1, L'\0');
                DragQueryFileW(drop, 0, path.data(), n + 1);
                path.resize(n);
                if (g_editor) g_editor->open(fs::path(path));
                *effect = DROPEFFECT_COPY;
            }
            GlobalUnlock(med.hGlobal);
        }
        ReleaseStgMedium(&med);
        SetForegroundWindow(g_hwnd);
        return S_OK;
    }

private:
    LONG refs_ = 1;
    bool accept_ = false;
};

LRESULT WINAPI wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;
    switch (msg) {
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) return 0;
        g_resize_w = (UINT)LOWORD(lp);
        g_resize_h = (UINT)HIWORD(lp);
        return 0;
    case WM_GETMINMAXINFO: {
        auto* mmi = (MINMAXINFO*)lp;
        const float s = ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
        mmi->ptMinTrackSize.x = (LONG)(820 * s);
        mmi->ptMinTrackSize.y = (LONG)(560 * s);
        return 0;
    }
    case WM_DWMCOLORIZATIONCOLORCHANGED:
        if (g_editor) g_editor->on_system_accent_changed();
        break;
    case WM_SETTINGCHANGE:
        if (g_editor && lp && lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet") == 0) g_editor->on_system_accent_changed();
        break;
    case WM_DPICHANGED: {
        g_pending_dpi = (float)HIWORD(wp) / 96.0f;
        const RECT* r = (const RECT*)lp;
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        if (DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0) > 0) {
            const UINT n = DragQueryFileW(drop, 0, nullptr, 0);
            std::wstring path((size_t)n + 1, L'\0');
            DragQueryFileW(drop, 0, path.data(), n + 1);
            path.resize(n);
            if (g_editor) g_editor->open(fs::path(path));
        }
        DragFinish(drop);
        SetForegroundWindow(hwnd);
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_KEYMENU) return 0;   /* no Alt menu beep */
        break;
    case WM_CLOSE:
        if (g_editor) {
            g_editor->request_close();
            return 0;   /* the main loop quits once the editor agrees */
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}   // namespace

/* ---------------------------------------------------------------- accent, settings, links */

/* The Windows accent colour as 0xRRGGBB, or -1. AccentColor is stored as
 * 0xAABBGGRR; DwmGetColorizationColor (0xAARRGGBB) is the fallback. */
static long system_accent()
{
    DWORD v = 0, size = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr, &v,
                     &size) == ERROR_SUCCESS)
        return (long)(((v & 0xFF) << 16) | (v & 0xFF00) | ((v >> 16) & 0xFF));
    DWORD c = 0;
    BOOL opaque = FALSE;
    if (SUCCEEDED(DwmGetColorizationColor(&c, &opaque))) return (long)(c & 0xFFFFFF);
    size = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"ColorizationColor", RRF_RT_REG_DWORD, nullptr,
                     &v, &size) == ERROR_SUCCESS)
        return (long)(v & 0xFFFFFF);
    return -1;
}

/* settings.ini next to the program when one is already there (portable use),
 * otherwise %APPDATA%/dod3-save-editor/settings.ini */
static fs::path settings_path()
{
    wchar_t exe[MAX_PATH * 2] = {};
    if (GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof exe / sizeof exe[0]))) {
        const fs::path local = fs::path(exe).parent_path() / L"settings.ini";
        std::error_code ec;
        if (fs::exists(local, ec)) return local;
    }
    wchar_t* appdata = nullptr;
    fs::path p;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)) && appdata) {
        p = fs::path(appdata) / L"dod3-save-editor" / L"settings.ini";
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
    }
    CoTaskMemFree(appdata);
    return p;
}

/* where Zero's rescued edits go: %APPDATA%/dod3-save-editor/recovery (created when something is written) */
static fs::path recovery_dir()
{
    wchar_t* appdata = nullptr;
    fs::path p;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)) && appdata)
        p = fs::path(appdata) / L"dod3-save-editor" / L"recovery";
    CoTaskMemFree(appdata);
    return p;
}

static void open_url(const char* url)
{
    /* only our fixed https links reach this */
    if (std::strncmp(url, "https://", 8) != 0) return;
    const int n = MultiByteToWideChar(CP_UTF8, 0, url, -1, nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url, -1, w.data(), n);
    ShellExecuteW(g_hwnd, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show)
{
    ImGui_ImplWin32_EnableDpiAwareness();

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof wc;
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(14, 14, 18));
    wc.lpszClassName = L"Dod3SaveEditor";
    RegisterClassExW(&wc);

    /* size and centre the window on the monitor under the cursor */
    POINT cursor;
    GetCursorPos(&cursor);
    HMONITOR mon = MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);
    const float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(mon);
    const int work_w = mi.rcWork.right - mi.rcWork.left, work_h = mi.rcWork.bottom - mi.rcWork.top;
    const int w = std::min((int)(1120 * dpi), work_w - 40), h = std::min((int)(800 * dpi), work_h - 40);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Drakengard 3 Save Editor", WS_OVERLAPPEDWINDOW,
                             mi.rcWork.left + (work_w - w) / 2, mi.rcWork.top + (work_h - h) / 2, w, h, nullptr, nullptr,
                             inst, nullptr);
    if (!g_hwnd) return 1;
    dark_titlebar(g_hwnd);

    if (!create_device(g_hwnd)) {
        destroy_device();
        MessageBoxW(g_hwnd, L"Direct3D 11 could not be started.", L"Drakengard 3 Save Editor", MB_ICONERROR);
        return 1;
    }
    /* OLE drag and drop (with a drag-over highlight); plain WM_DROPFILES if that fails */
    const bool ole = SUCCEEDED(OleInitialize(nullptr));
    DropTarget* drop_target = new DropTarget();
    const bool ole_drop = ole && SUCCEEDED(RegisterDragDrop(g_hwnd, drop_target));
    if (!ole_drop) DragAcceptFiles(g_hwnd, TRUE);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;   /* nothing written next to the program */
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    dod3ui::theme::load_fonts();
    dod3ui::theme::apply_style(dpi);
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_device, g_context);

    dod3ui::EditorHost host;
    host.pick_open = pick_open;
    host.pick_save = pick_save;
    host.open_url = open_url;
    host.system_accent = system_accent;
    host.settings_path = settings_path();
    host.recovery_dir = recovery_dir();
    host.ui_language = []() -> uint16_t { return (uint16_t)GetUserDefaultUILanguage(); };
    host.close_button_hovered = []() -> bool {
        if (!g_hwnd) return false;
        POINT pt;
        if (!GetCursorPos(&pt)) return false;
        return SendMessageW(g_hwnd, WM_NCHITTEST, 0, MAKELPARAM((SHORT)pt.x, (SHORT)pt.y)) == HTCLOSE;
    };
    dod3ui::SaveEditor editor(host);
    {
        LARGE_INTEGER qpc;
        QueryPerformanceCounter(&qpc);
        editor.mascots().reseed((unsigned)(qpc.QuadPart ^ (qpc.QuadPart >> 32) ^ GetCurrentProcessId() * 2654435761u));
    }
    g_editor = &editor;

    /* a PAYLOAD dropped on the .exe, or given on the command line */
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argv) {
            if (argc > 1) editor.open(fs::path(argv[1]));
            LocalFree(argv);
        }
    }

    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    std::string title;
    bool done = false, shaking = false;
    RECT shake_base = {};
    while (!done) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
            if (m.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (editor.wants_quit()) {
            if (ole_drop) RevokeDragDrop(g_hwnd);
            DestroyWindow(g_hwnd);
            g_hwnd = nullptr;
            break;
        }
        if (g_occluded && g_swapchain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
            Sleep(10);
            continue;
        }
        g_occluded = false;
        if (g_resize_w && g_resize_h) {
            destroy_rtv();
            g_swapchain->ResizeBuffers(0, g_resize_w, g_resize_h, DXGI_FORMAT_UNKNOWN, 0);
            g_resize_w = g_resize_h = 0;
            create_rtv();
        }
        if (g_pending_dpi > 0.0f) {
            dod3ui::theme::apply_style(g_pending_dpi);
            g_pending_dpi = 0.0f;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        editor.draw_window();
        ImGui::Render();
        /* Zero's sword: the window shakes and the picture tears while the program "crashes" */
        {
            const double now = ImGui::GetTime();
            const ImVec2 sh = editor.mascots().window_shake(now);
            if ((sh.x != 0.0f || sh.y != 0.0f) && !IsZoomed(g_hwnd)) {
                if (!shaking) {
                    GetWindowRect(g_hwnd, &shake_base);
                    shaking = true;
                }
                SetWindowPos(g_hwnd, nullptr, shake_base.left + (int)sh.x, shake_base.top + (int)sh.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            } else if (shaking) {
                SetWindowPos(g_hwnd, nullptr, shake_base.left, shake_base.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                shaking = false;
            }
            editor.mascots().apply_glitch(ImGui::GetDrawData(), now);
        }

        const std::string t = editor.window_title();
        if (t != title) {
            title = t;
            SetWindowTextW(g_hwnd, widen(title).c_str());
        }

        const float clear[4] = { 14 / 255.0f, 14 / 255.0f, 18 / 255.0f, 1.0f };
        g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_context->ClearRenderTargetView(g_rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_occluded = g_swapchain->Present(1, 0) == DXGI_STATUS_OCCLUDED;
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    destroy_device();
    if (g_hwnd) {
        if (ole_drop) RevokeDragDrop(g_hwnd);
        DestroyWindow(g_hwnd);
    }
    g_editor = nullptr;
    drop_target->Release();
    if (ole) OleUninitialize();
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}
