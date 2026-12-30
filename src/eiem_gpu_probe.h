#pragma once
#include <atomic>
#include <cstdint>

// One user request per game process. The control panel never owns GPU objects.
namespace EiemGpuProbe {
enum class State : uint8_t { Idle, Queued, Waiting, Passed, Mismatch, Unsupported, Failed, Quarantined };
inline const char* Backend(int api) noexcept {
  return api==21?"Vulkan":api==2?"DX11":"unknown";
}
struct Channel {
  std::atomic<State> state{State::Idle};
  std::atomic<int> backend{0};
  std::atomic<const char*> detail{""};
  bool Request() noexcept {
    State idle=State::Idle;
    return state.compare_exchange_strong(idle,State::Queued);
  }
  bool Pending() const noexcept {
    auto s=state.load(std::memory_order_acquire);
    return s==State::Queued||s==State::Waiting;
  }
};
} // namespace EiemGpuProbe
