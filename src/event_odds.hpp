#pragma once

#include <cstdint>

// Hovering an event option shows a tooltip titled with the option ("[stat icon] Smash") and its outcome chances for
// the event's cat, computed with the game's own roll rules: Very Positive / Positive / Negative / Very Negative as
// integer percents, or Neutral for options with one outcome. Gray side tooltips explain the statuses, passives,
// abilities, items, units and weathers the outcomes mention, drawn as the game draws its own.
class EventOdds
{
public:
    void load();
    void update(uintptr_t event);
};

extern EventOdds eventOdds;
