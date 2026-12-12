#include "free_camera.hpp"
#include "game.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <windows.h>

FreeCamera freeCamera;

constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int ZOOM_LEVELS = 3;
constexpr char HOUSE_RTTI[] = ".?AVHouse@glaiel@@";
constexpr char ROOM_RTTI[] = ".?AVCatPlacementArea@glaiel@@";
constexpr int ROOM_TYPE_SLOT = 1;
constexpr int ROOM_RECT_SLOT = 28;
constexpr double ROOM_FOCUS_COVERAGE = 0.5;
constexpr char MOUSE_FOCUS_EXPORT[] = "SDL_GetMouseFocus";
constexpr char WINDOW_SIZE_EXPORT[] = "SDL_GetWindowSize";
constexpr double TICK_SECONDS = 1.0 / 60.0;
constexpr double ZOOM_RATE = 8.0;
constexpr double HOUSE_ZOOM_LEVELS[] = { 1.0, 0.75, 0.55, 0.4, 0.3 };
constexpr double HOUSE_EASE_RATE = 10.0;
constexpr double PAN_RETURN_RATE = 9.0;
constexpr double VIEW_WIDTH = 1280.0;
constexpr double VIEW_HEIGHT = 720.0;
constexpr double DRAG_THRESHOLD = 6.0;
constexpr int BUTTON_OVER = 1;
constexpr int BUTTON_DOWN = 2;
constexpr uintptr_t COMPONENT_ENTITY_OFFSET = 0x18;
constexpr uintptr_t COMPONENT_SCENE_OFFSET = 0x20;
constexpr uintptr_t COMPONENT_ROOT_OFFSET = 0x28;
constexpr uintptr_t COMPONENT_TIME_SCALE_OFFSET = 0x30;
constexpr uintptr_t ENTITY_TIME_SCALE_OFFSET = 0x10;
constexpr uintptr_t ROOT_DELTA_OFFSET = 0x28;
constexpr uintptr_t SCENE_IS_PAUSED_OFFSET = 0x4d8;
constexpr uintptr_t SCENE_IS_HIDDEN_OFFSET = 0x4d9;
constexpr uintptr_t MAP_NODE_COUNT_OFFSET = 0x7c;
constexpr uintptr_t MAP_NODES_OFFSET = 0x80;
constexpr uintptr_t MAP_MARKER_OFFSET = 0xa0;
constexpr uintptr_t MAP_CAMERA_OFFSET = 0x180;
constexpr uintptr_t MAP_BOUNDS_OFFSET = 0x188;
constexpr uintptr_t MAP_IS_ENTERED_OFFSET = 0x1e8;
constexpr uintptr_t MAP_ENTER_ZOOM_OFFSET = 0x210;
constexpr uintptr_t HOUSE_CAMERA_OFFSET = 0x58;
constexpr uintptr_t HOUSE_TARGET_OFFSET = 0x68;
constexpr uintptr_t HOUSE_FOCUSED_ROOM_OFFSET = 0x88;
constexpr uintptr_t HOUSE_IS_SNAPPING_OFFSET = 0xb2;
constexpr uintptr_t COMPONENT_IS_READY_OFFSET = 0xe;
constexpr uintptr_t COMPONENT_IS_DYING_OFFSET = 0xf;
constexpr uintptr_t COMPONENT_IS_ENABLED_OFFSET = 0x10;
constexpr uintptr_t ROOM_IS_FOCUSABLE_OFFSET = 0x61;
constexpr uintptr_t MARKER_NEXT_NODE_OFFSET = 0x58;
constexpr uintptr_t MARKER_DESTINATION_OFFSET = 0x60;
constexpr uintptr_t NODE_BUTTON_OFFSET = 0x198;
constexpr uintptr_t BUTTON_STATE_OFFSET = 0x2f0;
constexpr uintptr_t CAMERA_TRANSFORM_OFFSET = 0x38;
constexpr uintptr_t CAMERA_RENDER_SCALE_OFFSET = 0x168;
constexpr uintptr_t CAMERA_Y_SIGN_OFFSET = 0x170;
constexpr uintptr_t TRANSFORM_X_OFFSET = 0x80;
constexpr uintptr_t TRANSFORM_Y_OFFSET = 0x88;
constexpr uintptr_t TRANSFORM_SCALE_X_OFFSET = 0x98;
constexpr uintptr_t TRANSFORM_SCALE_Y_OFFSET = 0xa0;

