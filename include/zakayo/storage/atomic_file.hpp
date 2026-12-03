#pragma once

#include <filesystem>
#include <string_view>

namespace zakayo {

// Replaces `target` with `contents` using a write-to-temporary, fsync, rename
// sequence. The rename is the commit point: a crash either leaves the previous
// file intact or exposes the fully written replacement, never a partial file.
[[nodiscard]] bool writeFileAtomically(const std::filesystem::path& target,
                                       std::string_view contents);

// Flushes the directory entry so a successful rename survives a power loss on
// POSIX systems. No-op on platforms without directory handles.
void syncDirectory(const std::filesystem::path& directory);

} // namespace zakayo
