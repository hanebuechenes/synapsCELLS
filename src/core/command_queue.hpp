#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "patch_core.hpp"

namespace synaps::cells {

enum class CommandType : std::uint16_t {
    None = 0,
    SpawnSoundCell,
    SpawnPulseCell,
    MoveCell,
    SetCellRadius,
    ConnectCells,
    DisconnectCells,
    RemoveCell,
    CycleSoundEngine
};

struct Command {
    CommandType type = CommandType::None;
    CellId idA       = INVALID_CELL;
    CellId idB       = INVALID_CELL;
    std::uint8_t u8A = 0;
    float fA         = 0.0f;
    Vec2 vec         {0.0f, 0.0f};
};

static_assert(std::is_trivially_copyable_v<Command>, "Command must be trivially copyable");

template <std::size_t Capacity = 256>
class SpscCommandQueue {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
public:
    bool push(const Command& cmd) noexcept {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t next = (head + 1) & mask_;
        if (next == tail_.load(std::memory_order_acquire)) {
            return false;
        }
        buffer_[head] = cmd;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(Command& outCmd) noexcept {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return false;
        }
        outCmd = buffer_[tail];
        tail_.store((tail + 1) & mask_, std::memory_order_release);
        return true;
    }

private:
    static constexpr std::size_t mask_ = Capacity - 1;
    alignas(64) std::array<Command, Capacity> buffer_ {};
    alignas(64) std::atomic<std::size_t> head_ {0};
    alignas(64) std::atomic<std::size_t> tail_ {0};
};

} // namespace synaps::cells