enum class DragButtons
{
    MIDDLE,
    LEFT_AND_MIDDLE
};

struct Bounds
{
    double left;
    double right;
    double top;
    double bottom;
};

struct Drag
{
    double lastX = 0.0;
    double lastY = 0.0;
    double travelled = 0.0;
    bool isActive = false;
    bool isPanning = false;
};

// The mod's offset on top of where the game puts a camera, plus the game's own camera as it would be without the mod.
struct View
{
    Bounds extents = {};
    Drag drag;
    double gameScale = 1.0;
    double gameX = 0.0;
    double gameY = 0.0;
    double panX = 0.0;
    double panY = 0.0;
    double velocityX = 0.0;
    double velocityY = 0.0;
    double writtenScale = 0.0;
    double writtenX = 0.0;
    double writtenY = 0.0;
    double zoom = 1.0;
    double zoomTarget = 1.0;
    uintptr_t owner = 0;
};

// The room the mod focuses while zoomed in, and the game's own focus it stands in for.
struct HouseFocus
{
    uintptr_t game;
    uintptr_t written;
};

using Update = void (*)(uintptr_t component);
using RoomTypeGet = uint64_t (*)();
using RoomRectGet = Bounds* (*)(uintptr_t room, Bounds* rect);
using MouseFocusGet = uintptr_t (*)();
using WindowSizeGet = bool (*)(uintptr_t window, int* width, int* height);
static MouseFocusGet mouse_focus_get;
static WindowSizeGet window_size_get;
static Update house_update_original;
static RoomTypeGet room_type_get;
static HouseFocus houseFocus;
static View mapView;
static View houseView;
static int mapZoomLevel;
static int houseZoomLevel;
static bool isMapEnabled;

static double* transform_field(uintptr_t transform, uintptr_t offset)
{
    return (double*)(transform + offset);
}

static uintptr_t transform_get(uintptr_t camera)
{
    return camera ? *(uintptr_t*)(camera + CAMERA_TRANSFORM_OFFSET) : 0;
}

// The cursor comes in the window's own SDL coordinates, so the window size comes from SDL too.
static double window_pixel_to_view_get()
{
    int width = 0;
    int height = 0;
    auto window = mouse_focus_get ? mouse_focus_get() : 0;
    if (window) window_size_get(window, &width, &height);
    return width > 0 ? VIEW_WIDTH / width : 1.0;
}

// Keeps the view inside the extents, but never pushes the game's own centre out, so an untouched camera stays the game's.
// The extents may run either way along the axis.
static double axis_clamp(double centre, double game, double halfSize, double low, double high)
{
    auto lowest = std::min(low, high) + halfSize;
    auto highest = std::max(low, high) - halfSize;
    if (lowest > highest) lowest = highest = (low + high) / 2;
    return std::clamp(centre, std::min(lowest, game), std::max(highest, game));
}

// Middle drag always pans. Left drag, where allowed, pans only past a small threshold so clicks stay clicks.
static void drag_update(View& view, DragButtons buttons, double worldPerPixelX, double worldPerPixelY)
{
    auto isMiddle = input::is_button_held(MouseButton::MIDDLE);
    auto isLeft = buttons == DragButtons::LEFT_AND_MIDDLE && input::is_button_held(MouseButton::LEFT);
    auto x = (double)input::cursor_x_get();
    auto y = (double)input::cursor_y_get();
    auto& drag = view.drag;

    if (!isMiddle && !isLeft)
    {
        drag = {};
        return;
    }

    if (!drag.isActive) drag = { .lastX = x, .lastY = y, .isActive = true };
    drag.travelled += std::abs(x - drag.lastX) + std::abs(y - drag.lastY);
    drag.isPanning = drag.isPanning || isMiddle || drag.travelled > DRAG_THRESHOLD;
    if (drag.isPanning)
    {
        view.panX -= (x - drag.lastX) * worldPerPixelX;
        view.panY -= (y - drag.lastY) * worldPerPixelY;
    }

    drag.lastX = x;
    drag.lastY = y;
}

