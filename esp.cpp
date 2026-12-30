// language: C++, file: esp.cpp, target: Windows 11 x64, MSVC, CS2 (Source 2)
// Оффсеты: github.com/webaibtw/cs2-dumper (30.12.2026). VOLATILE — регенерировать после каждого патча.
// Внешний RPM-ридер, без инъекции и без драйвера.
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>

namespace off {
    // client.dll
    constexpr std::uintptr_t dwEntityList          = 0x2714590; // 40977808
    constexpr std::uintptr_t dwLocalPlayerPawn     = 0x255EAB8; // 39185080
    constexpr std::uintptr_t dwViewMatrix          = 0x25643D0; // 39207888
    // engine2.dll
    constexpr std::uintptr_t dwBuildNumber         = 0x6B2D18;

    // C_BaseEntity
    constexpr std::uintptr_t m_pGameSceneNode      = 0x330;
    constexpr std::uintptr_t m_iHealth             = 0x34C;
    constexpr std::uintptr_t m_lifeState           = 0x354;
    constexpr std::uintptr_t m_iTeamNum            = 0x3E7;
    // CGameSceneNode
    constexpr std::uintptr_t m_vecAbsOrigin        = 0xC8;
    constexpr std::uintptr_t m_bDormant            = 0x103;
    // C_BaseModelEntity
    constexpr std::uintptr_t m_vecViewOffset       = 0xF60;
    // CBasePlayerController / CCSPlayerController
    constexpr std::uintptr_t m_iszPlayerName       = 0x6FC;
    constexpr std::uintptr_t m_hPlayerPawn         = 0x92C;

    constexpr std::uintptr_t entity_stride         = 0x78;
}

struct Vec3 { float x, y, z; };
struct Vec2 { float x, y; };
struct Matrix4 { float m[4][4]; };
struct NameBuf { char data[128]; };

static HANDLE g_proc = nullptr;

template <typename T>
T Rpm(std::uintptr_t addr) {
    T val{};
    if (!ReadProcessMemory(g_proc, reinterpret_cast<LPCVOID>(addr), &val, sizeof(T), nullptr))
        return {};
    return val;
}

DWORD FindPid(const wchar_t* image) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (!_wcsicmp(pe.szExeFile, image)) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

