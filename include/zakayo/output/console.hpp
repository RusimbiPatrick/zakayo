#pragma once

#include <iostream>
#include <mutex>
#include <utility>

namespace zakayo {

namespace detail {

[[nodiscard]] inline std::mutex& consoleMutex() noexcept {
    static std::mutex mutex;
    return mutex;
}

} // namespace detail

// Holds the console lock for the lifetime of a complete output expression, so
// concurrent statements cannot interleave their lines. Each LockedStream must
// be a temporary: `out() << "a" << "b";` locks once for the whole statement.
class LockedStream {
  public:
    explicit LockedStream(std::ostream& stream)
        : lock_(detail::consoleMutex()), stream_(stream) {}

    LockedStream(const LockedStream&) = delete;
    LockedStream& operator=(const LockedStream&) = delete;
    LockedStream(LockedStream&&) noexcept = default;
    LockedStream& operator=(LockedStream&&) = delete;

    template <typename T>
    LockedStream& operator<<(T&& value) {
        stream_ << std::forward<T>(value);
        return *this;
    }

  private:
    std::unique_lock<std::mutex> lock_;
    std::ostream& stream_;
};

[[nodiscard]] inline LockedStream out() { return LockedStream(std::cout); }
[[nodiscard]] inline LockedStream err() { return LockedStream(std::cerr); }

} // namespace zakayo
