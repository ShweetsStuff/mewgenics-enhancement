#include "cat_select.hpp"
#include "clip.hpp"
#include "game.hpp"
#include "house_select.hpp"
#include "image.hpp"
#include "input.hpp"
#include "log.hpp"
#include "rig_splice.hpp"
#include "settings.hpp"

#include <MinHook.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <windows.h>

CatSelect catSelect;

using namespace house_select;

constexpr char CLICK_RTTI[] = ".?AVHouseCatClickManager@glaiel@@";
constexpr char CAT_RTTI[] = ".?AVHouseCat@glaiel@@";
constexpr char PIPE_RTTI[] = ".?AVHousePipe@glaiel@@";
constexpr char PHYSICS_RTTI[] = ".?AVHouseCatPhysics@glaiel@@";
constexpr char PIPE_SOUND[] = "Cat_Placed_In_Pipe";
constexpr char EJECT_SOUND[] = "Cat_Ejected_From_Pipe";
constexpr char GIVE_SOUND[] = "Cat_Donated_To_NPC";
constexpr char GIVE_LABEL[] = "exit";
constexpr char MAP_RTTI[] = ".?AVNPCMapDrawer@glaiel@@";
constexpr char HEADER_CHILD[] = "header";
constexpr char MAP_SETUP_ANCHOR[] = "NPC_PIPEMAP_HEADER";
constexpr char HEADER_KEY[] = "CAT_BUNDLE_PIPEMAP_HEADER";
constexpr char TEXT_BOX_RTTI[] = "DynamicTextBox";
constexpr wchar_t COUNT_MARK = L'#';
constexpr char SHARE_GAP[] = "   ";
// "movups [rsp+0x20], xmm0" and "mov r8, rcx": the component's input lock building its message.
constexpr char LOCK_CODE[] = "\x0f\x11\x44\x24\x20\x4c\x8b\xc1";
// "mov rbx, [rip+X]": the pipe loading the first of the NPCs a cat can be sent to, ahead of asking each if it wants one.
constexpr uint8_t TABLE_LOAD_CODE[] = { 0x48, 0x8b, 0x1d };
// The NPC map's pipe clip of each NPC a cat can be sent to, by the NPC's number.
constexpr const char* NPC_PIPES[] = { "beaniespipe", "butchpipe", "tinkpipe", "frankpipe", "jackpipe", "tracypipe", "organpipe", "trashpipe" };
constexpr char RIG_FILE[] = "2d_catanis.swf";
constexpr char SWF_LOAD_ANCHOR[] = "void __cdecl glaiel::swf::SWF::load(class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >,bool,double)";
constexpr wchar_t ROLES_FILE[] = L"swfs/enhancement.swf";
// The cat rig's label for one cat's part in a stuffing of so many cats. tools/pipe_anim.py authors them into the mod's swf.
constexpr char ROLE_LABEL[] = "pipe_stuff_%d_%d";
// The tail of "mov rax, 0.25" and "mov [rbx+0xc0], rax": the NPC map starting its wait after a picked NPC's pipe has closed.
constexpr char SEND_CODE[] = "\xd0\x3f\x48\x89\x83\xc0\x00\x00";
// "add rdi, rcx", "add [rdi+0x40], r9d" and the start of "mov edx, r12d": an NPC's count of given cats going up by a gift.
constexpr char DONATE_CODE[] = "\x48\x03\xf9\x44\x01\x4f\x40\x41";
constexpr int COMPONENT_TYPE_SLOT = 1;
constexpr int COMPONENT_UPDATE_SLOT = 10;
constexpr int DRAWER_GET_CALL = 0;
constexpr int INPUT_GET_CALL = 1;
constexpr int RELEASE_CALL = 48;
constexpr int INSERT_CALL = 3;
constexpr int REMOVE_CALL = 1;
constexpr int CAT_DATA_GET_CALL = 17;
constexpr int IS_WANTED_CALL = 18;
constexpr int FUNCTION_CALL_SLOT = 2;
constexpr int PIPE_BOUNDS_SLOT = 28;
constexpr int PLAY_CALL = 2;
constexpr int CHILD_FIND_CALL = 21;
constexpr int FAVOR_SET_CALL = 21;
constexpr int FAVOR_NONE = -1;
constexpr int GIVE_FRAMES_MAX = 120;
constexpr int TABLE_LOAD_REACH = 0x40;
constexpr int PARSE_CALL = 11;
constexpr int ROLE_COUNT_MAX = 5;
constexpr int ROLE_NONE = -1;
constexpr int REST_FRAME_FIRST = 10;
constexpr int REST_FRAME_STEP = 4;
constexpr size_t LABEL_SIZE = 16;
constexpr size_t FUNCTION_SIZE = 0x40;
constexpr double PIPE_REACH = 1.0;
constexpr double PIPE_SLOT_DROP = 0.1;
constexpr double PIPE_EJECT_SPEED = 15.0;
constexpr double PIPE_EJECT_SPREAD = 2.0;
constexpr double PIPE_EJECT_SPIN = 100.0;
constexpr int ACTION_VALUES = 2;
constexpr int DRAW_ORDER_LIFT = 100000;
constexpr double RING_SLOTS_MAX = 4.0;
constexpr double RING_RADIUS = 0.4;
constexpr double RING_TILT = 30.0;
constexpr double RADIANS_PER_DEGREE = 0.017453292519943295;
constexpr double FRAME_SECONDS = 1.0 / 60.0;
constexpr double SWING_ANGLE_MAX = 100.0;
constexpr double SWING_DAMPING = 4.0;
constexpr double SWING_GAIN = 0.25;
constexpr double SWING_GAP = 0.7;
constexpr double SWING_SPEED_MAX = 720.0;
constexpr double SWING_STIFFNESS = 60.0;
constexpr uintptr_t COMPONENT_ENTITY_OFFSET = 0x18;
constexpr uintptr_t MANAGER_HELD_OFFSET = 0x38;
constexpr uintptr_t DRAWER_PANEL_OFFSET = 0x58;
constexpr uintptr_t PANEL_IS_OPEN_OFFSET = 0xc8;
constexpr uintptr_t INPUT_CLICK_OFFSET = 0x308;
constexpr uintptr_t CAT_PHYSICS_OFFSET = 0x38;
constexpr uintptr_t CAT_TRANSFORM_OFFSET = 0x40;
constexpr uintptr_t CAT_RENDERER_OFFSET = 0x48;
constexpr uintptr_t CAT_HOVER_TAG_OFFSET = 0x50;
constexpr uintptr_t CAT_ANIMATOR_OFFSET = 0x68;
constexpr uintptr_t CAT_ID_OFFSET = 0x80;
constexpr uintptr_t CAT_TAG_OFFSET = 0x58;
constexpr uintptr_t CAT_RAGDOLL_OFFSET = 0x78;
constexpr uintptr_t CAT_IS_EJECTED_OFFSET = 0x8b;
constexpr uintptr_t CAT_IS_TUMBLING_OFFSET = 0xdb;
constexpr uintptr_t CAT_CONTAINER_OFFSET = 0xe8;
constexpr uintptr_t CAT_DRAW_ORDER_OFFSET = 0xf8;
constexpr uintptr_t CAT_BODY_OFFSET = 0x100;
constexpr uintptr_t BODY_CENTER_OFFSET = 0xc8;
constexpr uintptr_t PHYSICS_VELOCITY_OFFSET = 0x48;
constexpr uintptr_t PHYSICS_CAT_OFFSET = 0x40;
constexpr uintptr_t PHYSICS_LAST_POSITION_OFFSET = 0x58;
constexpr uintptr_t RAGDOLL_BODY_OFFSET = 0x38;
constexpr uintptr_t BODY_SPIN_OFFSET = 0x68;
constexpr uintptr_t RENDERER_IS_VISIBLE_OFFSET = 0x51;
constexpr uintptr_t TRANSFORM_ROTATION_OFFSET = 0xa8;
constexpr uintptr_t RENDERER_MASK_OFFSET = 0x108;
constexpr uintptr_t PIPE_TRANSFORM_OFFSET = 0x38;
constexpr uintptr_t PIPE_MASK_OFFSET = 0xe8;
constexpr uintptr_t PIPE_IS_SENDING_OFFSET = 0xf0;
constexpr uintptr_t PIPE_SLOTS_OFFSET = 0x100;
constexpr uintptr_t PIPE_SPOTS_OFFSET = 0x110;
constexpr uintptr_t DIRECTOR_CATS_OFFSET = 0x598;
constexpr uintptr_t DIRECTOR_NPCS_OFFSET = 0x5a8;
constexpr uintptr_t NPCS_WANTS_OFFSET = 0x48;
constexpr uintptr_t NPCS_IS_DUE_OFFSET = 0x90;
constexpr uintptr_t NPC_SIZE = 0x78;
constexpr uintptr_t MAP_PANEL_OFFSET = 0x38;
constexpr uintptr_t MAP_IS_PIPE_ASKED_OFFSET = 0x40;
constexpr uintptr_t MAP_IS_PIPE_OFFSET = 0x41;
constexpr uintptr_t MAP_CAT_OFFSET = 0x48;
constexpr uintptr_t MAP_ACTION_OFFSET = 0xb0;
constexpr uintptr_t MAP_NPC_OFFSET = 0xb8;
constexpr uintptr_t MAP_TIMER_OFFSET = 0xc0;
constexpr uintptr_t PANEL_RENDERER_OFFSET = 0x58;
constexpr uintptr_t NPC_ENTRY_SIZE = 0x28;
constexpr uintptr_t NPC_ENTRY_NUMBER_OFFSET = 0x20;
constexpr uintptr_t READER_SIZE_OFFSET = 0x4;
constexpr uintptr_t READER_DATA_OFFSET = 0x10;
constexpr uintptr_t READER_PATH_OFFSET = 0x18;

