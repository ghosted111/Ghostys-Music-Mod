#include "youtube/broadcast_clock.hpp"

namespace gmm {

void BroadcastClock::start(std::size_t slots, std::size_t first_slot, double now)
{
    slots_ = slots;
    slot_ = slots ? first_slot % slots : 0;
    slot_started_ = now;
    paused_ = false;
    paused_offset_ = 0.0;
}

BroadcastClock::Position BroadcastClock::at(double now, const DurationFn& duration)
{
    if (slots_ == 0)
        return {};
    if (paused_)
        return {slot_, paused_offset_};
    // Bounded catch-up: after a very long time away, skip whole laps first.
    double lap = 0.0;
    bool lap_known = slots_ <= 4096;
    if (lap_known) {
        for (std::size_t i = 0; i < slots_; ++i) {
            const double d = duration(i);
            lap += d > 0 ? d : kUnknownDuration;
        }
    }
    double offset = now - slot_started_;
    if (offset < 0) {
        slot_started_ = now;
        offset = 0;
    }
    if (lap_known && lap > 0 && offset > lap * 2) {
        const double laps = static_cast<double>(static_cast<long long>(offset / lap)) - 1.0;
        slot_started_ += laps * lap;
        offset = now - slot_started_;
    }
    for (std::size_t guard = 0; guard < slots_ * 3 + 8; ++guard) {
        const double d0 = duration(slot_);
        const double d = d0 > 0 ? d0 : kUnknownDuration;
        if (offset < d)
            break;
        offset -= d;
        slot_started_ += d;
        slot_ = (slot_ + 1) % slots_;
    }
    return {slot_, offset};
}

void BroadcastClock::jump(std::size_t slot, double now, double offset)
{
    if (slots_ == 0)
        return;
    slot_ = slot % slots_;
    if (paused_)
        paused_offset_ = offset;
    else
        slot_started_ = now - offset;
}

void BroadcastClock::next(double now)
{
    jump(slot_ + 1, now);
}

void BroadcastClock::previous(double now, const DurationFn& duration)
{
    if (slots_ == 0)
        return;
    const Position p = at(now, duration);
    if (p.offset > 5.0)
        jump(p.slot, now);
    else
        jump(p.slot == 0 ? slots_ - 1 : p.slot - 1, now);
}

void BroadcastClock::pause(double now)
{
    if (paused_ || slots_ == 0)
        return;
    paused_offset_ = now - slot_started_;
    paused_ = true;
}

void BroadcastClock::resume(double now)
{
    if (!paused_)
        return;
    paused_ = false;
    slot_started_ = now - paused_offset_;
}

} // namespace gmm
