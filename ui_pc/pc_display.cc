/**
 * @file pc_display.cc
 * @author H-000-H
 * @brief PC 后端: Win32 窗口贴图 / Linux 离屏出图; 都能存 BMP 截图
 * @note  接口说明见 pc_display.h, 本文件只留实现要点。
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "pc_display.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

#ifdef _WIN32
#define UNICODE
#define _UNICODE
#include <windows.h>

#include "pc_input.h"
#else
#include <chrono>
#include <thread>
#endif

namespace
{
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 32bpp, 每像素 0x00RRGGBB; 静态存储, 零堆
std::uint32_t  g_pixels_storage[static_cast<std::size_t>(kPcPanelWidth) * kPcPanelHeight];
std::uint32_t* g_pixels = nullptr;
bool           g_quit = false;
void (*g_frame_hook)(void) = nullptr;
bool g_hook_called = false;

#ifdef _WIN32
const wchar_t* const kClassName = L"PcUiPanelWindow";

HWND    g_hwnd = nullptr;
HDC     g_mem_dc = nullptr;
HBITMAP g_bitmap = nullptr;
bool    g_mouse_down = false;

// 窗口消息: 鼠标事件转成 LVGL 采样源状态; ESC / 关窗置退出标志
LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch(msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC         dc = BeginPaint(hwnd, &ps);
        BitBlt(dc, 0, 0, kPcPanelWidth, kPcPanelHeight, g_mem_dc, 0, 0, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE:
        pc_input_mouse_update(static_cast<int>(static_cast<short>(LOWORD(lp))),
                              static_cast<int>(static_cast<short>(HIWORD(lp))), g_mouse_down);
        return 0;
    case WM_LBUTTONDOWN:
        g_mouse_down = true;
        SetCapture(hwnd);
        pc_input_mouse_update(static_cast<int>(static_cast<short>(LOWORD(lp))),
                              static_cast<int>(static_cast<short>(HIWORD(lp))), true);
        return 0;
    case WM_LBUTTONUP:
        g_mouse_down = false;
        ReleaseCapture();
        pc_input_mouse_update(static_cast<int>(static_cast<short>(LOWORD(lp))),
                              static_cast<int>(static_cast<short>(HIWORD(lp))), false);
        return 0;
    case WM_KEYDOWN:
        if(wp == VK_ESCAPE)
            g_quit = true;
        return 0;
    case WM_CLOSE:
    case WM_DESTROY:
        g_quit = true;
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void platform_invalidate(int x, int y, int w, int h)
{
    if(!g_quit)
    {
        RECT dirty{x, y, x + w, y + h};
        InvalidateRect(g_hwnd, &dirty, FALSE);
    }
}
#else
void platform_invalidate(int, int, int, int) {}
#endif

#pragma pack(push, 1)
struct BmpFileHeader
{
    std::uint16_t type;
    std::uint32_t size;
    std::uint16_t reserved1;
    std::uint16_t reserved2;
    std::uint32_t off_bits;
};
struct BmpInfoHeader
{
    std::uint32_t size;
    std::int32_t  width;
    std::int32_t  height;
    std::uint16_t planes;
    std::uint16_t bit_count;
    std::uint32_t compression;
    std::uint32_t image_size;
    std::int32_t  x_ppm;
    std::int32_t  y_ppm;
    std::uint32_t used;
    std::uint32_t important;
};
#pragma pack(pop)

// 存 32bpp BMP; 行序自底向上
void store_bmp(const char* path)
{
    std::FILE* fp = std::fopen(path, "wb");
    if(fp == nullptr)
    {
        std::printf("[pc_display] 存图失败: %s\n", path);
        return;
    }

    const std::uint32_t img_bytes = static_cast<std::uint32_t>(kPcPanelWidth) * kPcPanelHeight * 4U;
    BmpFileHeader file_hdr{};
    BmpInfoHeader info_hdr{};
    file_hdr.type = 0x4D42U; // "BM"
    file_hdr.size = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader) + img_bytes;
    file_hdr.off_bits = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader);
    info_hdr.size = sizeof(BmpInfoHeader);
    info_hdr.width = kPcPanelWidth;
    info_hdr.height = kPcPanelHeight;
    info_hdr.planes = 1U;
    info_hdr.bit_count = 32U;

    std::fwrite(&file_hdr, sizeof(file_hdr), 1U, fp);
    std::fwrite(&info_hdr, sizeof(info_hdr), 1U, fp);
    for(int y = kPcPanelHeight - 1; y >= 0; --y)
    {
        std::fwrite(g_pixels + (static_cast<std::size_t>(y) * kPcPanelWidth), sizeof(std::uint32_t),
                    static_cast<std::size_t>(kPcPanelWidth), fp);
    }
    std::fclose(fp);
    std::printf("[pc_display] 已存截图: %s\n", path);
}
} // namespace

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
void pc_display_set_first_frame_hook(void (*hook)(void))
{
    g_frame_hook = hook;
}

void pc_display_open(bool hidden)
{
    if(g_pixels != nullptr)
        return;

#ifdef _WIN32
    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    RECT rect{0, 0, kPcPanelWidth, kPcPanelHeight};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowExW(0, kClassName, L"ui_logic (PC)", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    if(g_hwnd == nullptr)
    {
        std::printf("[pc_display] CreateWindow 失败: %lu\n", GetLastError());
        return;
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = kPcPanelWidth;
    bi.bmiHeader.biHeight = -kPcPanelHeight;
    bi.bmiHeader.biPlanes = 1U;
    bi.bmiHeader.biBitCount = 32U;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    g_mem_dc = CreateCompatibleDC(screen);
    g_bitmap = CreateDIBSection(g_mem_dc, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&g_pixels), nullptr, 0U);
    ReleaseDC(nullptr, screen);

    if((g_mem_dc == nullptr) || (g_bitmap == nullptr) || (g_pixels == nullptr))
    {
        std::printf("[pc_display] DIB 创建失败\n");
        return;
    }
    SelectObject(g_mem_dc, g_bitmap);

    if(!hidden)
    {
        ShowWindow(g_hwnd, SW_SHOW);
        UpdateWindow(g_hwnd);
    }
    std::printf("[pc_display] 窗口就绪 %dx%d hwnd=0x%p%s\n", kPcPanelWidth, kPcPanelHeight,
                static_cast<void*>(g_hwnd), hidden ? " (隐藏)" : "");
#else
    g_pixels = g_pixels_storage;
    std::printf("[pc_display] 离屏就绪 %dx%d (无窗口, --ms 到时退出)\n", kPcPanelWidth, kPcPanelHeight);
    (void)hidden;
#endif
}

void pc_display_blit(int x, int y, int w, int h, const std::uint16_t* px, bool byte_swapped)
{
    if((g_pixels == nullptr) || (px == nullptr) || (w <= 0) || (h <= 0))
        return;

    for(int row = 0; row < h; ++row)
    {
        const int dy = y + row;
        if((dy < 0) || (dy >= kPcPanelHeight))
            continue;
        for(int col = 0; col < w; ++col)
        {
            const int dx = x + col;
            if((dx < 0) || (dx >= kPcPanelWidth))
                continue;

            const std::size_t i = static_cast<std::size_t>(row) * w + col;
            const std::uint8_t b0 = reinterpret_cast<const std::uint8_t*>(px)[i * 2U];
            const std::uint8_t b1 = reinterpret_cast<const std::uint8_t*>(px)[i * 2U + 1U];
            // RGB565_SWAPPED: 面板要高字节在前, 这里还原成 RGB565 数值
            const std::uint16_t v = byte_swapped ? static_cast<std::uint16_t>((b0 << 8) | b1)
                                                 : static_cast<std::uint16_t>((b1 << 8) | b0);
            const std::uint32_t r5 = (v >> 11) & 0x1FU;
            const std::uint32_t g6 = (v >> 5) & 0x3FU;
            const std::uint32_t b5 = v & 0x1FU;
            const std::uint32_t r8 = (r5 << 3) | (r5 >> 2);
            const std::uint32_t g8 = (g6 << 2) | (g6 >> 4);
            const std::uint32_t b8 = (b5 << 3) | (b5 >> 2);

            g_pixels[static_cast<std::size_t>(dy) * kPcPanelWidth + dx] = (r8 << 16) | (g8 << 8) | b8;
        }
    }

    if(!g_hook_called && (g_frame_hook != nullptr))
    {
        g_hook_called = true;
        g_frame_hook();
    }

    platform_invalidate(x, y, w, h);
}

void pc_display_pump(std::uint32_t run_ms, const char* bmp_path)
{
#ifdef _WIN32
    const DWORD start = GetTickCount();

    while(!g_quit)
    {
        MSG msg;
        while(PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            if(msg.message == WM_QUIT)
            {
                g_quit = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(g_quit)
            break;
        if((run_ms > 0U) && ((GetTickCount() - start) >= run_ms))
            break;
        Sleep(5U);
    }
#else
    const auto start = std::chrono::steady_clock::now();
    while(!g_quit)
    {
        if(run_ms > 0U)
        {
            const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                        std::chrono::steady_clock::now() - start).count();
            if(elapsed_ms >= static_cast<long long>(run_ms))
                break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
#endif

    if((bmp_path != nullptr) && (g_pixels != nullptr))
        store_bmp(bmp_path);
}

void pc_display_close(void)
{
#ifdef _WIN32
    if(g_bitmap != nullptr)
    {
        DeleteObject(g_bitmap);
        g_bitmap = nullptr;
        g_pixels = nullptr;
    }
    if(g_mem_dc != nullptr)
    {
        DeleteDC(g_mem_dc);
        g_mem_dc = nullptr;
    }
    if(g_hwnd != nullptr)
    {
        if(GetCapture() == g_hwnd)
            ReleaseCapture();
        DestroyWindow(g_hwnd);
        g_hwnd = nullptr;
    }
#else
    g_pixels = nullptr;
#endif
}