// Critically damped spring toward zero pan: eases out of rest and settles without overshoot.
static void pan_return(double& pan, double& velocity)
{
    velocity -= (PAN_RETURN_RATE * PAN_RETURN_RATE * pan + 2 * PAN_RETURN_RATE * velocity) * TICK_SECONDS;
    pan += velocity * TICK_SECONDS;
}

static void zoom_ease(View& view)
{
    view.zoom += (view.zoomTarget - view.zoom) * std::min(1.0, TICK_SECONDS * ZOOM_RATE);
}

static bool is_node_hovered(uintptr_t mapScreen)
{
    auto nodes = *(uintptr_t**)(mapScreen + MAP_NODES_OFFSET);
    auto count = *(uint32_t*)(mapScreen + MAP_NODE_COUNT_OFFSET);

    for (uint32_t i = 0; i < count; i++)
    {
        auto button = *(uintptr_t*)(nodes[i] + NODE_BUTTON_OFFSET);
        auto state = button ? *(int*)(button + BUTTON_STATE_OFFSET) : 0;
        if (state == BUTTON_OVER || state == BUTTON_DOWN) return true;
    }

    return false;
}

// Widest map zoom shows exactly the whole map. The middle level sits halfway.
static double map_zoom_target_get(const Bounds& bounds)
{
    auto widest = std::max(1.0, std::min((bounds.right - bounds.left) / VIEW_WIDTH, (bounds.bottom - bounds.top) / VIEW_HEIGHT));
    return 1.0 + (widest - 1.0) * mapZoomLevel / (ZOOM_LEVELS - 1);
}

// Hands the game back its own last map camera position, so its smoothing never fights the mod's offset.
void FreeCamera::map_update_before(uintptr_t mapScreen)
{
    auto transform = transform_get(*(uintptr_t*)(mapScreen + MAP_CAMERA_OFFSET));
    if (!isMapEnabled || !transform) return;

    auto x = transform_field(transform, TRANSFORM_X_OFFSET);
    auto y = transform_field(transform, TRANSFORM_Y_OFFSET);
    if (*x != mapView.writtenX || *y != mapView.writtenY) return;

    *x = mapView.gameX;
    *y = mapView.gameY;
}

void FreeCamera::map_update_after(uintptr_t mapScreen)
{
    auto transform = transform_get(*(uintptr_t*)(mapScreen + MAP_CAMERA_OFFSET));
    if (!isMapEnabled || !transform) return;

    auto x = transform_field(transform, TRANSFORM_X_OFFSET);
    auto y = transform_field(transform, TRANSFORM_Y_OFFSET);
    mapView.gameX = *x;
    mapView.gameY = *y;

    auto bounds = *(Bounds*)(mapScreen + MAP_BOUNDS_OFFSET);
    auto marker = *(uintptr_t*)(mapScreen + MAP_MARKER_OFFSET);
    auto enterZoom = *(double*)(mapScreen + MAP_ENTER_ZOOM_OFFSET);
    auto isTravelling = marker && (*(uintptr_t*)(marker + MARKER_NEXT_NODE_OFFSET) || *(uintptr_t*)(marker + MARKER_DESTINATION_OFFSET));
    auto isFree = !*(uint8_t*)(mapScreen + MAP_IS_ENTERED_OFFSET) && enterZoom <= 0.0;
    auto wheel = input::wheel_consume();

    if (isFree && wheel != 0.0f) mapZoomLevel = std::clamp(mapZoomLevel + (wheel < 0.0f ? 1 : -1), 0, ZOOM_LEVELS - 1);
    mapView.zoomTarget = map_zoom_target_get(bounds);
    zoom_ease(mapView);

    auto scaleX = transform_field(transform, TRANSFORM_SCALE_X_OFFSET);
    auto scaleY = transform_field(transform, TRANSFORM_SCALE_Y_OFFSET);
    auto effectiveZoom = mapView.zoom + (1.0 - mapView.zoom) * enterZoom;
    *scaleX *= effectiveZoom;
    *scaleY *= effectiveZoom;

    if (isTravelling || !isFree)
    {
        pan_return(mapView.panX, mapView.velocityX);
        pan_return(mapView.panY, mapView.velocityY);
        mapView.drag = {};
    }
    else
    {
        mapView.velocityX = 0.0;
        mapView.velocityY = 0.0;
        auto buttons = mapView.drag.isActive || !is_node_hovered(mapScreen) ? DragButtons::LEFT_AND_MIDDLE : DragButtons::MIDDLE;
        auto worldPerPixel = window_pixel_to_view_get() * *scaleX;
        drag_update(mapView, buttons, worldPerPixel, worldPerPixel);
    }

    *x = axis_clamp(mapView.gameX + mapView.panX, (bounds.left + bounds.right) / 2, VIEW_WIDTH / 2 * *scaleX, bounds.left, bounds.right);
    *y = axis_clamp(mapView.gameY + mapView.panY, (bounds.top + bounds.bottom) / 2, VIEW_HEIGHT / 2 * *scaleY, bounds.top, bounds.bottom);
    mapView.panX = *x - mapView.gameX;
    mapView.panY = *y - mapView.gameY;
    mapView.writtenX = *x;
    mapView.writtenY = *y;
}

