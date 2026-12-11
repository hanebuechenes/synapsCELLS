#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <type_traits>
#include "patch_core.hpp"

namespace synaps::cells {

struct CellVisualState {
    CellId id           = INVALID_CELL;
    CellKind kind       = CellKind::Sound;
    bool active         = false;
    std::uint8_t paletteIndex = 0;
    Vec2 pos            {0.0f, 0.0f};
    float radius        = 0.12f;
    float envValue      = 0.0f;
    float rmsLevel      = 0.0f;
    float pulsePhase    = 0.0f;
    float triggerFlash  = 0.0f;
};

struct ConnectionVisualState {
    ConnectionId id     = INVALID_CONNECTION;
    bool active         = false;
    CellId source       = INVALID_CELL;
    CellId target       = INVALID_CELL;
    ConnectionMode mode = ConnectionMode::None;
    float activity      = 0.0f;
};

struct RenderSnapshot {
    std::uint64_t generation = 0;
    float masterRms = 0.0f;
    std::array<CellVisualState, MAX_CELLS> cells {};
    std::array<ConnectionVisualState, MAX_CONNECTIONS> connections {};
};

static_assert(std::is_trivially_copyable_v<RenderSnapshot>, "RenderSnapshot must be trivially copyable");

class LockFreeSnapshotBuffer {
public:
    void publish(const PatchCore& core, float masterRms) noexcept {
        const int cur = publishedIndex_.load(std::memory_order_acquire);
        const int nxt = (cur == 0) ? 1 : 0;
        RenderSnapshot& dst = slots_[nxt];

        dst.generation = ++genCounter_;
        dst.masterRms  = masterRms;

        for (std::size_t i = 0; i < MAX_CELLS; ++i) {
            const Cell& src = core.cells[i];
            CellVisualState& v = dst.cells[i];
            v.id = src.id;
            v.kind = src.kind;
            v.active = src.active;
            v.paletteIndex = src.paletteIndex;
            v.pos = src.pos;
            v.radius = src.radius;

            if (src.kind == CellKind::Sound) {
                v.envValue = src.sound.envValue;
                v.rmsLevel = src.sound.rmsLevel;
                v.pulsePhase = 0.0f;
                v.triggerFlash = src.sound.envValue;
            } else {
                v.envValue = src.pulse.triggerFlash;
                v.rmsLevel = src.pulse.triggerFlash;
                v.pulsePhase = src.pulse.phase;
                v.triggerFlash = src.pulse.triggerFlash;
            }
        }

        for (std::size_t i = 0; i < MAX_CONNECTIONS; ++i) {
            const Connection& src = core.connections[i];
            ConnectionVisualState& cv = dst.connections[i];
            cv.id = src.id;
            cv.active = src.active;
            cv.source = src.source;
            cv.target = src.target;
            cv.mode = src.mode;
            cv.activity = src.activity;
        }

        publishedIndex_.store(nxt, std::memory_order_release);
    }

    bool readLatest(RenderSnapshot& out, std::uint64_t& lastSeenGen) const noexcept {
        const int idx = publishedIndex_.load(std::memory_order_acquire);
        const RenderSnapshot& src = slots_[idx];
        if (src.generation == 0 || src.generation == lastSeenGen) {
            return false;
        }
        out = src;
        lastSeenGen = src.generation;
        return true;
    }

private:
    alignas(64) std::array<RenderSnapshot, 2> slots_ {};
    alignas(64) std::atomic<int> publishedIndex_ {0};
    std::uint64_t genCounter_ = 0;
};

} // namespace synaps::cells