// A masked renderer's mask and the handle that tells whether the mask still exists.
struct Mask
{
    uintptr_t renderer;
    uintptr_t handle;
};

// "wanted" is how many of the cats each NPC would take and "total" how many went in, for the map to show.
// A bundle stuffed into the pipe. The pipe holds a single cat, so the mod seats every cat in its mouth as the pipe would,
// and each plays its part of the stuffing made for that many cats. The last cat comes to rest in the middle of the mouth
// and is handed to the pipe on that frame, which sends it down and opens the NPC map. The others go where it goes.
struct Queue
{
    std::vector<uintptr_t> cats;
    Mask mask;
    Point mouth;
    uintptr_t pipe;
    uintptr_t last;
    uintptr_t sent;
    int frame;
    int rest;
    int wanted[std::size(NPC_PIPES)];
    int total;
    bool isTitled;
};

// How far a carried cat hangs from straight down, in degrees, and how fast that changes each second.
struct Swing
{
    double angle;
    double speed;
};

using Update = void (*)(uintptr_t component);
using Get = uintptr_t (*)(uintptr_t object);
using TypeGet = uint64_t (*)();
using Insert = void (*)(uintptr_t container, uintptr_t cat);
using CatDataGet = uintptr_t (*)(uintptr_t cats, uint64_t id);
using WantedGet = bool (*)(uintptr_t wants, int npc, uintptr_t catData);
using Donate = void (*)(uintptr_t npcs, int npc, uintptr_t catData, int amount);
using ChildFind = uintptr_t (*)(uintptr_t renderer, MsvcString* name);
using FavorSet = void (*)(uintptr_t textBox, MsvcString* text, bool isKey, bool isMarkup);
using BoundsGet = Bounds* (*)(uintptr_t area, Bounds* bounds);
using Play = bool (*)(uintptr_t animator, MsvcString* label, void* callback, bool isLooping, int flags);

static Update cat_update_original;
static Update click_original;
static Update physics_update_original;
static Update release;
static Update pipe_update_original;
static Update parse_original;
static Update release_original;
static Update send_original;
static CatDataGet cat_data_get;
static WantedGet is_wanted;
static Donate donate_original;
static ChildFind child_find;
static FavorSet favor_set_original;
static Update give;
static Update lock;
static Update map_setup;
static Update map_update_original;
static Play play;
static Get drawer_get;
static Get input_get;
static TypeGet cat_type_get;
static TypeGet pipe_type_get;
static Insert insert;
static Insert insert_original;
static Insert container_remove;
static Queue queue;
static std::vector<uintptr_t> bundle;
static std::vector<uintptr_t> selection;
static std::vector<uint8_t> rig;
static std::wstring rolesPath;
static std::vector<Swing> swings;
static std::vector<uintptr_t> tinted;
static Box dragBox;
static Point boxStart;
static Point bundlePoint;
static Point bundleVelocity;
static uintptr_t boxManager;
static uintptr_t givingMap;
static uintptr_t* npcTable;
static uintptr_t sendingMap;
static bool isBoxing;
static bool isGiveDue;
static int favorIndex = FAVOR_NONE;
static int giveFrames;
static bool isRigSpliced;