// The fraction the house update eases its camera toward its target this tick.
static double house_ease_get(uintptr_t house)
{
    if (*(uint8_t*)(house + HOUSE_IS_SNAPPING_OFFSET)) return 1.0;

    auto entity = *(uintptr_t*)(house + COMPONENT_ENTITY_OFFSET);
    auto root = *(uintptr_t*)(house + COMPONENT_ROOT_OFFSET);
    auto timeScale = *(double*)(entity + ENTITY_TIME_SCALE_OFFSET) * *(double*)(house + COMPONENT_TIME_SCALE_OFFSET);
    return timeScale * *(double*)(root + ROOT_DELTA_OFFSET) * HOUSE_EASE_RATE;
}

// The focusable room covering at least half of the view, or 0.
static uintptr_t room_covering_get(uintptr_t house, const Bounds& view)
{
    auto rooms = game::components_get(*(uintptr_t*)(house + COMPONENT_SCENE_OFFSET), room_type_get());
    auto viewArea = (view.right - view.left) * (view.bottom - view.top);

    for (uint32_t i = 0; i < rooms.count; i++)
    {
        auto room = rooms.components[i];
        auto isLive = room && *(uint8_t*)(room + COMPONENT_IS_READY_OFFSET) && !*(uint8_t*)(room + COMPONENT_IS_DYING_OFFSET)
            && *(uint8_t*)(room + COMPONENT_IS_ENABLED_OFFSET);
        if (!isLive || !*(uint8_t*)(room + ROOM_IS_FOCUSABLE_OFFSET)) continue;

        Bounds rect;
        (*(RoomRectGet*)(*(uintptr_t*)room + ROOM_RECT_SLOT * sizeof(uintptr_t)))(room, &rect);
        auto width = std::min(rect.right, view.right) - std::max(rect.left, view.left);
        auto height = std::min(rect.bottom, view.bottom) - std::max(rect.top, view.top);
        if (width > 0.0 && height > 0.0 && width * height >= viewArea * ROOM_FOCUS_COVERAGE) return room;
    }

    return 0;
}

