#pragma once

#include <zakayo/core/table.hpp>

#include <filesystem>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace zakayo {

class Database {
  public:
    Database() = default;
    Database(std::string_view name, std::filesystem::path folderPath);

    // Copying captures the logical database state only. The mutex is a runtime
    // synchronization primitive and is never copied. Callers must hold at least
    // a shared lock on the source database while a copy is taken.
    Database(const Database& other);
    Database& operator=(const Database& other);
    Database(Database&& other) noexcept;
    Database& operator=(Database&& other) noexcept;

    [[nodiscard]] const std::string& name() const noexcept;
    [[nodiscard]] const std::filesystem::path& folderPath() const noexcept;
    [[nodiscard]] Table* table(std::string_view tableName);
    [[nodiscard]] const Table* table(std::string_view tableName) const;

    bool createTable(std::string_view tableName);
    void dropTable(std::string_view tableName);

    [[nodiscard]] std::vector<std::string> listTables() const;

    // Loads the latest committed snapshot, falling back to the legacy
    // table-per-file layout when no snapshot exists.
    void load();

    // Atomically persists a complete database snapshot. The caller must hold a
    // lock that excludes concurrent mutation (a unique lock, or the shared lock
    // used by the explicit SAVE command).
    [[nodiscard]] bool save(bool announce = true);

    // Swaps logical state without touching the mutex. Used for rollback.
    void swapState(Database& other) noexcept;

    [[nodiscard]] std::shared_lock<std::shared_mutex> readLock() const;
    [[nodiscard]] std::unique_lock<std::shared_mutex> writeLock();

  private:
    [[nodiscard]] std::string serializeSnapshot() const;
    [[nodiscard]] bool loadSnapshot();
    [[nodiscard]] bool loadLegacy();

    std::string name_;
    std::vector<Table> tables_;
    std::filesystem::path folderPath_;
    mutable std::shared_mutex mutex_;
};

} // namespace zakayo
