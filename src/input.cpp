#include "input.hpp"
#include "log.hpp"

#include <MinHook.h>
#include <cstdint>
#include <windows.h>

namespace input
{
    constexpr SHORT KEY_DOWN_BIT = (SHORT)0x8000;
    constexpr char POLL_EVENT_EXPORT[] = "SDL_PollEvent";
    constexpr uint32_t EVENT_MOUSE_MOTION = 0x400;
    constexpr uint32_t EVENT_MOUSE_BUTTON_DOWN = 0x401;
    constexpr uint32_t EVENT_MOUSE_BUTTON_UP = 0x402;
    constexpr uint32_t EVENT_MOUSE_WHEEL = 0x403;
    constexpr uintptr_t EVENT_BUTTON_OFFSET = 0x18;
    constexpr uintptr_t EVENT_BUTTON_X_OFFSET = 0x1c;
    constexpr uintptr_t EVENT_MOTION_X_OFFSET = 0x1c;
    constexpr uintptr_t EVENT_WHEEL_Y_OFFSET = 0x1c;
    constexpr int BUTTON_COUNT = 8;
    constexpr int WHEEL_CAPTURE_FRAMES = 10;

    using PollEvent = bool (*)(uintptr_t event);
    static PollEvent poll_event_original;
    static bool isButtonHeld[BUTTON_COUNT];
    static bool isButtonPressed[BUTTON_COUNT];
    static float wheel;
    static int wheelCaptureFrames;
    static float cursorX;
    static float cursorY;

    static void cursor_set(uintptr_t position)
    {
        cursorX = *(float*)position;
        cursorY = *(float*)(position + sizeof(float));
    }

    static bool poll_event_hook(uintptr_t event)
    {
        if (!poll_event_original(event)) return false;

        auto type = *(uint32_t*)event;
        auto button = *(uint8_t*)(event + EVENT_BUTTON_OFFSET) % BUTTON_COUNT;
        if (type == EVENT_MOUSE_MOTION) cursor_set(event + EVENT_MOTION_X_OFFSET);
        if (type == EVENT_MOUSE_WHEEL)
        {
            wheel += *(float*)(event + EVENT_WHEEL_Y_OFFSET);
            if (wheelCaptureFrames > 0) return poll_event_hook(event);
        }

        if (type == EVENT_MOUSE_BUTTON_DOWN || type == EVENT_MOUSE_BUTTON_UP)
        {
            isButtonHeld[button] = type == EVENT_MOUSE_BUTTON_DOWN;
            isButtonPressed[button] = isButtonPressed[button] || type == EVENT_MOUSE_BUTTON_DOWN;
            cursor_set(event + EVENT_BUTTON_X_OFFSET);
        }

        return true;
    }

    void load()
    {
        auto pollEvent = (void*)GetProcAddress(GetModuleHandleW(nullptr), POLL_EVENT_EXPORT);
        auto status = pollEvent ? MH_CreateHook(pollEvent, (void*)poll_event_hook, (void**)&poll_event_original) : MH_ERROR_FUNCTION_NOT_FOUND;
        logger.write("input: SDL_PollEvent at %p, %s", pollEvent, MH_StatusToString(status));
    }

    static bool is_focused()
    {
        DWORD processId = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &processId);
        return processId == GetCurrentProcessId();
    }

    bool is_key_held(int key)
    {
        return is_focused() && (GetAsyncKeyState(key) & KEY_DOWN_BIT);
    }

    bool is_mouse_held()
    {
        return is_key_held(VK_LBUTTON);
    }

    void frame_begin()
    {
        if (wheelCaptureFrames > 0) wheelCaptureFrames--;
        for (auto& isPressed : isButtonPressed)
            isPressed = false;
    }

    bool is_button_pressed(MouseButton button)
    {
        return isButtonPressed[(int)button];
    }

    bool is_button_held(MouseButton button)
    {
        return isButtonHeld[(int)button];
    }

    float wheel_consume()
    {
        auto steps = wheel;
        wheel = 0.0f;
        return steps;
    }

    void wheel_capture()
    {
        wheelCaptureFrames = WHEEL_CAPTURE_FRAMES;
    }

    float cursor_x_get()
    {
        return cursorX;
    }

    float cursor_y_get()
    {
        return cursorY;
    }
}
