#pragma once

#include "Pedals/Pedal.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

/**
    What stands on the board from left to right, which is also the way the signal flows: pedals (as slot
    numbers) and, when the board splits in two, a Splitter and a Mixer. Between those the signal runs along
    two paths, A and B, and each pedal there is on one of them.

    A pedal with a loop (PedalInfo::hasLoop) has a second item further along: its RECEIVE, where what it sent off
    comes back. Everything between the two is in its loop, or, between the Splitter and the Mixer, everything
    there on the pedal's own path.

    The whole row packs into one 64-bit number, so the audio thread always sees a complete board.
*/
struct BoardRow
{
    static constexpr int splitter = pe::kMaxSlots, mixer = pe::kMaxSlots + 1;
    static constexpr int maxLoops = 2; // as many as pack() has room for
    static constexpr int maxItems = pe::kMaxSlots + 2 + maxLoops;

    std::vector<int> items;
    uint32_t onB = 0; // one bit per slot: this pedal is on path B

    static constexpr bool isPedal (int item) noexcept { return item >= 0 && item < pe::kMaxSlots; }
    /** The RECEIVE of the pedal in a slot, as an item. */
    static constexpr int receiveOf (int slot) noexcept { return pe::kMaxSlots + 2 + slot; }
    static constexpr bool isReceive (int item) noexcept { return item >= receiveOf (0) && item < receiveOf (pe::kMaxSlots); }
    /** Whose RECEIVE this is. */
    static constexpr int ownerOf (int receive) noexcept { return receive - receiveOf (0); }

    int find (int item) const noexcept
    {
        const auto it = std::find (items.begin(), items.end(), item);
        return it != items.end() ? (int) (it - items.begin()) : -1;
    }
    bool isSplit() const noexcept { return find (splitter) >= 0 && find (mixer) >= 0; }
    /** Whether the item at this place is between the Splitter and the Mixer. */
    bool isBetween (int index) const noexcept { return isSplit() && index > find (splitter) && index < find (mixer); }
    int pedalCount() const noexcept { return (int) std::count_if (items.begin(), items.end(), isPedal); }
    int loopCount() const noexcept { return (int) std::count_if (items.begin(), items.end(), isReceive); }

    /** The path the item at this place is on (a RECEIVE is on its pedal's), for one between the Splitter and the Mixer. */
    bool isOnB (int index) const noexcept
    {
        const auto item = items[(size_t) index];
        return (onB >> (isReceive (item) ? ownerOf (item) : item) & 1u) != 0;
    }
    /** Whether the item at this place is in the loop of the pedal in ownerSlot. */
    bool isInLoop (int index, int ownerSlot) const noexcept
    {
        const auto from = find (ownerSlot), to = find (receiveOf (ownerSlot));
        return from >= 0 && index > from && index < to && (! isBetween (from) || isOnB (index) == isOnB (from));
    }
    /** ... or in any loop. */
    bool isInAnyLoop (int index) const noexcept
    {
        return std::any_of (items.begin(), items.end(), [&] (int item) { return isReceive (item) && isInLoop (index, ownerOf (item)); });
    }
    /** Where something added at the end goes: into a loop that reaches that far, as the pedal's manual would have it. */
    int endOfBoard() const noexcept
    {
        auto end = (int) items.size();
        while (end > 0 && isReceive (items[(size_t) end - 1]))
            --end;
        return end;
    }

    /** Puts right anything that can't be: one half of a split without the other, a Mixer before its Splitter, a
        pedal on path B where there is only one path, and loops that don't close where they opened.
        loopSlots: one bit per slot whose pedal has a loop. One without a RECEIVE gets one, as far along as it can be. */
    void tidy (uint32_t loopSlots)
    {
        const auto s = find (splitter), m = find (mixer);
        if ((s < 0) != (m < 0))
            items.erase (items.begin() + juce::jmax (s, m));
        else if (s > m)
            std::swap (items[(size_t) s], items[(size_t) m]);

        std::vector<int> owners, waiting; // the pedals with loops, from left to right; RECEIVEs taken out to be put back
        for (const auto item : items)
            if (isPedal (item) && (loopSlots >> item & 1u) != 0)
                owners.push_back (item);
        items.erase (std::remove_if (items.begin(), items.end(), [&] (int item)
                                     { return isReceive (item) && std::find (owners.begin(), owners.end(), ownerOf (item)) == owners.end(); }), items.end());
        for (const auto owner : owners)
            if (find (receiveOf (owner)) < 0)
                items.push_back (receiveOf (owner));

        uint32_t keep = 0;
        for (int i = 0; i < (int) items.size(); ++i)
            if (isPedal (items[(size_t) i]) && isBetween (i))
                keep |= 1u << items[(size_t) i];
        onB &= keep;

        // outer loops first, because the ones inside them have to close before they do
        for (size_t o = 0; o < owners.size(); ++o)
            placeReceive (owners, o);
    }