static bool is_listed(std::vector<uintptr_t>& list, uintptr_t cat)
{
    return std::find(list.begin(), list.end(), cat) != list.end();
}

static uintptr_t cat_data(uintptr_t cat)
{
    return cat_data_get(*(uintptr_t*)(game::director_get() + DIRECTOR_CATS_OFFSET), *(uint64_t*)(cat + CAT_ID_OFFSET));
}

// The point the game tests a cat by: the middle of its body.
static Point cat_point_get(uintptr_t cat)
{
    auto transform = *(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET);
    auto center = (double*)(*(uintptr_t*)(cat + CAT_BODY_OFFSET) + BODY_CENTER_OFFSET);
    return { transform_field(transform, TRANSFORM_POSITION_OFFSET) + transform_field(transform, TRANSFORM_SCALE_OFFSET) * center[0],
        transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double)) + transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * center[1] };
}

// Holds a cat's body on a point and stops its fall, as the game holds the cat under the cursor.
static void cat_pin(uintptr_t cat, Point point)
{
    auto transform = *(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET);
    auto from = cat_point_get(cat);
    transform_field(transform, TRANSFORM_POSITION_OFFSET) += point.x - from.x;
    transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double)) += point.y - from.y;
    *(Point*)(*(uintptr_t*)(cat + CAT_PHYSICS_OFFSET) + PHYSICS_VELOCITY_OFFSET) = {};
}

// A cat and its physics ask the click manager whether the cat is the held one. For a cat of the bundle the answer is
// made yes while it updates, so it hangs by its scruff, draws over the room and is thrown on release as the held cat is.
static void held_update(uintptr_t cat, Update original, uintptr_t component)
{
    if (bundle.empty() || !is_listed(bundle, cat)) return original(component);

    auto& held = *(uintptr_t*)(boxManager + MANAGER_HELD_OFFSET);
    auto real = held;
    held = cat;
    original(component);
    held = real;
}

static void cat_update_hook(uintptr_t cat)
{
    held_update(cat, cat_update_original, cat);
}

static void physics_update_hook(uintptr_t physics)
{
    held_update(*(uintptr_t*)(physics + PHYSICS_CAT_OFFSET), physics_update_original, physics);
}

// Turns a pinned cat about the middle of its body, in degrees. A transform turns about its own origin, so the origin
// swings the other way to keep the body where it is.
static void cat_turn(uintptr_t cat, double degrees)
{
    auto transform = *(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET);
    auto center = (double*)(*(uintptr_t*)(cat + CAT_BODY_OFFSET) + BODY_CENTER_OFFSET);
    auto x = transform_field(transform, TRANSFORM_SCALE_OFFSET) * center[0];
    auto y = transform_field(transform, TRANSFORM_SCALE_OFFSET + sizeof(double)) * center[1];
    auto cosine = std::cos(degrees * RADIANS_PER_DEGREE);
    auto sine = std::sin(degrees * RADIANS_PER_DEGREE);
    transform_field(transform, TRANSFORM_ROTATION_OFFSET) = degrees;
    transform_field(transform, TRANSFORM_POSITION_OFFSET) += x - (x * cosine - y * sine);
    transform_field(transform, TRANSFORM_POSITION_OFFSET + sizeof(double)) += y - (x * sine + y * cosine);
}

// The bundle hangs from one scruff point just above the cursor, like keys on a ring: every cat is turned about that
// point, so the heads bunch together and the bodies fan outward. A large bundle packs tighter, so the fan at rest never
// opens past a third of a circle.
// Each cat is a pendulum on that point. A change in the cursor's speed kicks it, a spring pulls it back to its place in
// the fan, and neighbours that swing into each other are pushed apart and trade speed, so a shake knocks along the bundle.
// A bundle shows no name tags.
static void bundle_carry(uintptr_t held)
{
    auto point = cat_point_get(held);
    auto count = bundle.size();
    auto step = count > 1 ? RING_TILT * std::min(1.0, RING_SLOTS_MAX / (count - 1.0)) : 0.0;
    auto rest_get = [&](size_t index) { return step * (index - (count - 1.0) / 2.0); };
    if (swings.size() != count)
    {
        swings.resize(count);
        for (size_t i = 0; i < count; i++)
            swings[i] = { rest_get(i), 0.0 };

        bundlePoint = point;
        bundleVelocity = {};
    }

    Point velocity = { (point.x - bundlePoint.x) / FRAME_SECONDS, (point.y - bundlePoint.y) / FRAME_SECONDS };
    Point kick = { velocity.x - bundleVelocity.x, velocity.y - bundleVelocity.y };
    bundlePoint = point;
    bundleVelocity = velocity;

    for (size_t i = 0; i < count; i++)
    {
        auto& swing = swings[i];
        auto angle = swing.angle * RADIANS_PER_DEGREE;
        auto pull = -SWING_STIFFNESS * (swing.angle - rest_get(i)) - SWING_DAMPING * swing.speed;
        auto push = -SWING_GAIN * (kick.x * std::cos(angle) + kick.y * std::sin(angle)) / (RING_RADIUS * RADIANS_PER_DEGREE);
        swing.speed = std::clamp(swing.speed + pull * FRAME_SECONDS + push, -SWING_SPEED_MAX, SWING_SPEED_MAX);
        swing.angle = std::clamp(swing.angle + swing.speed * FRAME_SECONDS, -SWING_ANGLE_MAX, SWING_ANGLE_MAX);
    }

    for (size_t i = 1; i < count; i++)
    {
        auto overlap = step * SWING_GAP - (swings[i].angle - swings[i - 1].angle);
        if (overlap <= 0.0) continue;

        swings[i].angle += overlap / 2;
        swings[i - 1].angle -= overlap / 2;
        if (swings[i - 1].speed > swings[i].speed) std::swap(swings[i - 1].speed, swings[i].speed);
    }

    for (size_t i = 0; i < count; i++)
    {
        auto cat = bundle[i];
        auto angle = swings[i].angle * RADIANS_PER_DEGREE;
        for (auto tag : { CAT_HOVER_TAG_OFFSET, CAT_TAG_OFFSET })
            if (count > 1) *(uint8_t*)(*(uintptr_t*)(cat + tag) + RENDERER_IS_VISIBLE_OFFSET) = false;

        cat_pin(cat, { point.x + RING_RADIUS * std::sin(angle), point.y + RING_RADIUS * (1.0 - std::cos(angle)) });
        cat_turn(cat, swings[i].angle);
    }
}

// A bundle that ends sets its cats upright again.
static void bundle_clear()
{
    for (auto cat : bundle)
        cat_turn(cat, 0.0);
    bundle.clear();
    swings.clear();
}

