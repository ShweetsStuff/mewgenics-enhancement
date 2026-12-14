#include "rig_splice.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

namespace rig_splice
{
    constexpr char RIG_NAME[] = "FlatCat";
    constexpr char ROLE_PREFIX[] = "pipe_stuff_";
    constexpr char ANCHOR_LABEL[] = "pipe_down";
    constexpr char SIGNATURE = 'F';
    constexpr uint16_t TAG_END = 0;
    constexpr uint16_t TAG_SHOW_FRAME = 1;
    constexpr uint16_t TAG_PLACE = 26;
    constexpr uint16_t TAG_REMOVE = 28;
    constexpr uint16_t TAG_SPRITE = 39;
    constexpr uint16_t TAG_FRAME_LABEL = 43;
    constexpr uint16_t TAG_SYMBOL_CLASS = 76;
    constexpr uint16_t DEFINE_TAGS[] = { 2, 6, 10, 11, 13, 20, 21, 22, 32, 33, 35, 36, 37, 39, 46, 48, 62, 75, 83, 84, 88, 90 };
    constexpr uint16_t LENGTH_LONG = 0x3f;
    constexpr int CODE_SHIFT = 6;
    constexpr uint8_t PLACE_HAS_CHARACTER = 0x02;
    constexpr size_t PLACE_DEPTH_OFFSET = 1;
    constexpr size_t PLACE_CHARACTER_OFFSET = 3;
    constexpr size_t SPRITE_FRAMES_OFFSET = 2;
    constexpr size_t SPRITE_TAGS_OFFSET = 4;
    constexpr size_t SWF_LENGTH_OFFSET = 4;
    constexpr size_t SWF_FRAME_OFFSET = 8;
    constexpr size_t SWF_RATE_SIZE = 4;
    constexpr int FRAME_BITS_SHIFT = 3;
    constexpr int FRAME_FIELDS = 4;
    constexpr int FRAME_COUNT_BITS = 5;

    struct Tag
    {
        const uint8_t* head;
        const uint8_t* body;
        uint32_t length;
        uint16_t code;
    };

    // What a swf holds that the splice needs: its sprites by character, its exports, and its highest character.
    struct Scan
    {
        std::map<uint16_t, Tag> sprites;
        std::vector<std::pair<uint16_t, const char*>> exports;
        uint16_t characterMax;
    };

    template <typename Value> static Value value_read(const uint8_t* at)
    {
        Value value;
        memcpy(&value, at, sizeof(value));
        return value;
    }

    template <typename Value> static void value_write(std::vector<uint8_t>& out, Value value)
    {
        out.insert(out.end(), (uint8_t*)&value, (uint8_t*)&value + sizeof(value));
    }

    // Runs over a list of tags up to and with its end tag.
    template <typename Visit> static void tags_visit(const uint8_t* at, Visit visit)
    {
        for (;;)
        {
            auto header = value_read<uint16_t>(at);
            auto isLong = (header & LENGTH_LONG) == LENGTH_LONG;
            Tag tag = { at, at + sizeof(uint16_t) + (isLong ? sizeof(uint32_t) : 0), isLong ? value_read<uint32_t>(at + sizeof(uint16_t)) : header & LENGTH_LONG,
                (uint16_t)(header >> CODE_SHIFT) };
            visit(tag);
            if (tag.code == TAG_END) return;

            at = tag.body + tag.length;
        }
    }

    // A sprite always carries the long form of its length, and so does anything too long for the short one.
    static void tag_write(std::vector<uint8_t>& out, uint16_t code, const uint8_t* body, size_t length)
    {
        auto isLong = code == TAG_SPRITE || length >= LENGTH_LONG;
        value_write(out, (uint16_t)(code << CODE_SHIFT | (isLong ? LENGTH_LONG : length)));
        if (isLong) value_write(out, (uint32_t)length);
        out.insert(out.end(), body, body + length);
    }

    // A swf's tags start after its signature, length, frame rectangle, rate and frame count.
    static Scan swf_scan(const uint8_t* swf)
    {
        Scan scan = {};
        auto frameBits = FRAME_COUNT_BITS + FRAME_FIELDS * (swf[SWF_FRAME_OFFSET] >> FRAME_BITS_SHIFT);
        tags_visit(swf + SWF_FRAME_OFFSET + (frameBits + 7) / 8 + SWF_RATE_SIZE, [&](Tag tag)
        {
            auto isDefine = std::find(std::begin(DEFINE_TAGS), std::end(DEFINE_TAGS), tag.code) != std::end(DEFINE_TAGS);
            if (isDefine) scan.characterMax = std::max(scan.characterMax, value_read<uint16_t>(tag.body));
            if (tag.code == TAG_SPRITE) scan.sprites[value_read<uint16_t>(tag.body)] = tag;
            if (tag.code != TAG_SYMBOL_CLASS) return;

            auto at = tag.body + sizeof(uint16_t);
            for (auto left = value_read<uint16_t>(tag.body); left; left--)
            {
                scan.exports.push_back({ value_read<uint16_t>(at), (const char*)at + sizeof(uint16_t) });
                at += sizeof(uint16_t) + strlen((const char*)at + sizeof(uint16_t)) + 1;
            }
        });

        return scan;
    }

    // Sets the character of every placement in a sprite's body through a pick by depth. False if a depth has no pick.
    template <typename Pick> static bool is_placed(std::vector<uint8_t>& sprite, Pick pick)
    {
        auto isPlaced = true;
        tags_visit(sprite.data() + SPRITE_TAGS_OFFSET, [&](Tag tag)
        {
            if (tag.code != TAG_PLACE || !(tag.body[0] & PLACE_HAS_CHARACTER)) return;

            auto character = pick(value_read<uint16_t>(tag.body + PLACE_DEPTH_OFFSET));
            isPlaced = isPlaced && character;
            memcpy((uint8_t*)tag.body + PLACE_CHARACTER_OFFSET, &character, sizeof(character));
        });

        return isPlaced;
    }

