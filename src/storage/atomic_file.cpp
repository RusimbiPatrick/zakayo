#include <zakayo/storage/atomic_file.hpp>

#include <atomic>
#include <cstdio>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace zakayo {

namespace {

std::atomic<unsigned long long> temporaryFileCounter{0};

[[nodiscard]] std::filesystem::path temporaryPathFor(const std::filesystem::path& target) {
    const unsigned long long suffix = temporaryFileCounter.fetch_add(1);
#ifdef _WIN32
    const unsigned long processId = GetCurrentProcessId();
#else
    const unsigned long processId = static_cast<unsigned long>(::getpid());
#endif

    std::filesystem::path temporary = target;
    temporary += ".tmp." + std::to_string(processId) + "." + std::to_string(suffix);
    return temporary;
}

[[nodiscard]] bool syncFile(std::FILE* file) noexcept {
    if (std::fflush(file) != 0)
        return false;

#ifdef _WIN32
    return ::_commit(::_fileno(file)) == 0;
#else
    return ::fsync(::fileno(file)) == 0;
#endif
}

[[nodiscard]] bool replaceFile(const std::filesystem::path& temporary,
                               const std::filesystem::path& target) noexcept {
#ifdef _WIN32
    return ::MoveFileExW(temporary.wstring().c_str(), target.wstring().c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code error;
    std::filesystem::rename(temporary, target, error);
    return !error;
#endif
}

} // namespace

bool writeFileAtomically(const std::filesystem::path& target, std::string_view contents) {
    std::error_code error;
    const std::filesystem::path directory = target.parent_path();

    if (!directory.empty()) {
        std::filesystem::create_directories(directory, error);
        if (error)
            return false;
    }

    const std::filesystem::path temporary = temporaryPathFor(target);
    std::FILE* file = std::fopen(temporary.string().c_str(), "wb");

    if (file == nullptr)
        return false;

    bool succeeded = std::fwrite(contents.data(), 1, contents.size(), file) == contents.size();
    succeeded = syncFile(file) && succeeded;

    if (std::fclose(file) != 0)
        succeeded = false;

    if (!succeeded) {
        std::filesystem::remove(temporary, error);
        return false;
    }

    if (!replaceFile(temporary, target)) {
        std::filesystem::remove(temporary, error);
        return false;
    }

    if (!directory.empty())
        syncDirectory(directory);

    return true;
}

void syncDirectory(const std::filesystem::path& directory) {
#ifndef _WIN32
    const int descriptor = ::open(directory.string().c_str(), O_RDONLY | O_DIRECTORY);

    if (descriptor < 0)
        return;

    (void)::fsync(descriptor);
    (void)::close(descriptor);
#else
    (void)directory;
#endif
}

} // namespace zakayo