// A cat taken out of the pipe's mouth is no longer cut off by the pipe's mask.
static void queue_leave(uintptr_t cat)
{
    if (std::erase(queue.cats, cat)) *(Mask*)(*(uintptr_t*)(cat + CAT_RENDERER_OFFSET) + RENDERER_MASK_OFFSET) = {};
}

// Picking up a selected cat lifts the rest of the selection with it, out of whatever held them. Any other pick up ends
// the selection, and a cat taken from the pipe's mouth leaves the queue.
static void bundle_pickup(uintptr_t held)
{
    queue_leave(held);
    if (!is_listed(selection, held)) return selection.clear();

    bundle = selection;
    for (auto cat : bundle)
    {
        auto& container = *(uintptr_t*)(cat + CAT_CONTAINER_OFFSET);
        if (cat == held) continue;
        if (container) container_remove(container, cat);

        container = 0;
        *(int*)(cat + CAT_DRAW_ORDER_OFFSET) += DRAW_ORDER_LIFT;
        queue_leave(cat);
    }
}

// The pipe and the adventure box take any loose cat inside them. A carried cat passes over them untouched.
static void insert_hook(uintptr_t container, uintptr_t cat)
{
    if (!is_listed(bundle, cat)) insert_original(container, cat);
}

// The empty pipe a point is on or close to. The game's pipe takes a cat only once the cat has fallen into its mouth, so
// for a bundle the whole pipe counts, with some room around it.
static uintptr_t pipe_find(uintptr_t manager, Point point)
{
    auto pipes = game::components_get(*(uintptr_t*)(manager + COMPONENT_SCENE_OFFSET), pipe_type_get());

    for (auto pipe = pipes.components; pipe != pipes.components + pipes.count; pipe++)
    {
        Bounds bounds;
        (*(BoundsGet**)*pipe)[PIPE_BOUNDS_SLOT](*pipe, &bounds);
        auto isClose = point.x >= bounds.left - PIPE_REACH && point.x <= bounds.right + PIPE_REACH && point.y >= bounds.top - PIPE_REACH &&
            point.y <= bounds.bottom + PIPE_REACH;
        if (isClose && !**(uintptr_t**)(*pipe + PIPE_SLOTS_OFFSET)) return *pipe;
    }

    return 0;
}

// Seats a cat in the pipe's mouth as the pipe does: on the mouth, facing forward, cut off by the pipe's mask and held by
// the pipe, so it stands still and shows nothing but what is played on it. Then plays its part, if it has one.
// The game's player takes the label's text and a callback for the end, which stays empty.
static void cat_stuff(uintptr_t cat, int role, int count)
{
    auto transform = *(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET);
    *(Point*)(transform + TRANSFORM_POSITION_OFFSET) = queue.mouth;
    *(Point*)(*(uintptr_t*)(cat + CAT_PHYSICS_OFFSET) + PHYSICS_VELOCITY_OFFSET) = {};
    *(Mask*)(*(uintptr_t*)(cat + CAT_RENDERER_OFFSET) + RENDERER_MASK_OFFSET) = queue.mask;
    *(uintptr_t*)(cat + CAT_CONTAINER_OFFSET) = queue.pipe;
    transform_field(transform, TRANSFORM_UNIT_OFFSET) = std::abs(transform_field(transform, TRANSFORM_UNIT_OFFSET));
    if (role == ROLE_NONE) return;

    char label[LABEL_SIZE];
    uint8_t callback[FUNCTION_SIZE] = {};
    MsvcString name;
    snprintf(label, sizeof(label), ROLE_LABEL, count, role);
    game::string_build(name, label);
    play(*(uintptr_t*)(cat + CAT_ANIMATOR_OFFSET), &name, callback, false, 0);
}

