#pragma once
#include <array>
#include <cstdint>

namespace synaps::cells {

constexpr std::size_t MAX_CELLS       = 32;
constexpr std::size_t MAX_CONNECTIONS = 64;

using CellId       = std::uint16_t;
using ConnectionId = std::uint16_t;

constexpr CellId       INVALID_CELL       = 0xFFFFu;
constexpr ConnectionId INVALID_CONNECTION = 0xFFFFu;

enum class CellKind : std::uint8_t {
    Sound = 0,
    Pulse = 1
};

enum class SoundEngineType : std::uint8_t {
    FmDrone = 0,
    WavefoldPad,
    NoiseResonator,
    PercBurst
};

enum class ConnectionMode : std::uint8_t {
    None = 0,
    Trigger,
    FmMod,
    RingMod,
    FilterCutoff,
    PitchOffset
};

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct SoundCellState {
    SoundEngineType engine = SoundEngineType::FmDrone;
    float baseFreqHz       = 110.0f;
    float currentFreqHz    = 110.0f;
    float baseCutoffHz     = 1200.0f;
    float currentCutoffHz  = 1200.0f;
    float resonance        = 0.25f;
    float driveOrFold      = 0.30f;
    float gain             = 0.35f;
    float phasePrimary     = 0.0f;
    float phaseSecondary   = 0.0f;
    float envValue         = 0.40f;
    float rmsLevel         = 0.0f;
};

struct PulseCellState {
    float rateHz       = 2.0f;
    float phase        = 0.0f;
    float reachRadius  = 0.35f;
    float triggerFlash = 0.0f;
};

struct Cell {
    CellId id           = INVALID_CELL;
    CellKind kind       = CellKind::Sound;
    bool active         = false;
    Vec2 pos            {0.0f, 0.0f};
    float radius        = 0.12f;
    float targetRadius  = 0.12f;
    std::uint8_t paletteIndex = 0;
    SoundCellState sound {};
    PulseCellState pulse {};
};

struct Connection {
    ConnectionId id     = INVALID_CONNECTION;
    bool active         = false;
    bool autoByProximity = false;
    CellId source       = INVALID_CELL;
    CellId target       = INVALID_CELL;
    ConnectionMode mode = ConnectionMode::None;
    float amount        = 0.5f;
    float activity      = 0.0f;
};

struct PatchCore {
    std::array<Cell, MAX_CELLS> cells {};
    std::array<Connection, MAX_CONNECTIONS> connections {};
    float masterGain      = 0.70f;
    std::uint64_t sampleCounter = 0;
};

} // namespace synaps::cells
