#pragma once

enum class MouseButton
{
    LEFT = 1,
    MIDDLE = 2,
    RIGHT = 3
};

// Mouse state for the game window, from the game's own SDL event stream, which the mod watches without consuming.
// Presses are counted per frame, so every feature sees the same click. Holding is also read straight from Windows.
// A captured wheel is hidden from the game for a few frames, so only the mod reacts to it.
namespace input
{
    void load();
    void frame_begin();
    bool is_key_held(int key);
    bool is_mouse_held();
    bool is_button_held(MouseButton button);
    bool is_button_pressed(MouseButton button);
    float wheel_consume();
    void wheel_capture();
    float cursor_x_get();
    float cursor_y_get();
}