std::uintptr_t ModuleBase(DWORD pid, const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{ sizeof(me) };
    std::uintptr_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (!_wcsicmp(me.szModule, name)) { base = reinterpret_cast<std::uintptr_t>(me.modBaseAddr); break; }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

// CS2 entity list: chunks of 512 slots, 0x78 stride
std::uintptr_t EntityFromIndex(std::uintptr_t list, int index) {
    const int slot = index & 0x7FFF;
    const std::uintptr_t chunk = Rpm<std::uintptr_t>(list + 0x10 + ((8 * slot) >> 9));
    if (!chunk) return 0;
    return Rpm<std::uintptr_t>(chunk + off::entity_stride * (slot & 0x1FF));
}

bool WorldToScreen(const Vec3& pos, const float mat[4][4], Vec2& out, int w, int h) {
    const float cw = mat[3][0] * pos.x + mat[3][1] * pos.y + mat[3][2] * pos.z + mat[3][3];
    if (cw <= 0.001f) return false;
    const float cx = mat[0][0] * pos.x + mat[0][1] * pos.y + mat[0][2] * pos.z + mat[0][3];
    const float cy = mat[1][0] * pos.x + mat[1][1] * pos.y + mat[1][2] * pos.z + mat[1][3];
    out.x = (w * 0.5f) * (1.0f + cx / cw);
    out.y = (h * 0.5f) * (1.0f - cy / cw);
    return out.x >= -200.f && out.x <= w + 200.f && out.y >= -200.f && out.y <= h + 200.f;
}

std::string ReadName(std::uintptr_t controller) {
    const NameBuf raw = Rpm<NameBuf>(controller + off::m_iszPlayerName);
    const char* p = raw.data;
    return std::string(p, strnlen(p, sizeof(raw.data) - 1));
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    const DWORD pid = FindPid(L"cs2.exe");
    if (!pid) return 1;
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    const std::uintptr_t client = ModuleBase(pid, L"client.dll");
    const std::uintptr_t engine = ModuleBase(pid, L"engine2.dll");
    if (!g_proc || !client || !engine) { if (g_proc) CloseHandle(g_proc); return 2; }

    (void)Rpm<std::int32_t>(engine + off::dwBuildNumber);

    const int W = GetSystemMetrics(SM_CXSCREEN);
    const int H = GetSystemMetrics(SM_CYSCREEN);

    wchar_t cls[64];
    std::swprintf(cls, 64, L"dw_%llx_%lx",
                  (unsigned long long)(GetTickCount64() ^ 0x9E3779B97F4A7C15ull),
                  (unsigned long)GetCurrentProcessId());

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = cls;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        cls, L"", WS_POPUP, 0, 0, W, H,
        nullptr, nullptr, inst, nullptr);
    if (!hwnd) { CloseHandle(g_proc); return 3; }

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hbmp = CreateDIBSection(hdcScreen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP oldBmp = (HBITMAP)SelectObject(hdcMem, hbmp);

    HFONT font = CreateFontA(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                             DEFAULT_PITCH | FF_SWISS, "Consolas");
    HFONT oldFont = (HFONT)SelectObject(hdcMem, font);
    HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
    HBRUSH barBg = CreateSolidBrush(RGB(28, 28, 28));
    HBRUSH barFg = CreateSolidBrush(RGB(40, 220, 90));
    HBRUSH nullBrush = (HBRUSH)GetStockObject(NULL_BRUSH);

    POINT pt{ 0, 0 }, src{ 0, 0 };
    SIZE sz{ W, H };
    BLENDFUNCTION blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

    while (true) {
        if (GetAsyncKeyState(VK_END) & 0x8000) break;
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        // черный == color key -> прозрачный
        FillRect(hdcMem, nullptr, black);

        const std::uintptr_t list = Rpm<std::uintptr_t>(client + off::dwEntityList);
        const std::uintptr_t localPawn = Rpm<std::uintptr_t>(client + off::dwLocalPlayerPawn);
        if (!list || !localPawn) { Sleep(16); continue; }

        const std::uint8_t localTeam = Rpm<std::uint8_t>(localPawn + off::m_iTeamNum);
        const Matrix4 viewMat = Rpm<Matrix4>(client + off::dwViewMatrix);

        SetBkMode(hdcMem, TRANSPARENT);
        SetTextColor(hdcMem, RGB(235, 235, 235));

        for (int i = 1; i <= 64; ++i) {
            const std::uintptr_t controller = EntityFromIndex(list, i);
            if (!controller) continue;

            const int pawnHandle = Rpm<std::int32_t>(controller + off::m_hPlayerPawn);
            if ((pawnHandle & 0x7FFF) == 0) continue;
            const std::uintptr_t pawn = EntityFromIndex(list, pawnHandle & 0x7FFF);
            if (!pawn || pawn == localPawn) continue;

            const int hp = Rpm<std::int32_t>(pawn + off::m_iHealth);
            const std::uint8_t life = Rpm<std::uint8_t>(pawn + off::m_lifeState);
            const std::uint8_t team = Rpm<std::uint8_t>(pawn + off::m_iTeamNum);
            if (hp <= 0 || life != 0) continue;

            const std::uintptr_t node = Rpm<std::uintptr_t>(pawn + off::m_pGameSceneNode);
            if (!node || Rpm<bool>(node + off::m_bDormant)) continue;

            const Vec3 feet = Rpm<Vec3>(node + off::m_vecAbsOrigin);
            Vec3 view = Rpm<Vec3>(pawn + off::m_vecViewOffset);
            if (!(view.z > 20.f && view.z < 110.f)) view = { 0.f, 0.f, 64.f };
            const Vec3 head{ feet.x, feet.y, feet.z + view.z };

            Vec2 sFeet, sHead;
            if (!WorldToScreen(feet, viewMat.m, sFeet, W, H) ||
                !WorldToScreen(head, viewMat.m, sHead, W, H)) continue;

            const float height = std::fabs(sFeet.y - sHead.y);
            if (height < 8.f || height > H * 2.f) continue;
            const float width = height * 0.38f;
            const int left = (int)(sFeet.x - width * 0.5f);
            const int right = (int)(sFeet.x + width * 0.5f);
            const int top = (int)sHead.y;
            const int bottom = (int)sFeet.y;

            const COLORREF col = (team == localTeam) ? RGB(60, 150, 255) : RGB(255, 60, 60);
            HPEN pen = CreatePen(PS_SOLID, 1, col);
            HPEN oldPen = (HPEN)SelectObject(hdcMem, pen);
            SelectObject(hdcMem, nullBrush);
            Rectangle(hdcMem, left, top, right, bottom);

            const int r = 3;
            Ellipse(hdcMem, (int)sHead.x - r, (int)sHead.y - r, (int)sHead.x + r, (int)sHead.y + r);
            SelectObject(hdcMem, oldPen);
            DeleteObject(pen);

            const int barTop = top - 7;
            RECT bar{ left, barTop, right, barTop + 4 };
            FillRect(hdcMem, &bar, barBg);
            const int filled = left + (int)((right - left) * (hp > 100 ? 100 : hp) / 100.f);
            if (filled > left) {
                RECT hpRect{ left, barTop, filled, barTop + 4 };
                FillRect(hdcMem, &hpRect, barFg);
            }

            const std::string name = ReadName(controller);
            char label[192];
            std::snprintf(label, sizeof(label), "%s  %d", name.c_str(), hp);
            TextOutA(hdcMem, left, barTop - 17, label, (int)std::strlen(label));
        }

        UpdateLayeredWindow(hwnd, hdcScreen, &pt, &sz, hdcMem, &src, RGB(0, 0, 0), &blend, ULW_COLORKEY);
        Sleep(5 + (int)(GetTickCount64() & 7)); // джиттер интервала
    }

done:
    SelectObject(hdcMem, oldFont);
    SelectObject(hdcMem, oldBmp);
    DeleteObject(font);
    DeleteObject(black);
    DeleteObject(barBg);
    DeleteObject(barFg);
    DeleteObject(hbmp);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);
    CloseHandle(g_proc);
    return 0;
}
