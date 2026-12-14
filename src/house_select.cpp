#include "house_select.hpp"
#include "furniture_grid.hpp"
#include "game.hpp"
#include "image.hpp"
#include "log.hpp"

#include <algorithm>
#include <cmath>
#include <windows.h>

namespace house_select
{
    constexpr char CLICK_RTTI[] = ".?AVFurnitureClickHandler@glaiel@@";
    constexpr char PIECE_RTTI[] = ".?AVFurniturePiece@glaiel@@";
    constexpr char SQUARE_SYMBOL[] = "SelectionSquare";
    constexpr int COMPONENT_UPDATE_SLOT = 10;
    constexpr int RENDERER_LAYER_SLOT = 6;
    constexpr int CAMERA_GET_CALL = 2;
    constexpr int CURSOR_GET_CALL = 3;
    constexpr int BOX_LAYER = 0x2a;
    constexpr int COLOR_CHANNELS = 3;
    constexpr double BOX_BORDER_PIXELS = 4.0;
    constexpr double SQUARE_SIZE = 100.0;
    constexpr double PULSE_PERIOD = 1200.0;
    constexpr double TAU = 6.283185307179586;
    constexpr uintptr_t RENDERER_IS_LAYERED_OFFSET = 0x11;
    constexpr uintptr_t RENDERER_ALPHA_OFFSET = 0x60;
    constexpr uintptr_t RENDERER_ROOT_OFFSET = 0x80;
    constexpr uintptr_t DISPLAY_COLOR_SCALE_OFFSET = 0x78;
    constexpr uintptr_t DISPLAY_COLOR_ADD_OFFSET = 0x88;
    constexpr uintptr_t CAMERA_TRANSFORM_OFFSET = 0x38;

    CameraGet camera_get;
    CursorGet cursor_get;
    Destroy destroy;

    void load()
    {
        auto click = (uintptr_t)image.vtable_slot_get(CLICK_RTTI, COMPONENT_UPDATE_SLOT);
        auto pieceUpdate = (uintptr_t)image.vtable_slot_get(PIECE_RTTI, COMPONENT_UPDATE_SLOT);
        auto drop = furnitureGrid.drop_find();
        auto dropSite = pieceUpdate && drop ? image.call_site_find(pieceUpdate, drop) : 0;
        camera_get = click ? (CameraGet)image.call_find(click, CallSide::AFTER, CAMERA_GET_CALL) : nullptr;
        cursor_get = click ? (CursorGet)image.call_find(click, CallSide::AFTER, CURSOR_GET_CALL) : nullptr;
        destroy = dropSite ? (Destroy)image.call_find(dropSite, CallSide::AFTER) : nullptr;
        logger.write("house_select: camera %p, cursor %p, destroy %p", (void*)camera_get, (void*)cursor_get, (void*)destroy);
    }

    bool is_loaded()
    {
        return camera_get && cursor_get && destroy && game::is_entity_ready();
    }

    double& transform_field(uintptr_t transform, uintptr_t offset)
    {
        return *(double*)(transform + offset);
    }

    // From 0 to 1 and back, in step for everything that breathes.
    double pulse_get()
    {
        return 0.5 + 0.5 * std::sin(GetTickCount64() * TAU / PULSE_PERIOD);
    }

    // A renderer already drawn has to be told of its new layer, as the game does when it lifts a piece.
    void renderer_layer_set(uintptr_t renderer, int layer)
    {
        *(int*)(renderer + RENDERER_LAYER_OFFSET) = layer;
        if (*(uint8_t*)(renderer + RENDERER_IS_LAYERED_OFFSET)) (*(Destroy**)renderer)[RENDERER_LAYER_SLOT](renderer);
    }

    // Blends a renderer's art toward white through its clip's colour transform, which scales each channel and then adds to it.
    void tint_set(uintptr_t renderer, float amount)
    {
        auto root = *(uintptr_t*)(renderer + RENDERER_ROOT_OFFSET);
        if (!root) return;

        std::fill_n((float*)(root + DISPLAY_COLOR_SCALE_OFFSET), COLOR_CHANNELS, 1.0f - amount);
        std::fill_n((float*)(root + DISPLAY_COLOR_ADD_OFFSET), COLOR_CHANNELS, amount);
    }

    // Stretches a white square over a rectangle of the world, on the layer of furniture being dragged, in the scene of
    // any component. The camera's render scale is the art's pixels per world unit.
    void square_show(uintptr_t component, uintptr_t& square, Side side, double alpha)
    {
        auto scene = *(uintptr_t*)(component + COMPONENT_SCENE_OFFSET);
        if (!square)
        {
            square = game::renderer_add(scene, game::entity_create(scene), SQUARE_SYMBOL);
            if (square) renderer_layer_set(square, BOX_LAYER);
        }
        if (!square) return;

        auto renderScale = *(double*)(camera_get(CAMERA_MAIN) + CAMERA_RENDER_SCALE_OFFSET);
        auto transform = *(uintptr_t*)(square + RENDERER_TRANSFORM_OFFSET);
        auto unitX = std::abs(transform_field(transform, TRANSFORM_UNIT_OFFSET));
        auto unitY = std::abs(transform_field(transform, TRANSFORM_UNIT_OFFSET + sizeof(double)));
        *(double*)(square + RENDERER_ALPHA_OFFSET) = alpha;
        transform_field(transform, TRANSFORM_POSITION_OFFSET) = side.x;
        transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double)) = side.y;
        transform_field(transform, TRANSFORM_SCALE_OFFSET) = side.width * renderScale / (SQUARE_SIZE * (unitX > 0.0 ? unitX : 1.0));
        transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) = side.height * renderScale / (SQUARE_SIZE * (unitY > 0.0 ? unitY : 1.0));
    }

    void square_hide(uintptr_t& square)
    {
        if (square) destroy(square);
        square = 0;
    }

    // A box's four borders are squares along its sides, a few screen pixels thick at any zoom.
    void box_show(uintptr_t component, Box& box, Bounds bounds, double alpha)
    {
        auto camera = camera_get(CAMERA_MAIN);
        auto cameraScale = transform_field(*(uintptr_t*)(camera + CAMERA_TRANSFORM_OFFSET), TRANSFORM_SCALE_OFFSET);
        auto border = BOX_BORDER_PIXELS * cameraScale / *(double*)(camera + CAMERA_RENDER_SCALE_OFFSET);
        if (!(border > 0.0) || !std::isfinite(border)) return;

        auto width = bounds.right - bounds.left + border;
        auto height = bounds.bottom - bounds.top + border;
        auto centerX = (bounds.left + bounds.right) / 2;
        auto centerY = (bounds.top + bounds.bottom) / 2;
        Side sides[BOX_SIDES] = { { centerX, bounds.top, width, border }, { centerX, bounds.bottom, width, border },
            { bounds.left, centerY, border, height }, { bounds.right, centerY, border, height } };

        for (auto i = 0; i < BOX_SIDES; i++)
            square_show(component, box.sides[i], sides[i], alpha);
    }

    void box_hide(Box& box)
    {
        for (auto& side : box.sides)
            square_hide(side);
    }
}
