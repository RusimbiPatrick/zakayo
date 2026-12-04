#include <zakayo/output/console.hpp>
#include <zakayo/database/database_manager.hpp>

#include <zakayo/diagnostics/error.hpp>
#include <zakayo/storage/atomic_file.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace zakayo {

namespace {

const std::filesystem::path kDatabaseRoot = "databases";
const std::filesystem::path kRegistryPath = kDatabaseRoot / "databases.meta";

[[nodiscard]] RuntimeException transactionRestricted(std::string_view operation, int line,
                                                     int column) {
    return RuntimeException(RuntimeError::TransactionRestricted, line, column, operation, "");
}

} // namespace

DatabaseManager::DatabaseManager() {
    if (!std::filesystem::exists(kRegistryPath))
        return;

    std::ifstream input(kRegistryPath);
    if (!input)
        return;

    std::string databaseName;
    while (std::getline(input, databaseName)) {
        if (!databaseName.empty()) {
            databaseNames_.push_back(std::move(databaseName));
        }
    }
}

DatabaseManager::StatementGuard::StatementGuard(StatementGuard&& other) noexcept
    : manager_(other.manager_), database_(std::move(other.database_)),
      managerLock_(std::move(other.managerLock_)), readLock_(std::move(other.readLock_)),
      writeLock_(std::move(other.writeLock_)), snapshot_(std::move(other.snapshot_)),
      transactional_(other.transactional_), write_(other.write_), active_(other.active_),
      line_(other.line_), column_(other.column_) {
    other.manager_ = nullptr;
    other.active_ = false;
}

DatabaseManager::StatementGuard::~StatementGuard() {
    if (active_)
        rollback();
}

void DatabaseManager::StatementGuard::commit() {
    if (!active_)
        return;

    if (write_ && !transactional_) {
        if (!database_->save(false)) {
            const std::string databaseName = database_->name();
            rollback();
            throw RuntimeException(RuntimeError::PersistenceFailure, line_, column_, "AUTOCOMMIT",
                                   databaseName);
        }
    }

    snapshot_.reset();
    active_ = false;
    database_.reset();

    if (writeLock_.owns_lock())
        writeLock_.unlock();

    if (readLock_.owns_lock())
        readLock_.unlock();

    if (managerLock_.owns_lock())
        managerLock_.unlock();
}

void DatabaseManager::StatementGuard::rollback() noexcept {
    if (!active_)
        return;

    if (snapshot_) {
        database_->swapState(*snapshot_);
        snapshot_.reset();
    }

    active_ = false;
    database_.reset();

    if (writeLock_.owns_lock())
        writeLock_.unlock();

    if (readLock_.owns_lock())
        readLock_.unlock();

    if (managerLock_.owns_lock())
        managerLock_.unlock();
}

Database* DatabaseManager::StatementGuard::database() const noexcept {
    return database_.get();
}

DatabaseManager::StatementGuard DatabaseManager::beginStatement(StatementMode mode, int line,
                                                                int column) {
    StatementGuard guard;
    guard.manager_ = this;
    guard.line_ = line;
    guard.column_ = column;

    if (mode == StatementMode::Control)
        return guard;

    std::shared_lock<std::shared_mutex> managerLock(mutex_);
    const std::thread::id currentThread = std::this_thread::get_id();

    // Only the transaction owner may touch the database while a transaction
    // holds its exclusive lock. Other threads wait until it commits or rolls
    // back, then contend for a normal shared/exclusive lock.
    while (transactionActive_ && transactionOwner_ != currentThread) {
        managerLock.unlock();

        std::unique_lock<std::shared_mutex> waitLock(mutex_);
        transactionFinished_.wait(waitLock, [this] { return !transactionActive_; });
        waitLock.unlock();

        managerLock.lock();
    }

    guard.managerLock_ = std::move(managerLock);
    guard.database_ = activeDatabase_;

    if (!guard.database_)
        return guard;

    if (transactionActive_) {
        guard.transactional_ = true;

        if (mode == StatementMode::Write) {
            guard.write_ = true;
            guard.snapshot_.emplace(*guard.database_);
            guard.active_ = true;
        }

        return guard;
    }

    if (mode == StatementMode::Read) {
        guard.readLock_ = std::shared_lock<std::shared_mutex>(guard.database_->readLock());
    }
    else {
        guard.write_ = true;
        guard.writeLock_ = std::unique_lock<std::shared_mutex>(guard.database_->writeLock());
        guard.snapshot_.emplace(*guard.database_);
    }

    guard.active_ = true;
    return guard;
}

void DatabaseManager::beginTransaction(int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (!activeDatabase_)
        throw RuntimeException(RuntimeError::NoDatabaseSelected, line, column, "BEGIN", "");

    if (transactionActive_)
        throw RuntimeException(RuntimeError::TransactionAlreadyActive, line, column, "BEGIN", "");

    std::shared_ptr<Database> database = activeDatabase_;
    std::unique_lock<std::shared_mutex> databaseLock = database->writeLock();
    Database snapshot(*database);

    transactionDatabase_ = std::move(database);
    transactionSnapshot_.emplace(std::move(snapshot));
    transactionLock_.emplace(std::move(databaseLock));
    transactionOwner_ = std::this_thread::get_id();
    transactionActive_ = true;

    zakayo::out() << "Transaction started.\n";
}