    /** The row as the audio thread wants it: no allocation. */
    struct Plan
    {
        std::array<int, (size_t) maxItems> items {};
        int count = 0;
        uint32_t onB = 0;

        int find (int item) const noexcept
        {
            for (int i = 0; i < count; ++i)
                if (items[(size_t) i] == item)
                    return i;
            return -1;
        }
    };

    /** Bits 0-39: ten places of 4 bits for the pedals (slot + 1), the Splitter and the Mixer, 0 = nothing more. From bit 40
        one path bit per slot. From bit 48 two loops of 7 bits: how many of the ten places come before its RECEIVE (0 = no
        loop), and whose it is. (RECEIVEs in the same place close from the inside out, which is how tidy() leaves them.) */
    uint64_t pack() const noexcept
    {
        static_assert (pe::kMaxSlots == 8 && maxLoops == 2, "the row has to fit in 64 bits");
        auto packed = (uint64_t) (onB & 0xffu) << 40;
        int places = 0, loops = 0;
        for (const auto item : items)
        {
            if (isReceive (item) && loops < maxLoops)
                packed |= (uint64_t) (places | ownerOf (item) << 4) << (48 + 7 * loops++);
            else if (! isReceive (item) && places < pe::kMaxSlots + 2)
                packed |= (uint64_t) (item + 1) << (4 * places++);
        }
        return packed;
    }

    static Plan unpack (uint64_t packed) noexcept
    {
        Plan plan;
        plan.onB = (uint32_t) (packed >> 40) & 0xffu;
        const auto closing = [&] (int places) // RECEIVEs that belong after this many places
        {
            const auto first = plan.count;
            for (int loop = 0; loop < maxLoops; ++loop)
                if (const auto bits = (int) (packed >> (48 + 7 * loop)) & 0x7f; places > 0 && (bits & 0xf) == places)
                    plan.items[(size_t) plan.count++] = receiveOf (bits >> 4);
            if (plan.count - first == 2 && plan.find (ownerOf (plan.items[(size_t) first])) < plan.find (ownerOf (plan.items[(size_t) first + 1])))
                std::swap (plan.items[(size_t) first], plan.items[(size_t) first + 1]);
        };
        for (int places = 0; places < pe::kMaxSlots + 2; ++places)
        {
            const auto code = (int) (packed >> (4 * places)) & 0xf;
            if (code == 0)
                break;
            plan.items[(size_t) plan.count++] = code - 1;
            closing (places + 1);
        }
        return plan;
    }

    static BoardRow fromPacked (uint64_t packed)
    {
        const auto plan = unpack (packed);
        BoardRow row;
        row.items.assign (plan.items.begin(), plan.items.begin() + plan.count);
        row.onB = plan.onB;
        return row;
    }

private:
    /** Moves a loop's RECEIVE, if it has to, to the nearest place where the loop closes on the same stretch of cable it
        opened on: after its pedal, on the same side of the Splitter and the Mixer, inside any loop the pedal is in. */
    void placeReceive (const std::vector<int>& owners, size_t which)
    {
        const auto owner = owners[which], receive = receiveOf (owner);
        const auto move = [this, receive] (int to) // to: a place in the row as it is now
        {
            const auto from = find (receive);
            items.insert (items.begin() + to, receive);
            items.erase (items.begin() + from + (from >= to ? 1 : 0));
        };

        if (find (receive) < find (owner))
            move (find (owner) + 1);
        if (isSplit())
        {
            const bool opensBetween = isBetween (find (owner)), closesBetween = isBetween (find (receive));
            if (opensBetween && ! closesBetween)
                move (find (mixer));
            else if (! opensBetween && closesBetween)
                move (find (mixer) + 1);
        }
        for (size_t o = 0; o < which; ++o)
        {
            const auto outer = receiveOf (owners[o]);
            // (RECEIVEs next to each other are put in that order even where they're on different paths and it makes no difference)
            if (find (receive) > find (outer) && (isInLoop (find (owner), owners[o]) || find (receive) == find (outer) + 1))
                move (find (outer));
        }
    }
};
