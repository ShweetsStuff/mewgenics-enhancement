#pragma once

#include <cstdint>

// What the house's selections share: the cursor in the world, a box of four borders, and the white tint that breathes
// on whatever is selected. Furniture and cats both select with these.
namespace house_select
{
    constexpr int BOX_SIDES = 4;
    constexpr int CAMERA_MAIN = 0;
    constexpr double OPAQUE_ALPHA = 1.0;
    constexpr float TINT_MAX = 0.4f;
    constexpr uintptr_t CAMERA_RENDER_SCALE_OFFSET = 0x168;
    constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
    constexpr uintptr_t RENDERER_LAYER_OFFSET = 0x54;
    constexpr uintptr_t RENDERER_TRANSFORM_OFFSET = 0x40;
    constexpr uintptr_t TRANSFORM_POSITION_OFFSET = 0x80;
    constexpr uintptr_t TRANSFORM_SCALE_OFFSET = 0x98;
    constexpr uintptr_t TRANSFORM_UNIT_OFFSET = 0xb8;

    struct Point
    {
        double x;
        double y;
    };

    // Extents in a thing's own units, or a box in the world.
    struct Bounds
    {
        double left;
        double right;
        double top;
        double bottom;
    };

    // The four border renderers of a drawn box.
    struct Box
    {
        uintptr_t sides[BOX_SIDES];
    };

    // A white rectangle, by its middle and size in the world.
    struct Side
    {
        double x;
        double y;
        double width;
        double height;
    };

    using CameraGet = uintptr_t (*)(int index);
    using CursorGet = Point* (*)(uintptr_t camera, void* point);
    using Destroy = void (*)(uintptr_t component);

    extern CameraGet camera_get;
    extern CursorGet cursor_get;
    extern Destroy destroy;

    void load();
    bool is_loaded();
    double& transform_field(uintptr_t transform, uintptr_t offset);
    double pulse_get();
    void renderer_layer_set(uintptr_t renderer, int layer);
    void tint_set(uintptr_t renderer, float amount);
    void square_show(uintptr_t component, uintptr_t& square, Side side, double alpha);
    void square_hide(uintptr_t& square);
    void box_show(uintptr_t component, Box& box, Bounds bounds, double alpha);
    void box_hide(Box& box);
}
