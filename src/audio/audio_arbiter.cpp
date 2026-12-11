#include "audio/audio_arbiter.hpp"

#include "core/log.hpp"

#include <algorithm>

namespace gmm {

const char* to_string(SourceKind k) noexcept
{
    switch (k) {
    case SourceKind::NativeRadio: return "native_radio";
    case SourceKind::CustomBroadcast: return "custom_broadcast";
    case SourceKind::OnDemand: return "on_demand";
    }
    return "?";
}

void AudioArbiter::add(IPlaybackSource* src)
{
    std::lock_guard<std::mutex> lk(mu_);
    if (src && std::find(sources_.begin(), sources_.end(), src) == sources_.end())
        sources_.push_back(src);
}

void AudioArbiter::remove(IPlaybackSource* src)
{
    release_focus(src);
    std::lock_guard<std::mutex> lk(mu_);
    sources_.erase(std::remove(sources_.begin(), sources_.end(), src), sources_.end());
}

void AudioArbiter::request_focus(IPlaybackSource* src)
{
    IPlaybackSource* prev = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!src || std::find(sources_.begin(), sources_.end(), src) == sources_.end())
            return;
        prev = focused_.load(std::memory_order_acquire);
        if (prev == src)
            return;
        focused_.store(src, std::memory_order_release);
    }
    if (prev) {
        GMM_LOGI("audio: %.*s suspended for %.*s", static_cast<int>(prev->id().size()), prev->id().data(),
                 static_cast<int>(src->id().size()), src->id().data());
        prev->on_focus_lost();
    } else {
        GMM_LOGI("audio: %.*s now audible", static_cast<int>(src->id().size()), src->id().data());
    }
    src->on_focus_gained();
}

void AudioArbiter::release_focus(IPlaybackSource* src)
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!src || focused_.load(std::memory_order_acquire) != src)
            return;
        focused_.store(nullptr, std::memory_order_release);
    }
    GMM_LOGI("audio: %.*s released", static_cast<int>(src->id().size()), src->id().data());
    src->on_focus_lost();
}

void AudioArbiter::release_all()
{
    IPlaybackSource* f = focused();
    if (f)
        release_focus(f);
}

} // namespace gmm