// The house eases its camera from wherever it is, and finds the hovered room with it, so the mod's camera stays in place.
// The game's own camera is then worked back out of its ease, and the wheel zoom and middle drag go on top of it.
// A room filling the zoomed view becomes the focused room between updates, so cat cycling keeps to it, but the house update
// itself sees the game's own focus.
static void house_update_hook(uintptr_t house)
{
    auto focus = (uintptr_t*)(house + HOUSE_FOCUSED_ROOM_OFFSET);
    if (houseFocus.written && *focus == houseFocus.written) *focus = houseFocus.game;
    houseFocus = {};

    auto scene = *(uintptr_t*)(house + COMPONENT_SCENE_OFFSET);
    auto camera = *(uintptr_t*)(house + HOUSE_CAMERA_OFFSET);
    auto transform = transform_get(camera);
    auto isShown = scene && !*(uint8_t*)(scene + SCENE_IS_PAUSED_OFFSET) && !*(uint8_t*)(scene + SCENE_IS_HIDDEN_OFFSET);
    if (!transform || !isShown) return house_update_original(house);

    auto x = transform_field(transform, TRANSFORM_X_OFFSET);
    auto y = transform_field(transform, TRANSFORM_Y_OFFSET);
    auto scaleX = transform_field(transform, TRANSFORM_SCALE_X_OFFSET);
    auto scaleY = transform_field(transform, TRANSFORM_SCALE_Y_OFFSET);
    auto& view = houseView;
    auto isOwned = view.owner == house && *x == view.writtenX && *y == view.writtenY && *scaleX == view.writtenScale;
    if (!isOwned) view = { .gameScale = *scaleX, .gameX = *x, .gameY = *y, .writtenScale = *scaleX, .writtenX = *x, .writtenY = *y, .owner = house };

    auto keep = 1.0 - house_ease_get(house);
    input::wheel_capture();
    house_update_original(house);

    view.gameX = *x - keep * (view.writtenX - view.gameX);
    view.gameY = *y - keep * (view.writtenY - view.gameY);
    view.gameScale = *scaleX - keep * (view.writtenScale - view.gameScale);

    auto target = *(Bounds*)(house + HOUSE_TARGET_OFFSET);
    if (!*(uintptr_t*)(house + HOUSE_FOCUSED_ROOM_OFFSET) || !isOwned) view.extents = target;

    auto& extents = view.extents;
    auto wheel = input::wheel_consume();
    if (wheel != 0.0f) houseZoomLevel = std::clamp(houseZoomLevel + (wheel > 0.0f ? 1 : -1), 0, (int)std::size(HOUSE_ZOOM_LEVELS) - 1);
    view.zoomTarget = HOUSE_ZOOM_LEVELS[houseZoomLevel];

    auto pixelToView = window_pixel_to_view_get();
    auto viewToWorld = view.gameScale / *(double*)(camera + CAMERA_RENDER_SCALE_OFFSET);
    auto ySign = *(int*)(camera + CAMERA_Y_SIGN_OFFSET);
    auto previousZoom = view.zoom;
    zoom_ease(view);
    view.panX += (input::cursor_x_get() * pixelToView - VIEW_WIDTH / 2) * viewToWorld * (previousZoom - view.zoom);
    view.panY += (input::cursor_y_get() * pixelToView - VIEW_HEIGHT / 2) * viewToWorld * ySign * (previousZoom - view.zoom);

    auto worldPerPixel = pixelToView * viewToWorld * view.zoom;
    drag_update(view, DragButtons::MIDDLE, worldPerPixel, worldPerPixel * ySign);

    auto scale = view.gameScale * view.zoom;
    *scaleX = scale;
    *scaleY = scale;
    *x = axis_clamp(view.gameX + view.panX, view.gameX, VIEW_WIDTH / 2 * viewToWorld * view.zoom, extents.left, extents.right);
    *y = axis_clamp(view.gameY + view.panY, view.gameY, VIEW_HEIGHT / 2 * viewToWorld * view.zoom, extents.top, extents.bottom);
    view.panX = *x - view.gameX;
    view.panY = *y - view.gameY;
    view.writtenScale = scale;
    view.writtenX = *x;
    view.writtenY = *y;

    auto halfWidth = VIEW_WIDTH / 2 * viewToWorld * view.zoom;
    auto halfHeight = VIEW_HEIGHT / 2 * viewToWorld * view.zoom;
    houseFocus.game = *focus;
    Bounds shown = { *x - halfWidth, *x + halfWidth, *y - halfHeight, *y + halfHeight };
    houseFocus.written = *focus || !houseZoomLevel || !room_type_get ? 0 : room_covering_get(house, shown);
    if (houseFocus.written) *focus = houseFocus.written;
}

void FreeCamera::load()
{
    isMapEnabled = settings.is_enabled("map_camera");
    auto executable = GetModuleHandleW(nullptr);
    mouse_focus_get = (MouseFocusGet)GetProcAddress(executable, MOUSE_FOCUS_EXPORT);
    window_size_get = (WindowSizeGet)GetProcAddress(executable, WINDOW_SIZE_EXPORT);
    if (!settings.is_enabled("house_camera")) return;

    auto update = image.vtable_slot_get(HOUSE_RTTI, COMPONENT_UPDATE_SLOT);
    room_type_get = (RoomTypeGet)image.vtable_slot_get(ROOM_RTTI, ROOM_TYPE_SLOT);
    logger.write("free_camera: room type getter at %p", (void*)room_type_get);
    auto status = update ? MH_CreateHook(update, (void*)house_update_hook, (void**)&house_update_original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("free_camera: House update at %p, %s", update, MH_StatusToString(status));
}