    // The rig places pipe_down's clip on its labelled frame, and that clip places each of the cat's parts on a depth of
    // its own. A role places its parts on the same depths, so it is given the rig's characters for them.
    // Each role then gets a frame like pipe_down's own: its label and the same placement, with the role as the clip.
    // The roles' frames go after the rig's last, so whatever that still shows is removed first.
    bool is_spliced(const uint8_t* rigSwf, const std::vector<uint8_t>& rolesSwf, std::vector<uint8_t>& out)
    {
        if (rigSwf[0] != SIGNATURE || rolesSwf.size() <= SWF_FRAME_OFFSET || rolesSwf[0] != SIGNATURE) return false;

        auto rigScan = swf_scan(rigSwf);
        auto rolesScan = swf_scan(rolesSwf.data());
        auto is_role = [&](const std::pair<uint16_t, const char*>& symbol) { return !strncmp(symbol.second, ROLE_PREFIX, strlen(ROLE_PREFIX)) && rolesScan.sprites.count(symbol.first); };
        auto rigExport = std::find_if(rigScan.exports.begin(), rigScan.exports.end(), [](auto& symbol) { return !strcmp(symbol.second, RIG_NAME); });
        std::erase_if(rolesScan.exports, [&](auto& symbol) { return !is_role(symbol); });
        if (rigExport == rigScan.exports.end() || !rigScan.sprites.count(rigExport->first) || rolesScan.exports.empty()) return false;

        auto rig = rigScan.sprites[rigExport->first];
        std::set<uint16_t> shown;
        Tag clip = {};
        const uint8_t* rigEnd = nullptr;
        auto isAnchor = false;
        tags_visit(rig.body + SPRITE_TAGS_OFFSET, [&](Tag tag)
        {
            if (tag.code == TAG_FRAME_LABEL) isAnchor = !strcmp((const char*)tag.body, ANCHOR_LABEL);
            if (tag.code == TAG_SHOW_FRAME) isAnchor = false;
            if (tag.code == TAG_REMOVE) shown.erase(value_read<uint16_t>(tag.body));
            if (tag.code == TAG_END) rigEnd = tag.head;
            if (tag.code != TAG_PLACE) return;

            shown.insert(value_read<uint16_t>(tag.body + PLACE_DEPTH_OFFSET));
            if (isAnchor && !clip.head && (tag.body[0] & PLACE_HAS_CHARACTER)) clip = tag;
        });
        if (!clip.head || !rigScan.sprites.count(value_read<uint16_t>(clip.body + PLACE_CHARACTER_OFFSET))) return false;

        std::map<uint16_t, uint16_t> parts;
        auto anchor = rigScan.sprites[value_read<uint16_t>(clip.body + PLACE_CHARACTER_OFFSET)];
        tags_visit(anchor.body + SPRITE_TAGS_OFFSET, [&](Tag tag)
        {
            if (tag.code == TAG_PLACE && (tag.body[0] & PLACE_HAS_CHARACTER)) parts.insert({ value_read<uint16_t>(tag.body + PLACE_DEPTH_OFFSET), value_read<uint16_t>(tag.body + PLACE_CHARACTER_OFFSET) });
        });

        out.assign(rigSwf, rig.head);
        std::vector<uint8_t> frames(rig.body, rigEnd);
        auto frameCount = (uint16_t)(value_read<uint16_t>(rig.body + SPRITE_FRAMES_OFFSET) + rolesScan.exports.size());
        auto clipDepth = value_read<uint16_t>(clip.body + PLACE_DEPTH_OFFSET);
        memcpy(frames.data() + SPRITE_FRAMES_OFFSET, &frameCount, sizeof(frameCount));
        auto isClipShown = shown.erase(clipDepth) > 0;
        for (auto depth : shown)
            tag_write(frames, TAG_REMOVE, (uint8_t*)&depth, sizeof(depth));

        for (auto& [roleCharacter, label] : rolesScan.exports)
        {
            auto source = rolesScan.sprites[roleCharacter];
            auto character = ++rigScan.characterMax;
            std::vector<uint8_t> role(source.body, source.body + source.length);
            std::vector<uint8_t> frame(clip.body, clip.body + clip.length);
            memcpy(role.data(), &character, sizeof(character));
            memcpy(frame.data() + PLACE_CHARACTER_OFFSET, &character, sizeof(character));
            if (!is_placed(role, [&](uint16_t depth) { return parts.count(depth) ? parts[depth] : (uint16_t)0; })) return false;

            tag_write(out, TAG_SPRITE, role.data(), role.size());
            if (isClipShown) tag_write(frames, TAG_REMOVE, (uint8_t*)&clipDepth, sizeof(clipDepth));
            isClipShown = true;
            tag_write(frames, TAG_FRAME_LABEL, (const uint8_t*)label, strlen(label) + 1);
            tag_write(frames, TAG_PLACE, frame.data(), frame.size());
            tag_write(frames, TAG_SHOW_FRAME, nullptr, 0);
        }

        tag_write(frames, TAG_END, nullptr, 0);
        tag_write(out, TAG_SPRITE, frames.data(), frames.size());
        out.insert(out.end(), rig.body + rig.length, rigSwf + value_read<uint32_t>(rigSwf + SWF_LENGTH_OFFSET));

        auto length = (uint32_t)out.size();
        memcpy(out.data() + SWF_LENGTH_OFFSET, &length, sizeof(length));
        return true;
    }
}
