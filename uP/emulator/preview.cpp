#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "display_app.h"
#include "5x8_font.h"

namespace {
constexpr int width = 128;
constexpr int height = 64;
constexpr int initial_scale = 6;

class Screen : public ui::app::Canvas {
public:
    std::array<std::uint32_t, width * height> pixels{};

    void text(int x, int y, const char* label) override {
        const int glyph_width = font_5x8[0];
        for (; *label; ++label, x += glyph_width) {
            const int index = static_cast<unsigned char>(*label) - 32;
            if (index < 0 || 2 + (index + 1) * glyph_width > static_cast<int>(sizeof(font_5x8))) continue;
            for (int col = 0; col < glyph_width; ++col) {
                const auto bits = font_5x8[2 + index * glyph_width + col];
                for (int row = 0; row < 8; ++row)
                    if (bits & (1 << row)) light(x + col, y + row);
            }
        }
    }

    void line(int x, int y, int end_x, int end_y) override {
        const int dx = std::abs(end_x - x), dy = -std::abs(end_y - y);
        const int step_x = x < end_x ? 1 : -1, step_y = y < end_y ? 1 : -1;
        int error = dx + dy;
        for (;;) {
            light(x, y);
            if (x == end_x && y == end_y) break;
            const int twice_error = 2 * error;
            if (twice_error >= dy) { error += dy; x += step_x; }
            if (twice_error <= dx) { error += dx; y += step_y; }
        }
    }

private:
    void light(int x, int y) {
        if (x >= 0 && x < width && y >= 0 && y < height)
            pixels[y * width + x] = 0xffffff;
    }
};

ui::app::DisplayApp app;
Screen screen;

// Deterministic RALU example. CIN rises on sample 5 of each eight;
// reg_a changes from 3 to A on sample 6.
void advance_demo() {
    static std::uint16_t sequence = 0;
    ++sequence;
    const unsigned phase = (sequence - 1u) % 8;
    const unsigned a = phase < 5 ? 3 : 10;
    const unsigned b = phase / 2;
    const unsigned cin = phase >= 4 && phase <= 6;
    const unsigned sum = a + b + cin;
    const unsigned values[] = {1, phase / 4, cin, sum >> 4, phase, phase % 4,
                               b, phase, a, b, sum & 15, a & b, a | b, (a + b) & 15};
    constexpr unsigned widths[] = {1,1,1,1,4,2,2,3,4,4,4,4,4,4};
    packet::Packet packet{};
    packet.sequence_number = sequence;
    packet.signal_count = 14;
    for (uint8_t id = 0; id < packet.signal_count; ++id)
        packet.signals[id] = {id, static_cast<uint8_t>(widths[id]), values[id]};
    app.append(packet);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM key, LPARAM detail) {
    switch (message) {
    case WM_CREATE:
        for (int i = 0; i < 8; ++i) advance_demo();
        return SetTimer(window, 1, 500, nullptr) ? 0 : -1;
    case WM_TIMER:
        advance_demo();
        if (app.dirty()) InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN: {
        if (detail & (1L << 30)) return 0; // One press per key-down, like a board button.
        ui::Input input;
        switch (key) {
        case VK_RIGHT: input = ui::Input::Right; break;
        case VK_LEFT:  input = ui::Input::Left; break;
        case VK_UP:    input = ui::Input::Up; break;
        case VK_DOWN:  input = ui::Input::Down; break;
        default: return DefWindowProcW(window, message, key, detail);
        }
        app.handle_input(input);
        if (app.dirty()) InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        if (app.dirty()) {
            screen.pixels.fill(0);
            app.draw(screen);
        }
        RECT client{};
        GetClientRect(window, &client);
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        const int scale = std::max(1L, std::min(client.right / width, client.bottom / height));
        BITMAPINFO bitmap{};
        bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmap.bmiHeader.biWidth = width;
        bitmap.bmiHeader.biHeight = -height; // First buffer row is at the top.
        bitmap.bmiHeader.biPlanes = 1;
        bitmap.bmiHeader.biBitCount = 32;
        bitmap.bmiHeader.biCompression = BI_RGB;
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc, (client.right - width * scale) / 2, (client.bottom - height * scale) / 2,
                      width * scale, height * scale, 0, 0, width, height, screen.pixels.data(),
                      &bitmap, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, key, detail);
}
} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    SetProcessDPIAware();
    WNDCLASSW cls{};
    cls.style = CS_HREDRAW | CS_VREDRAW;
    cls.lpfnWndProc = window_proc;
    cls.hInstance = instance;
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    cls.lpszClassName = L"PldDisplayPreview";
    if (!RegisterClassW(&cls)) return 1;
    RECT bounds{0, 0, width * initial_scale, height * initial_scale};
    AdjustWindowRect(&bounds, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindowW(cls.lpszClassName, L"DE10 display preview (simulated packets) | Arrow keys: Up, Down, Right/select, Left/back",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                bounds.right - bounds.left, bounds.bottom - bounds.top,
                                nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    ShowWindow(window, show);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