void DatabaseManager::commitTransaction(int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (!transactionActive_)
        throw RuntimeException(RuntimeError::NoActiveTransaction, line, column, "COMMIT", "");

    if (transactionOwner_ != std::this_thread::get_id())
        throw transactionRestricted("COMMIT", line, column);

    if (!transactionDatabase_->save(false)) {
        const std::string databaseName = transactionDatabase_->name();
        transactionDatabase_->swapState(*transactionSnapshot_);
        transactionActive_ = false;
        transactionOwner_ = std::thread::id{};
        transactionSnapshot_.reset();
        transactionDatabase_.reset();
        transactionLock_->unlock();
        transactionLock_.reset();
        transactionFinished_.notify_all();

        throw RuntimeException(RuntimeError::PersistenceFailure, line, column, "COMMIT", databaseName);
    }

    transactionActive_ = false;
    transactionOwner_ = std::thread::id{};
    transactionSnapshot_.reset();
    transactionDatabase_.reset();
    transactionLock_->unlock();
    transactionLock_.reset();
    transactionFinished_.notify_all();

    zakayo::out() << "Transaction committed.\n";
}

void DatabaseManager::rollbackTransaction(int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (!transactionActive_)
        throw RuntimeException(RuntimeError::NoActiveTransaction, line, column, "ROLLBACK", "");

    if (transactionOwner_ != std::this_thread::get_id())
        throw transactionRestricted("ROLLBACK", line, column);

    transactionDatabase_->swapState(*transactionSnapshot_);
    transactionActive_ = false;
    transactionOwner_ = std::thread::id{};
    transactionSnapshot_.reset();
    transactionDatabase_.reset();
    transactionLock_->unlock();
    transactionLock_.reset();
    transactionFinished_.notify_all();

    zakayo::out() << "Transaction rolled back.\n";
}

bool DatabaseManager::transactionActive() const {
    std::shared_lock<std::shared_mutex> managerLock(mutex_);
    return transactionActive_;
}

void DatabaseManager::saveRegistry(int line, int column) {
    std::string registry;
    for (const std::string& databaseName : databaseNames_) {
        registry.append(databaseName);
        registry.push_back('\n');
    }

    if (!writeFileAtomically(kRegistryPath, registry)) {
        throw RuntimeException(RuntimeError::PersistenceFailure, line, column, "REGISTRY",
                               kRegistryPath.string());
    }
}

void DatabaseManager::createDatabase(std::string_view name, int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (transactionActive_)
        throw transactionRestricted("CREATE DATABASE", line, column);

    const auto path = kDatabaseRoot / std::string(name);

    if (std::filesystem::exists(path)) {
        zakayo::err() << "Database already exists.\n";
        return;
    }

    std::filesystem::create_directories(path);
    databaseNames_.emplace_back(name);
    saveRegistry(line, column);

    zakayo::out() << "Database created: " << name << "\n";
}

void DatabaseManager::dropDatabase(std::string_view name, int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (transactionActive_)
        throw transactionRestricted("DROP DATABASE", line, column);

    const auto path = kDatabaseRoot / std::string(name);

    if (!std::filesystem::exists(path)) {
        zakayo::err() << "Database not found.\n";
        return;
    }

    const bool wasActive =
        activeDatabase_ && std::string_view(activeDatabase_->name()) == name;

    std::erase(databaseNames_, std::string(name));
    saveRegistry(line, column);

    if (wasActive)
        activeDatabase_.reset();

    std::filesystem::remove_all(path);

    zakayo::out() << "Database dropped: " << name << "\n";
}

void DatabaseManager::useDatabase(std::string_view name, int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (transactionActive_)
        throw transactionRestricted("USE", line, column);

    const auto path = kDatabaseRoot / std::string(name);

    if (!std::filesystem::exists(path)) {
        zakayo::err() << "Database does not exist.\n";
        return;
    }

    std::shared_ptr<Database> database = std::make_shared<Database>(name, path);
    database->load();

    activeDatabase_ = std::move(database);

    zakayo::out() << "Using database: " << name << "\n";
}

void DatabaseManager::saveActiveDatabase(int line, int column) {
    std::shared_lock<std::shared_mutex> managerLock(mutex_);

    if (!activeDatabase_)
        throw RuntimeException(RuntimeError::NoDatabaseSelected, line, column, "SAVE", "");

    if (transactionActive_)
        throw transactionRestricted("SAVE", line, column);

    const std::shared_ptr<Database> database = activeDatabase_;
    std::unique_lock<std::shared_mutex> databaseLock = database->writeLock();

    if (!database->save(true))
        throw RuntimeException(RuntimeError::PersistenceFailure, line, column, "SAVE", database->name());
}

void DatabaseManager::loadActiveDatabase(int line, int column) {
    std::unique_lock<std::shared_mutex> managerLock(mutex_);

    if (!activeDatabase_)
        throw RuntimeException(RuntimeError::NoDatabaseSelected, line, column, "LOAD", "");

    if (transactionActive_)
        throw transactionRestricted("LOAD", line, column);

    std::unique_lock<std::shared_mutex> databaseLock = activeDatabase_->writeLock();
    activeDatabase_->load();
}

Database* DatabaseManager::currentDatabase() {
    std::shared_lock<std::shared_mutex> managerLock(mutex_);

    if (!activeDatabase_) {
        zakayo::err() << "No database selected.\n";
        return nullptr;
    }

    return activeDatabase_.get();
}

std::vector<std::string> DatabaseManager::databaseNames() const {
    std::shared_lock<std::shared_mutex> managerLock(mutex_);
    return databaseNames_;
}

} // namespace zakayo
