/*
- PS5 Homebrew Starter - the DualSense of the user who opened the app.
- SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "pad.hpp"

#if !defined(STARTER_PREVIEW)

#include "pad_input.hpp"

#include <cstddef>
#include <cstdint>

namespace
{
struct PadTouch
{
    std::uint16_t x;
    std::uint16_t y;
    std::uint8_t id;
    std::uint8_t reserved[3];
};

struct PadTouchData
{
    std::uint8_t touch_num;
    std::uint8_t reserved[3];
    std::uint32_t reserved1;
    PadTouch touch[2];
};

struct PadData
{
    std::uint32_t buttons;
    std::uint8_t lx, ly, rx, ry;
    std::uint8_t l2, r2;
    std::uint16_t padding;
    float orientation[4];
    float velocity[3];
    float acceleration[3];
    PadTouchData touch;
    std::uint8_t connected;
    std::uint8_t pad1[3];
    std::uint64_t timestamp;
    std::uint8_t tail[64];
};

static_assert(offsetof(PadData, lx) == 4);
static_assert(offsetof(PadData, touch) == 52);
static_assert(offsetof(PadData, connected) == 76);

constexpr std::uint32_t sce_pad_already_init = 0x80920004u;
constexpr std::uint32_t sce_pad_intercepted = 0x80000000u;

int g_handle = -1;
starter::pad::Touch g_touch{false, 0.f, 0.f};
} // namespace

extern "C"
{
    int sceUserServiceGetForegroundUser(std::int32_t *user_id);
    int scePadInit();
    int scePadOpen(std::int32_t user_id, std::int32_t type, std::int32_t index, const void *param);
    int scePadReadState(std::int32_t handle, PadData *data);
}

namespace starter::pad
{
bool init() noexcept
{
    if (g_handle >= 0)
        return true;
    const int r = scePadInit();
    if (r < 0 && static_cast<std::uint32_t>(r) != sce_pad_already_init)
        return false;
    std::int32_t user_id = -1;
    if (sceUserServiceGetForegroundUser(&user_id) < 0)
        return false;
    g_handle = scePadOpen(user_id, 0, 0, nullptr);
    return g_handle >= 0;
}

unsigned poll() noexcept
{
    g_touch = Touch{false, 0.f, 0.f};
    if (g_handle < 0 && !init())
        return 0;

    PadData data{};
    if (scePadReadState(g_handle, &data) < 0 || !data.connected)
    {
        input::suspend();
        return 0;
    }
    if (data.buttons & sce_pad_intercepted)
    {
        input::suspend();
        return 0;
    }

    if (data.touch.touch_num > 0)
    {
        g_touch.down = true;
        g_touch.x = static_cast<float>(data.touch.touch[0].x) / 1920.0f;
        g_touch.y = static_cast<float>(data.touch.touch[0].y) / 1080.0f;
    }

    unsigned held = 0;
    const std::uint32_t b = data.buttons;
    if (b & 0x00000010u) held |= up;
    if (b & 0x00000040u) held |= down;
    if (b & 0x00000080u) held |= left;
    if (b & 0x00000020u) held |= right;
    if (b & 0x00004000u) held |= cross;
    if (b & 0x00002000u) held |= circle;
    if (b & 0x00008000u) held |= square;
    if (b & 0x00001000u) held |= triangle;
    if (b & 0x00000400u) held |= l1;
    if (b & 0x00000800u) held |= r1;
    if (b & 0x00000100u) held |= l2;
    if (b & 0x00000200u) held |= r2;
    if (b & 0x00000008u) held |= options;
    if (b & 0x00000002u) held |= l3;
    if (b & 0x00000004u) held |= r3;

    held |= input::stick_as_dpad(static_cast<int>(data.lx) - 128,
                                 static_cast<int>(data.ly) - 128);

    input::sample(held);
    return input::take_presses();
}

Touch touch() noexcept
{
    return g_touch;
}
} // namespace starter::pad

#endif
