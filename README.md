# Mewgenics General Enhancement Mod

![Thumbnail](screenshots/thumbnail.png)

An enhancement mod for *Mewgenics*. This mod is intended to be a grouped address for a lot of issues with the game which I've had, without infringing on any (major) game balance or broader design decisions. Some of these are addressed by other mods, but I wanted an experience that feels very faithful to the game's presentation and doesn't stick out as an obvious modded addition.

### Quick ramble: "quality of life"

Some might disparage a mod like this and say, "oh, quality of life? That just means you HATE a game and want to sand off all the edges, conflict and design the game has". Truthfully, this mod does do quite a bit in likely diminishing intentional design: the chaos of the house, decorating it, breeding cats, the invisible traps, etc.

In a way, YES, actually! I am completely okay with mods that claim to be "quality of life". Video games are meant to be fun for the user. A player might find a lot of fun in a specific aspect of a game; for Mewgenics, I'm a player who loves the adventuring part of the game most, because that's where the richest, most complex part of it is. Can you blame for wanting to enjoy that part of the game for my playtime instead of the flavorful-yet-rather-irksome part of the house gameplay, or all the animations which were nice at first and a little bothersome to see for the 297th time? 

Maybe "quality of life" isn't the best term to paint a mod like this, but it's what's stuck for it. A mod exists like this to emphasize parts of the game a player enjoys the most. Maybe someone will understand what I mean.

### Clarification
This mod was developed with the assistance of a large language model.