// Letting go drops the whole bundle where the held cat is, through the game's own release, in the selection's order.
// So whatever lies under the held cat takes as many as it accepts, and a cat nothing took falls from there.
// The game throws a released cat by how far it moved since its physics last ran. A cat nothing took goes back to its
// place on the ring and is told it came from one step back: the cursor's step, plus its own along its swing.
// So the bundle flies apart from where each cat hung, thrown as the cursor moved and as each cat was swinging.
// Let go on an empty pipe, the bundle is stuffed into it instead, if the rig has the parts to play. The first cats of the selection get the parts, up to
// the largest stuffing there is, and the rest go in unseen. The cat with the middle part is the last one in.
static void release_hook(uintptr_t manager)
{
    auto& held = *(uintptr_t*)(manager + MANAGER_HELD_OFFSET);
    if (bundle.empty() || !held) return release_original(manager);

    auto dropped = bundle;
    auto swung = swings;
    auto target = cat_point_get(held);
    Point moved = { target.x - bundlePoint.x, target.y - bundlePoint.y };
    auto pipe = dropped.size() > 1 && isRigSpliced ? pipe_find(manager, target) : 0;
    bundle_clear();
    selection.clear();

    swung.resize(dropped.size());
    for (size_t i = 0; i < dropped.size() && !pipe; i++)
    {
        auto cat = dropped[i];
        cat_pin(cat, target);
        held = cat;
        release_original(manager);
        if (*(uintptr_t*)(cat + CAT_CONTAINER_OFFSET)) continue;

        auto angle = swung[i].angle * RADIANS_PER_DEGREE;
        auto swing = swung[i].speed * RADIANS_PER_DEGREE * RING_RADIUS * FRAME_SECONDS;
        auto position = (Point*)(*(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET);
        cat_pin(cat, { target.x + RING_RADIUS * std::sin(angle), target.y + RING_RADIUS * (1.0 - std::cos(angle)) });
        *(Point*)(*(uintptr_t*)(cat + CAT_PHYSICS_OFFSET) + PHYSICS_LAST_POSITION_OFFSET) = { position->x - moved.x - swing * std::cos(angle),
            position->y - moved.y - swing * std::sin(angle) };
    }
    if (!pipe) return;

    auto count = std::min((int)dropped.size(), ROLE_COUNT_MAX);
    auto mask = *(uintptr_t*)(pipe + PIPE_MASK_OFFSET);
    auto origin = *(Point*)(*(uintptr_t*)(pipe + PIPE_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET);
    auto spot = **(Point**)(pipe + PIPE_SPOTS_OFFSET);
    queue = { dropped, { mask, mask ? *(uintptr_t*)(mask - sizeof(uintptr_t)) : 0 }, { origin.x + spot.x, origin.y + spot.y - PIPE_SLOT_DROP }, pipe,
        dropped[(count - 1) / 2], 0, 0, REST_FRAME_FIRST + REST_FRAME_STEP * count };
    held = 0;

    for (auto role = 0; role < (int)dropped.size(); role++)
        cat_stuff(dropped[role], role < count ? role : ROLE_NONE, count);
    game::sound_play(queue.last, PIPE_SOUND);
    logger.write("cat_select: %d cats into the pipe", (int)dropped.size());
}

// The pipe spits its cats back out as it spits out its own: each pops from the mouth with the pipe's sound, thrown up
// and a little aside, tumbling as a ragdoll that spins against its throw, and is not taken again until it has landed.
static void queue_eject()
{
    auto spot = 0;
    for (auto cat : queue.cats)
    {
        auto side = spot % 2 ? -1.0 : 1.0;
        *(Mask*)(*(uintptr_t*)(cat + CAT_RENDERER_OFFSET) + RENDERER_MASK_OFFSET) = {};
        *(Point*)(*(uintptr_t*)(cat + CAT_TRANSFORM_OFFSET) + TRANSFORM_POSITION_OFFSET) = queue.mouth;
        *(Point*)(*(uintptr_t*)(cat + CAT_PHYSICS_OFFSET) + PHYSICS_VELOCITY_OFFSET) = { side * PIPE_EJECT_SPREAD * (1 + spot++ / 2), PIPE_EJECT_SPEED };
        *(double*)(*(uintptr_t*)(*(uintptr_t*)(cat + CAT_RAGDOLL_OFFSET) + RAGDOLL_BODY_OFFSET) + BODY_SPIN_OFFSET) = -side * PIPE_EJECT_SPIN;
        *(uintptr_t*)(cat + CAT_CONTAINER_OFFSET) = 0;
        *(uint8_t*)(cat + CAT_IS_EJECTED_OFFSET) = true;
        *(uint8_t*)(cat + CAT_IS_TUMBLING_OFFSET) = true;
        game::sound_play(cat, EJECT_SOUND);
    }

    queue = {};
}

static void send_hook(uintptr_t map);
static bool is_give_played(uintptr_t map, int npc);

// How many cats are down the pipe, its own one with them, and how many of them each NPC wants, for the map to show.
static void queue_tally()
{
    auto wants = *(uintptr_t*)(game::director_get() + DIRECTOR_NPCS_OFFSET) + NPCS_WANTS_OFFSET;
    auto cats = queue.cats;
    cats.push_back(queue.sent);
    queue.total = (int)cats.size();
    queue.isTitled = false;

    for (size_t npc = 0; npc < std::size(NPC_PIPES); npc++)
        queue.wanted[npc] = (int)std::count_if(cats.begin(), cats.end(), [&](uintptr_t cat) { return is_wanted(wants, (int)npc, cat_data(cat)); });
}

// Counts the stuffing's frames until the last cat rests in the mouth, then hands that cat to the pipe, with a tally of
// how many of the cats each NPC wants.
// If the pipe will not have it, or later spits it back out because the send was called off, the rest come out too.
// So do the cats still waiting their turn if the map is shut while its pipe clip is giving them one by one.
// Input is locked while that clip plays, so a clip that never reports its end is taken as ended after a while.
static void queue_update(ComponentList cats)
{
    auto catsEnd = cats.components + cats.count;
    auto isSentOut = std::find(cats.components, catsEnd, queue.sent) != catsEnd && *(uint8_t*)(queue.sent + CAT_IS_EJECTED_OFFSET);
    auto drawer = give ? drawer_get(*(uintptr_t*)(queue.pipe + COMPONENT_ENTITY_OFFSET)) : 0;
    auto isMapShut = drawer && *(uintptr_t*)(drawer + DRAWER_PANEL_OFFSET) != *(uintptr_t*)(givingMap + MAP_PANEL_OFFSET);
    if (isMapShut) give = nullptr;
    if (isMapShut) isGiveDue = false;
    if (queue.cats.empty() || isSentOut || isMapShut) return queue_eject();
    if (give && ++giveFrames > GIVE_FRAMES_MAX) return send_hook(givingMap);
    if (queue.sent || ++queue.frame < queue.rest) return;

    auto last = is_listed(queue.cats, queue.last) ? queue.last : queue.cats.back();
    std::erase(queue.cats, last);
    queue.sent = last;
    queue_tally();
    insert_original(queue.pipe, last);
    if (**(uintptr_t**)(queue.pipe + PIPE_SLOTS_OFFSET) == last) return;

    queue.cats.push_back(last);
    queue_eject();
}

static void pipe_update_hook(uintptr_t pipe)
{
    pipe_update_original(pipe);
    if (pipe == queue.pipe) queue_update(game::components_get(*(uintptr_t*)(pipe + COMPONENT_SCENE_OFFSET), cat_type_get()));
}

// The NPC map lights the NPCs that want the pipe's cat. With more cats down the pipe, an NPC that wants any of them
// counts as wanting that cat, so the map lights every NPC the stuffing has something for.
static bool wanted_hook(uintptr_t wants, int npc, uintptr_t catData)
{
    if (is_wanted(wants, npc, catData)) return true;
    if (!queue.sent || catData != cat_data(queue.sent)) return false;

    return std::any_of(queue.cats.begin(), queue.cats.end(), [&](uintptr_t cat) { return is_wanted(wants, npc, cat_data(cat)); });
}

// The map's send gives the picked NPC the pipe's cat, whether the NPC wants it or not. If it does not, a cat down the
// pipe that it does want takes that cat's place: on the map, so the rest of the send is about the new one, and as the
// gift itself. The pipe's cat joins the others, to come back out if nothing wants it.
static void donate_hook(uintptr_t npcs, int npc, uintptr_t catData, int amount)
{
    auto wants = npcs + NPCS_WANTS_OFFSET;
    auto isUnwanted = sendingMap && queue.sent && catData == cat_data(queue.sent) && !is_wanted(wants, npc, catData);
    auto wanted = isUnwanted ? std::find_if(queue.cats.begin(), queue.cats.end(), [&](uintptr_t cat) { return is_wanted(wants, npc, cat_data(cat)); }) : queue.cats.end();
    if (wanted != queue.cats.end())
    {
        auto cat = *wanted;
        queue.cats.erase(wanted);
        queue.cats.push_back(queue.sent);
        container_remove(queue.pipe, queue.sent);
        queue.sent = cat;
        catData = cat_data(cat);
        *(Mask*)(sendingMap + MAP_CAT_OFFSET) = { cat, *(uintptr_t*)(cat - sizeof(uintptr_t)) };
    }

    donate_original(npcs, npc, catData, amount);
}

// The map's header names the pipe's one cat. For a stuffing it says how many cats there are, from the mod's own text.
static void header_set(uintptr_t map)
{
    MsvcString name;
    MsvcString wide;
    game::string_build(name, HEADER_CHILD);
    auto renderer = *(uintptr_t*)(*(uintptr_t*)(map + MAP_PANEL_OFFSET) + PANEL_RENDERER_OFFSET);
    auto header = renderer ? child_find(renderer, &name) : 0;
    if (!header || !strstr(image.rtti_name_get(header), TEXT_BOX_RTTI)) return;

    game::wide_localize(wide, HEADER_KEY);
    std::wstring text = game::wide_text_get(wide);
    game::wide_destroy(wide);
    if (auto mark = text.find(COUNT_MARK); mark != std::wstring::npos) text.replace(mark, 1, std::to_wstring(queue.total));

    game::wide_build(wide, text.c_str());
    game::text_set(header, wide);
    game::wide_destroy(wide);
}

// The map writes each NPC's cats given so far, as "8/10", once a frame and in the order of the NPCs' table. While it
// shows a stuffing, every NPC that wants any of the cats gets its share of them written after it, as "2/4". The game's setter keeps the text it is handed, so the one it is not handed is destroyed here.
static void favor_set_hook(uintptr_t textBox, MsvcString* text, bool isKey, bool isMarkup)
{
    std::string shown = favorIndex == FAVOR_NONE ? "" : game::text_get(*text);
    auto entry = npcTable[0] + (shown.find('/') == std::string::npos ? favorIndex : favorIndex++) * NPC_ENTRY_SIZE;
    auto npc = !shown.empty() && shown.find('/') != std::string::npos && entry < npcTable[1] ? *(int*)(entry + NPC_ENTRY_NUMBER_OFFSET) : FAVOR_NONE;
    auto wanted = npc >= 0 && npc < (int)std::size(NPC_PIPES) ? queue.wanted[npc] : 0;
    if (!wanted) return favor_set_original(textBox, text, isKey, isMarkup);

    MsvcString share;
    game::string_build(share, (shown + SHARE_GAP + std::to_string(wanted) + '/' + std::to_string(queue.total)).c_str());
    game::string_destroy(*text);
    favor_set_original(textBox, &share, isKey, isMarkup);
}

// While the map shows a stuffing's cat, its header is set once and its favour texts are counted as it writes them.
// A pipe clip due to play again for the next cat is started here, a frame after the send asked for it: the send is
// called from the clip's own last frame, which then stops the clip. Without the clip the next cat is given at once.
static void map_update_hook(uintptr_t map)
{
    auto isStuffing = queue.sent && queue.total > 1 && *(uint8_t*)(map + MAP_IS_PIPE_OFFSET) && *(uintptr_t*)(map + MAP_CAT_OFFSET) == queue.sent;
    if (isStuffing && !queue.isTitled) header_set(map);

    queue.isTitled = queue.isTitled || isStuffing;
    favorIndex = isStuffing ? 0 : FAVOR_NONE;
    map_update_original(map);
    favorIndex = FAVOR_NONE;
    if (!isGiveDue || map != givingMap) return;

    isGiveDue = false;
    if (!is_give_played(map, *(int*)(map + MAP_NPC_OFFSET))) send_hook(map);
}

// The NPC's pipe on the map, played again from the cat going into it, with its sound. False if the map has no such clip.
static bool is_give_played(uintptr_t map, int npc)
{
    MsvcString name;
    auto renderer = *(uintptr_t*)(*(uintptr_t*)(map + MAP_PANEL_OFFSET) + PANEL_RENDERER_OFFSET);
    game::string_build(name, npc >= 0 && npc < (int)std::size(NPC_PIPES) ? NPC_PIPES[npc] : "");
    auto pipe = renderer ? child_find(renderer, &name) : 0;
    if (!pipe || !clip::is_movie_clip(pipe)) return false;

    clip::play(pipe, GIVE_LABEL);
    game::sound_play(map, GIVE_SOUND);
    return true;
}

// The map shows a cat going into the picked NPC's pipe, and that clip's last frame runs the map's send: the gift of
// the pipe's one cat, then a short wait before leaving. With more cats down the pipe that this NPC still wants, the wait
// is put off and the clip is played again, and each time it ends the same send is run for the next of those cats, by
// handing the map that cat. The send unlocks input, so it is locked again for the clip, as the game locks it for the first.
// An NPC stops wanting cats once it has its fill. A gift that fills it makes a visit to it due, which the game pays
// after the wait. Then the wait runs and the cats still down the pipe come back out, so nothing more is given first.
// Otherwise, when the NPC has its cats and others are still down the pipe, the map stays for them instead:
// one of them is seated in the pipe as its cat, marked as already sent down so the pipe plays nothing more on it, and
// the map is asked for its pipe view and set up anew around it. Shutting the map then spits them all out.
static void send_hook(uintptr_t map)
{
    auto action = *(uintptr_t**)(map + MAP_ACTION_OFFSET);
    auto isPiped = queue.pipe && *(uint8_t*)(map + MAP_IS_PIPE_OFFSET);
    auto isFirst = isPiped && action && *(uintptr_t*)(map + MAP_CAT_OFFSET);
    if (!isFirst && !(isPiped && give && map == givingMap)) return send_original(map);

    auto wants = *(uintptr_t*)(game::director_get() + DIRECTOR_NPCS_OFFSET) + NPCS_WANTS_OFFSET;
    auto is_next = [&](uintptr_t cat) { return is_wanted(wants, *(int*)(map + MAP_NPC_OFFSET), cat_data(cat)); };
    auto next = isFirst ? queue.cats.end() : std::find_if(queue.cats.begin(), queue.cats.end(), is_next);
    uintptr_t closure[] = { 0, map };
    if (isFirst) give = ((Update*)*action)[FUNCTION_CALL_SLOT];
    if (next != queue.cats.end())
    {
        auto cat = *next;
        queue.cats.erase(next);
        *(Mask*)(map + MAP_CAT_OFFSET) = { cat, *(uintptr_t*)(cat - sizeof(uintptr_t)) };
        give((uintptr_t)closure);
    }

    giveFrames = 0;
    givingMap = map;
    sendingMap = isFirst ? map : 0;
    send_original(map);
    sendingMap = 0;
    if (std::any_of(queue.cats.begin(), queue.cats.end(), is_next))
    {
        *(double*)(map + MAP_TIMER_OFFSET) = 0.0;
        isGiveDue = true;
        return lock(map);
    }

    logger.write("cat_select: npc %d has its cats, %d are left down the pipe", *(int*)(map + MAP_NPC_OFFSET), (int)queue.cats.size());
    auto npc = *(int*)(map + MAP_NPC_OFFSET);
    auto isDue = npc >= 0 && npc < (int)std::size(NPC_PIPES) && *(uint8_t*)(*(uintptr_t*)(game::director_get() + DIRECTOR_NPCS_OFFSET) + npc * NPC_SIZE + NPCS_IS_DUE_OFFSET);
    give = nullptr;
    givingMap = 0;
    isGiveDue = false;
    if (queue.cats.empty() || isDue) return queue_eject();

    auto seated = queue.cats.front();
    queue.cats.erase(queue.cats.begin());
    queue.sent = seated;
    insert_original(queue.pipe, seated);
    if (**(uintptr_t**)(queue.pipe + PIPE_SLOTS_OFFSET) != seated)
    {
        queue.cats.push_back(seated);
        return queue_eject();
    }

    *(int*)(queue.pipe + PIPE_IS_SENDING_OFFSET) = true;
    *(Mask*)(map + MAP_CAT_OFFSET) = { seated, *(uintptr_t*)(seated - sizeof(uintptr_t)) };
    *(double*)(map + MAP_TIMER_OFFSET) = 0.0;
    *(uint8_t*)(map + MAP_IS_PIPE_ASKED_OFFSET) = true;
    queue_tally();
    map_setup(map);
}

// With nothing held, a Ctrl click on a cat adds it to the selection or takes it out. A press on empty floor drags out
// a box, and the cats whose middle lies inside become the selection. The hovered cat is the one showing its large name tag.
static void select_update(uintptr_t manager, ComponentList cats, bool isControlHeld)
{
    auto catsEnd = cats.components + cats.count;
    auto hovered = std::find_if(cats.components, catsEnd, [](uintptr_t cat) { return *(uint8_t*)(*(uintptr_t*)(cat + CAT_HOVER_TAG_OFFSET) + RENDERER_IS_VISIBLE_OFFSET); });
    auto isPressed = input::is_button_pressed(MouseButton::LEFT);
    Point cursor;
    cursor_get(camera_get(CAMERA_MAIN), &cursor);

    if (isPressed && isControlHeld && hovered != catsEnd && !std::erase(selection, *hovered)) selection.push_back(*hovered);
    if (isPressed && !isControlHeld && hovered == catsEnd && !game::button_hovered_get(manager, true))
    {
        isBoxing = true;
        boxStart = cursor;
    }
    if (!isBoxing) return;

    auto [left, right] = std::minmax(boxStart.x, cursor.x);
    auto [top, bottom] = std::minmax(boxStart.y, cursor.y);
    selection.clear();
    for (auto cat = cats.components; cat != catsEnd; cat++)
    {
        auto point = cat_point_get(*cat);
        if (point.x >= left && point.x <= right && point.y >= top && point.y <= bottom) selection.push_back(*cat);
    }

    box_show(manager, dragBox, { left, right, top, bottom }, OPAQUE_ALPHA);
}

// Selected cats breathe white. A cat that left the selection gets its colours back, if it still exists.
static void selection_show(ComponentList cats)
{
    auto catsEnd = cats.components + cats.count;
    for (auto cat : tinted)
        if (!is_listed(selection, cat) && std::find(cats.components, catsEnd, cat) != catsEnd) tint_set(*(uintptr_t*)(cat + CAT_RENDERER_OFFSET), 0.0f);
    tinted = selection;

    for (auto cat : selection)
        tint_set(*(uintptr_t*)(cat + CAT_RENDERER_OFFSET), TINT_MAX * (float)pulse_get());
}

// A new click manager means a new house scene, whose cats and box borders went with the old one.
// While Ctrl is down the game is shown a click already held, so it picks nothing up and the click only selects.
// Cats cannot be clicked while the furniture drawer is open, so nothing is selected then either.
static void click_hook(uintptr_t manager)
{
    if (manager != boxManager)
    {
        bundle.clear();
        selection.clear();
        tinted.clear();
        queue = {};
        dragBox = {};
        isBoxing = false;
        boxManager = manager;
    }

    auto& held = *(uintptr_t*)(manager + MANAGER_HELD_OFFSET);
    auto action = (double*)(input_get(manager) + INPUT_CLICK_OFFSET);
    auto isControlHeld = input::is_key_held(VK_CONTROL);
    auto wasHeld = held != 0;
    double previous[ACTION_VALUES] = { action[0], action[1] };

    if (isControlHeld && !wasHeld) std::copy_n(action + ACTION_VALUES, ACTION_VALUES, action);
    click_original(manager);
    std::copy_n(previous, ACTION_VALUES, action);

    auto cats = game::components_get(*(uintptr_t*)(manager + COMPONENT_SCENE_OFFSET), cat_type_get());
    auto is_gone = [&](uintptr_t cat) { return std::find(cats.components, cats.components + cats.count, cat) == cats.components + cats.count; };
    std::erase_if(selection, is_gone);
    std::erase_if(bundle, is_gone);
    std::erase_if(queue.cats, is_gone);

    auto drawer = drawer_get(*(uintptr_t*)(manager + COMPONENT_ENTITY_OFFSET));
    auto panel = drawer ? *(uintptr_t*)(drawer + DRAWER_PANEL_OFFSET) : 0;
    auto isFree = !held && !(panel && *(uint8_t*)(panel + PANEL_IS_OPEN_OFFSET));
    if (!isFree || !input::is_button_held(MouseButton::LEFT))
    {
        box_hide(dragBox);
        isBoxing = false;
    }

    if (held && !wasHeld) bundle_pickup(held);
    if (held) bundle_carry(held);
    else bundle_clear();

    if (isFree) select_update(manager, cats, isControlHeld);
    else if (!held) selection.clear();
    selection_show(cats);
}

// The game parses a swf out of the file's bytes its reader points at. When the file is the cat rig's, the reader is
// pointed at a copy with the stuffing's parts spliced in from the mod's own swf. The copy stays for good, since the
// game decodes tags out of it later. Without the splice the stuffing is off, and a bundle on the pipe is the game's own drop.
static void parse_hook(uintptr_t reader)
{
    std::string path = game::text_get(*(MsvcString*)(reader + READER_PATH_OFFSET));
    if (path.ends_with(RIG_FILE))
    {
        std::vector<uint8_t> roles;
        auto file = _wfopen(rolesPath.c_str(), L"rb");
        for (uint8_t block[BUFSIZ]; file;)
        {
            auto count = fread(block, 1, sizeof(block), file);
            roles.insert(roles.end(), block, block + count);
            if (count < sizeof(block)) break;
        }
        if (file) fclose(file);

        isRigSpliced = rig_splice::is_spliced(*(uint8_t**)(reader + READER_DATA_OFFSET), roles, rig);
        logger.write("cat_select: rig %s, %d bytes of roles, %s", path.c_str(), (int)roles.size(), isRigSpliced ? "spliced" : "left as it is");
        if (isRigSpliced)
        {
            *(uint8_t**)(reader + READER_DATA_OFFSET) = rig.data();
            *(int*)(reader + READER_SIZE_OFFSET) = (int)rig.size();
        }
    }

    parse_original(reader);
}

static void hook_create(const char* name, uintptr_t target, void* detour, void** original)
{
    auto status = target ? MH_CreateHook((void*)target, detour, original) : MH_ERROR_FUNCTION_NOT_FOUND;
    logger.write("cat_select: %s at %p, %s", name, (void*)target, MH_StatusToString(status));
}

void CatSelect::load(const std::wstring& directory)
{
    if (!settings.is_enabled("cat_select") || !is_loaded()) return;

    auto click = (uintptr_t)image.vtable_slot_get(CLICK_RTTI, COMPONENT_UPDATE_SLOT);
    drawer_get = click ? (Get)image.call_find(click, CallSide::AFTER, DRAWER_GET_CALL) : nullptr;
    input_get = click ? (Get)image.call_find(click, CallSide::AFTER, INPUT_GET_CALL) : nullptr;
    release = click ? (Update)image.call_find(click, CallSide::AFTER, RELEASE_CALL) : nullptr;
    insert = release ? (Insert)image.call_find((uintptr_t)release, CallSide::AFTER, INSERT_CALL) : nullptr;
    container_remove = insert ? (Insert)image.call_find((uintptr_t)insert, CallSide::AFTER, REMOVE_CALL) : nullptr;
    cat_type_get = (TypeGet)image.vtable_slot_get(CAT_RTTI, COMPONENT_TYPE_SLOT);
    pipe_type_get = (TypeGet)image.vtable_slot_get(PIPE_RTTI, COMPONENT_TYPE_SLOT);
    logger.write("cat_select: drawer %p, input %p, release %p, insert %p, remove %p, type %p, pipe %p", (void*)drawer_get, (void*)input_get,
        (void*)release, (void*)insert, (void*)container_remove, (void*)cat_type_get, (void*)pipe_type_get);
    if (!drawer_get || !input_get || !release || !insert || !container_remove || !cat_type_get || !pipe_type_get) return;

    hook_create("click", click, (void*)click_hook, (void**)&click_original);
    hook_create("release", (uintptr_t)release, (void*)release_hook, (void**)&release_original);
    hook_create("insert", (uintptr_t)insert, (void*)insert_hook, (void**)&insert_original);

    auto pipeUpdate = (uintptr_t)image.vtable_slot_get(PIPE_RTTI, COMPONENT_UPDATE_SLOT);
    auto send = image.function_find_code(SEND_CODE);
    cat_data_get = pipeUpdate ? (CatDataGet)image.call_find(pipeUpdate, CallSide::AFTER, CAT_DATA_GET_CALL) : nullptr;
    auto wanted = pipeUpdate ? image.call_find(pipeUpdate, CallSide::AFTER, IS_WANTED_CALL) : 0;
    auto donate = image.function_find_code(DONATE_CODE);
    play = pipeUpdate ? (Play)image.call_find(pipeUpdate, CallSide::AFTER, PLAY_CALL) : nullptr;
    child_find = pipeUpdate ? (ChildFind)image.call_find(pipeUpdate, CallSide::AFTER, CHILD_FIND_CALL) : nullptr;
    lock = (Update)image.function_find_code(LOCK_CODE);
    map_setup = (Update)image.function_find(MAP_SETUP_ANCHOR);

    auto mapUpdate = (uintptr_t)image.vtable_slot_get(MAP_RTTI, COMPONENT_UPDATE_SLOT);
    auto favorSet = mapUpdate ? image.call_find(mapUpdate, CallSide::AFTER, FAVOR_SET_CALL) : 0;
    auto wantedSite = pipeUpdate && wanted ? image.call_site_find(pipeUpdate, wanted) : 0;
    for (auto at = wantedSite; at && at > wantedSite - TABLE_LOAD_REACH && !npcTable; at--)
        if (!memcmp((void*)at, TABLE_LOAD_CODE, sizeof(TABLE_LOAD_CODE))) npcTable = (uintptr_t*)(at + sizeof(TABLE_LOAD_CODE) + sizeof(int32_t) + *(int32_t*)(at + sizeof(TABLE_LOAD_CODE)));
    logger.write("cat_select: send %p, cat data %p, wanted %p, donate %p, play %p", (void*)send, (void*)cat_data_get, (void*)wanted, (void*)donate, (void*)play);
    if (!cat_data_get || !wanted || !donate || !play || !child_find || !lock || !map_setup) return;

    auto swfLoad = image.function_find(SWF_LOAD_ANCHOR);
    rolesPath = directory + ROLES_FILE;
    hook_create("send", send, (void*)send_hook, (void**)&send_original);
    hook_create("wanted", wanted, (void*)wanted_hook, (void**)&is_wanted);
    hook_create("donate", donate, (void*)donate_hook, (void**)&donate_original);
    logger.write("cat_select: lock %p, map %p, favor %p, npcs %p", (void*)lock, (void*)mapUpdate, (void*)favorSet, (void*)npcTable);
    if (!favorSet || !npcTable) return;

    hook_create("map", mapUpdate, (void*)map_update_hook, (void**)&map_update_original);
    hook_create("favor", favorSet, (void*)favor_set_hook, (void**)&favor_set_original);
    hook_create("pipe", pipeUpdate, (void*)pipe_update_hook, (void**)&pipe_update_original);
    hook_create("parse", swfLoad ? image.call_find(swfLoad, CallSide::AFTER, PARSE_CALL) : 0, (void*)parse_hook, (void**)&parse_original);
    hook_create("cat", (uintptr_t)image.vtable_slot_get(CAT_RTTI, COMPONENT_UPDATE_SLOT), (void*)cat_update_hook, (void**)&cat_update_original);
    hook_create("physics", (uintptr_t)image.vtable_slot_get(PHYSICS_RTTI, COMPONENT_UPDATE_SLOT), (void*)physics_update_hook, (void**)&physics_update_original);
}
