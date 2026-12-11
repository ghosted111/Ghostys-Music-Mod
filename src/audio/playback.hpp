// Shared playback model for every music source in the mod.
//
// V1 has two kinds: the game's own radio (NativeRadio: the game makes the
// sound, we only track it) and our YouTube station (CustomBroadcast: we make
// the sound, it behaves like a live station). V2 adds OnDemand sources (one
// chosen song at a time, with queue/seek) behind the same interface, so the
// arbiter, mixer and future phone UI do not need to change.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace gmm {

class PcmRing;

enum class SourceKind {
    NativeRadio,       // audio made by the game (native stations)
    CustomBroadcast,   // audio made by the mod, continuous "station" semantics
    OnDemand,          // audio made by the mod, individually chosen songs (V2)
};

struct TrackInfo {
    std::string id;           // stable id inside its source (YouTube video id, game track hash, ...)
    std::string title;
    std::string artist;
    std::string collection;   // playlist / station name
    double duration = 0.0;    // seconds, 0 = unknown
};

struct NowPlaying {
    bool playing = false;
    TrackInfo track;
    double position = 0.0;    // seconds into the track
};

struct SourceCaps {
    bool skip = false;        // next / previous
    bool seek = false;        // V2
    bool queue = false;       // V2
    bool collections = false; // switch playlist / station
};

class IPlaybackSource {
public:
    virtual ~IPlaybackSource() = default;
    virtual std::string_view id() const = 0;
    virtual SourceKind kind() const = 0;
    virtual SourceCaps caps() const = 0;

    // The arbiter grants/withdraws the right to be heard. A source must stop
    // producing audio promptly after focus_lost and keep its own state.
    virtual void on_focus_gained() = 0;
    virtual void on_focus_lost() = 0;

    virtual NowPlaying now_playing() const = 0;

    // Audio the mod renders for this source; nullptr when the game makes the sound.
    virtual PcmRing* pcm() = 0;
    // Linear 0..1, read from the audio thread.
    virtual float gain() const = 0;
};

const char* to_string(SourceKind k) noexcept;

} // namespace gmm