## Features
Every feature can be turned off in `settings.ini` (see [Settings](#settings)).

### Speed
- **Skip EVERYTHING:** Click to skip through many of the game's animations, dialogues, cutscenes and other disruptions. Time to skip cutscenes reduced. With all of these changes, I would estimate a run is about **1.5x faster**. There is a LOT of downtime in this game and I'm surprised it hasn't bugged a lot of people.
- **Auto-continue:** The game now skips the intro, main menu, and file select, and will go immediately into the file you played last. (Needing to do that song and dance on a lot of games is a pet peeve I have...)
- **Steven:** Dialogue reduced heavily.
- **Auto equip:** An *Auto Equip* button in the inventory, before and during a run, equips the shown cat from storage or the backpack, weighing each item's stats, rarity and passives against the cat's collar, stats and abilities, plus item sets. It fills empty slots first. Press it again to swap everything, and again for the next best selection. Quest items, consumables, cursed items and the Fancy Bow are left alone.

![Auto Equip](screenshots/auto_equip.png)

### Clarity
**English, Español, Français, Deutsch, Italiano, Português (Brasil), Русский, 한국어, 日本語, 简体中文 OK!**

- **Map tooltips:** Every world map node has a title and description upon hover. I wrote these myself, hopefully they slot in nicely!
- **Battle preview:** Hover over a battle node to see portraits of its enemies. Click (or right click) on it to preview the encounter. The game isn't deterministic on run start, so this might not always be accurate.
- **Event outcomes:** Hover over an option in an event to preview its outcomes and chances.
- **Rewritten descriptions:** All enemy, item, and ability descriptions have been touched up to be far more detailed. There's a new icon set .swf borrowing from the game's to visually depict descriptions better. Flavor text is preserved when present, so it's not overly clerical. These can be extremely overzealous, but this IS a strategy game, so the more information the better, yeah? 
- **Upgrade tooltips:** Hovering over an ability will also preview its upgraded version. Items that grant an upgraded passive show both the passive and its upgrade. A cat's mutation tooltips also explain the keywords they mention.
- **Item sets:** item tooltips show each set the item belongs to and how far the cat is to getting them (i.e., `Medical Set (0/3)`).

![Battle Portraits](screenshots/preview_hover.png)

![Battle Preview](screenshots/preview.png)

![Event Outcomes](screenshots/event.png)

![Rewritten Descriptions](screenshots/enemy.png)

![Upgrade Tooltips](screenshots/upgraded.png)

![Item Sets](screenshots/item_set.png)

### Camera
- **Adventures:** Zoom and pan around the current chapter to see all of its nodes (and being able to preview their battles). Middle click or left click on non-node area to pan. Mouse wheel to zoom.
- **House:** A better free camera for the house. Middle click to pan. Mouse wheel to zoom. Zooming in on a room focuses it, so cycling through cats stays in that room.

![Map Zoom](screenshots/map.png)

![House Zoom](screenshots/house.png)

### House
- **Cat selection:** You can now multiselect cats by either drawing a box (with left click) or Ctrl + clicking them. This also extends to piping them. NPCs will be able to take multiple cats at once now (with new animations)! 
- **Furniture editing:** You can now multiselect furniture and move it around in bulk! Right click a placed piece to bring it instantly back into storage!
- **Furniture menu:** Your collection of furniture expands like the inventory does rather than being limited to showing 21 at a time.
- **Auto furnish:** Automatically optimize a house's room with this feature. Choose which stats you'd like the room to optimize (Comfort, Stimulation, Appeal, Health, and Mutation), hit Auto Furnish, then click a room. You can choose to prioritize high stats, low stats (negative), or neutral (don't care).

![Cat Selection](screenshots/cat_select.png)

![Cats Down the Pipe](screenshots/cat_pipe.png)

![Wee](screenshots/pipe_stuff_5.gif)

![Auto Furnish](screenshots/auto_furnish.png)

### Battles
- **Manual unit pathing:** You can now manually draw a cat's path rather than it being determined by the game's algorithm (this behavior is still in the game).
- **Visible traps:** Fenrir's traps (or other cases of invisible traps) are now rendered fully. Units will not ignore these when pathfinding. This is a design that could be bested by putting sticky notes on your screen where the traps are, so I feel this is reasonable.
- **Toadie tell:** Toadies (the enemies that disguise into props in the Caves) will now have a tell for when they Disguise into a prop. Toadies that begin disguised in a battle are not affected. Again, this design is just a "sticky note on screen" issue.

## Settings
`mods/mewgenics-enhancement/settings.ini` holds one `key = value` line per feature. `1` turns it on, `0` off, and a missing key counts as on. With [Mewtator](https://github.com/dancomstock/mewtator), the same settings show as checkboxes under Mod Settings.

| Key | Feature |
|---|---|
| `skip_battle_start` | Click skips the battle intro banners |
| `skip_battle_end` | Click skips victory and defeat banners |
| `skip_level_up` | Click skips the level-up transition |
| `skip_loot_floaters` | Click skips loot flying into the inventory |
| `skip_map_enter` | Click skips map node transitions |
| `skip_map_walk` | Click speeds up walking on the map |
| `skip_npc_intro` | Click skips NPC intros |
| `skip_event_animations` | Click skips event animations |
| `skip_cutscenes` | Faster cutscene skip and run cutscene skips |
| `skip_dialogue` | Hold to skip scripted dialogue |
| `treasure_room` | Faster treasure chests |
| `steven_dialogue` | Steven's lectures cut to one line |
| `auto_continue` | Launch straight into the last save |
| `auto_equip` | Auto Equip button in the inventory |
| `map_tooltips` | World map node tooltips |
| `battle_preview` | Enemy portraits in battle node tooltips |
| `encounter_preview` | Right click preview of a battle |
| `event_odds` | Event outcome chances and results |
| `rewritten_descriptions` | Rewritten descriptions and keyword tooltips |
| `upgrade_tooltips` | Upgraded ability and passive tooltips |
| `item_sets` | Item set progress tooltips |
| `map_camera` | World map zoom and pan |
| `house_camera` | House zoom and pan |
| `cat_select` | Box select and Ctrl click cats to carry them together |
| `furniture_select` | Box select to move or store furniture together |
| `furniture_store` | Right click stores placed furniture |
| `furniture_click_exact` | Furniture is clicked only on its own cells |
| `furniture_grid` | Furniture menu grows to fit |
| `furniture_sort_tooltips` | Tooltips on the furniture menu's sort buttons |
| `furniture_sort_lowest` | Stat sort button also sorts lowest first |
| `furniture_furnish` | Auto Furnish button refurnishes a room by its stat buttons |
| `path_drawing` | Draw movement paths |
| `visible_traps` | Enemy traps stay visible |
| `toadie_tell` | Disguised Toadies give themselves away |

## Install
The mod has two parts: data (loaded by the game's `-modpaths`) and a DLL (loaded by [Mewjector](https://github.com/githubuser508/mewjector) or the game's `-loaddlls`).

Tested on *Mewgenics* 1.2, build 21712. Game updates can move what the mod hooks: if a feature stops working, `mewgenics-enhancement.log` next to the DLL says which hook went missing.

### With Mewtator and Mewjector
1. Install [Mewjector](https://github.com/githubuser508/mewjector): `version.dll` and `chainloader.ini` go next to `Mewgenics.exe`.
2. Put the `mewgenics-enhancement` folder into Mewtator's mods folder, enable it, and turn on DLL mods in Mewtator's settings.
3. Launch through Mewtator.

### Manually
1. Copy the `mewgenics-enhancement` folder into the game's `mods` folder (create it if needed), so the DLL ends up at `Mewgenics/mods/mewgenics-enhancement/mewgenics-enhancement.dll`.
2. Either install Mewjector and add the DLL to the `[LoadOrder]` section of its `chainloader.ini` (Mewjector only scans the top of `mods`, not mod folders):
   ```ini
   Mod10=mewgenics-enhancement\mewgenics-enhancement.dll
   ```
   and set the game's Steam launch options to:
   ```
   %command% -modpaths 1 mods/mewgenics-enhancement
   ```
   On Linux (Proton), Wine must be told to use Mewjector's `version.dll` (Mewtator does this itself):
   ```
   WINEDLLOVERRIDES="version=n,b" %command% -modpaths 1 mods/mewgenics-enhancement
   ```
   Or, without Mewjector, let the game load the DLL itself (it shows a warning box at every launch):
   ```
   %command% -modpaths 1 mods/mewgenics-enhancement -loaddlls 1 mods/mewgenics-enhancement/mewgenics-enhancement.dll
   ```
   The `1` after each option matters: without a count, the option takes every argument after it.

If the DLL ends up loaded twice (by Mewjector and `-loaddlls`), only the first copy runs.

## Build
The mod is a Windows DLL, built with MinGW-w64 GCC (C++20) and linked fully static. [MinHook](https://github.com/TsudaKageyu/minhook) is the only dependency, included as a submodule.

After cloning and entering the repository directory, initialize the submodules:

```sh
git submodule update --init --recursive
```

### Windows (on Linux)
```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw_toolchain.cmake
cmake --build build -j
```

### Windows (MSys2)
```sh
cmake -B build -G "MinGW Makefiles"
cmake --build build -j
```

### Release
```sh
cmake --build build --target release
```
This writes `build/release/mewgenics-enhancement.zip`: the mod files, the DLL and the licenses, without the log, saved state or edited settings a played build folder collects.

## License
[CC0 1.0](LICENSE): public domain. [MinHook](https://github.com/TsudaKageyu/minhook) is under its own BSD license, shipped with the mod as `MinHook-LICENSE.txt`.
