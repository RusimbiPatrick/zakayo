#pragma once

#include <zakayo/database/database.hpp>

#include <condition_variable>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace zakayo {

class DatabaseManager {
  public:
    // Read statements share the database lock. Write statements take it
    // exclusively and are committed atomically when the statement succeeds.
    // Control statements perform their own manager-level synchronization.
    enum class StatementMode {
        Read,
        Write,
        Control,
    };

    // RAII guard for one parsed statement. It keeps the active database alive,
    // holds the appropriate lock, snapshots pre-statement state for rollback,
    // and performs the implicit save for autocommit writes.
    class StatementGuard {
      public:
        StatementGuard() = default;
        StatementGuard(const StatementGuard&) = delete;
        StatementGuard& operator=(const StatementGuard&) = delete;
        StatementGuard(StatementGuard&& other) noexcept;
        StatementGuard& operator=(StatementGuard&& other) = delete;
        ~StatementGuard();

        void commit();
        void rollback() noexcept;

        [[nodiscard]] Database* database() const noexcept;

      private:
        friend class DatabaseManager;

        DatabaseManager* manager_{nullptr};
        std::shared_ptr<Database> database_;
        std::shared_lock<std::shared_mutex> managerLock_;
        std::shared_lock<std::shared_mutex> readLock_;
        std::unique_lock<std::shared_mutex> writeLock_;
        std::optional<Database> snapshot_;
        bool transactional_{false};
        bool write_{false};
        bool active_{false};
        int line_{0};
        int column_{0};
    };

    DatabaseManager();

    // Executes one statement under the concurrency rules described by
    // StatementMode. The returned guard must be committed or rolled back.
    [[nodiscard]] StatementGuard beginStatement(StatementMode mode, int line = 0,
                                                 int column = 0);

    void beginTransaction(int line = 0, int column = 0);
    void commitTransaction(int line = 0, int column = 0);
    void rollbackTransaction(int line = 0, int column = 0);
    [[nodiscard]] bool transactionActive() const;

    void createDatabase(std::string_view name, int line = 0, int column = 0);
    void dropDatabase(std::string_view name, int line = 0, int column = 0);
    void useDatabase(std::string_view name, int line = 0, int column = 0);

    void saveActiveDatabase(int line = 0, int column = 0);
    void loadActiveDatabase(int line = 0, int column = 0);

    [[nodiscard]] Database* currentDatabase();
    [[nodiscard]] std::vector<std::string> databaseNames() const;

  private:
    void saveRegistry(int line = 0, int column = 0);

    mutable std::shared_mutex mutex_;
    std::condition_variable_any transactionFinished_;
    std::shared_ptr<Database> activeDatabase_;
    std::vector<std::string> databaseNames_;

    bool transactionActive_{false};
    std::thread::id transactionOwner_;
    std::shared_ptr<Database> transactionDatabase_;
    std::optional<Database> transactionSnapshot_;
    std::optional<std::unique_lock<std::shared_mutex>> transactionLock_;
};

} // namespace zakayo
