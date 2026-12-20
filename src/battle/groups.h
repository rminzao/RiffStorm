#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <compare>
#include <functional>
#include <queue>
#include <stdexcept>
#include <vector>

namespace battle {
// A single Session award or penalty. Use its sorted chart's absolute note
// index. A group penalty can name any member, even a finger already awarded.
// For an unassociated wrong button, use note == -1.
using GroupEvent = rhythm::HitEvent;

struct GroupResult {
    Side side;
    int stamp;
    int at;
    rhythm::Judgement result;
    bool accepted; // The group was relevant to the active Duel phase.

    bool standalone() const { return stamp < 0; }
    bool operator==(const GroupResult &) const = default;
};

// Construct after both Sessions have reset. Submit both musicians' events
// before advancing this single audio clock, including in a frame that skips a
// phase boundary. Split the frame at any explicit power / pause command.
class Groups {
    using J = rhythm::Judgement;

  public:
    Groups(Duel &battle, const rhythm::Chart &player, const rhythm::Chart &rival)
        : duel(battle), tracks{index(player), index(rival)} {}

    // True means buffered, not an extra reward. Repeated awards for the same
    // finger and later notices about an already resolved group are ignored.
    bool record(Side side, GroupEvent event) {
        if (!running() || (side != Side::Player && side != Side::Rival) || event.at < duel.time() ||
            event.at >= duel.end() || event.result <= J::Idle || event.result > J::Passed)
            return false;
        if (event.note == -1) {
            if (event.result != J::Wrong)
                return false;
            queued.push({event.at, Kind::Stray, side, -1, J::Wrong});
            return true;
        }
        const auto &track = tracks[int(side)];
        if (event.note < 0 || event.note >= int(track.noteGroup.size()))
            return false;
        const auto &group = track.groups[track.noteGroup[event.note]];
        if (event.stamp != group.stamp || event.stamp >= duel.end() || group.sent)
            return false;
        queued.push({event.at, Kind::Finger, side, event.note, event.result});
        return true;
    }

    // The Session observer is optional. Empty the producer buffer after each
    // batch and report how many records were accepted for the pending queue.
    int consume(Side side, std::vector<GroupEvent> &events) {
        int buffered = 0;
        for (const auto &e : events)
            buffered += record(side, e);
        events.clear();
        return buffered;
    }

    bool advance(int audioMs) {
        batch.clear();
        if (audioMs < duel.time() || !running())
            return false;
        while (!queued.empty() && queued.top().at <= audioMs && queued.top().at < duel.end()) {
            const Item item = queued.top();
            queued.pop();
            if (item.kind == Kind::Finger) {
                collect(item);
                continue;
            }
            if (item.kind == Kind::Stray) {
                batch.push_back({item.side, -1, item.at, J::Wrong, false});
                continue;
            }
            auto &group = tracks[int(item.side)].groups[item.index];
            if (group.sent)
                continue;
            group.sent = true;
            // A delayed frame must resolve a 29,560 ms defence before sealing
            // at 30,000 ms. Duel::judge itself advances to stamp on early taps.
            const bool accepted = duel.advance(item.at) && duel.judge(item.side, group.stamp, group.result);
            batch.push_back({item.side, group.stamp, item.at, group.result, accepted});
        }
        return duel.advance(audioMs);
    }

    // Ordered decisions for the last advance only. Standalone errors are
    // available to the host but never dispatched as musical attacks.
    const std::vector<GroupResult> &resolved() const { return batch; }

  private:
    // All fingers at a timestamp are considered before settling either side.
    // In particular a simultaneous stray associated with a chord wins over
    // that chord's provisional success, regardless of lane or arrival order.
    enum class Kind { Finger, Settle, Stray };
    struct Item {
        int at;
        Kind kind;
        Side side;
        int index;
        J result;
        auto operator<=>(const Item &) const = default;
    };
    struct Group {
        int stamp, tail, first;
        unsigned all = 0, seen = 0;
        J result = J::Idle;
        bool sent = false;
    };
    struct Track {
        std::vector<Group> groups;
        std::vector<int> noteGroup;
    };

    Duel &duel;
    std::array<Track, 2> tracks;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queued;
    std::vector<GroupResult> batch;

    bool running() const {
        const auto view = duel.view(Side::Player);
        return !view.paused && view.phase != Phase::Finished && view.phase != Phase::Failed;
    }

    static Track index(const rhythm::Chart &notes) {
        Track track;
        track.noteGroup.reserve(notes.size());
        for (int i = 0; i < int(notes.size()); ++i) {
            const auto &note = notes[i];
            if (note.t < 0 || note.t > 900000 || note.d < 0 || note.d > 900000 || note.l < 0 ||
                note.l >= rhythm::laneCount ||
                (i && (note.t < notes[i - 1].t || (note.t == notes[i - 1].t && note.l <= notes[i - 1].l))))
                throw std::invalid_argument("Expected sorted Session notes with distinct chord lanes");
            if (track.groups.empty() || track.groups.back().stamp != note.t)
                track.groups.push_back({note.t, note.t, i});
            auto &group = track.groups.back();
            group.tail = std::max(group.tail, note.t + note.d);
            group.all |= 1u << (i - group.first);
            track.noteGroup.push_back(int(track.groups.size()) - 1);
        }
        return track;
    }

    static bool failure(J result) {
        return result == J::Wrong || result == J::Passed || result == J::Dropped;
    }

    void collect(const Item &item) {
        auto &track = tracks[int(item.side)];
        const int id = track.noteGroup[item.index];
        auto &group = track.groups[id];
        if (group.sent || failure(group.result))
            return;
        if (failure(item.result)) {
            group.result = item.result;
            queued.push({std::max(group.stamp, item.at), Kind::Settle, item.side, id, J::Idle});
            return;
        }
        const unsigned finger = 1u << (item.index - group.first);
        if (group.seen & finger)
            return;
        group.seen |= finger;
        // Weakest award wins: Perfect < Good < Assisted. A missed finger
        // stays pending until the judge emits its original deadline + 1.
        group.result = std::max(group.result, item.result);
        if (group.seen == group.all)
            queued.push({std::max(group.tail, item.at), Kind::Settle, item.side, id, J::Idle});
    }
};
} // namespace battle
