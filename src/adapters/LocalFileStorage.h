#pragma once

#include <optional>
#include <string>

#include "services/Ports.h"

namespace scp {

/// Stores uploads as files in one folder on the campus server's own disk
/// (Phase 1 constraint: all data stays on campus servers).
class LocalFileStorage : public FileStorage {
public:
    explicit LocalFileStorage(std::string directory);

    std::string save(const std::string& originalName, const std::string& bytes) override;
    std::optional<std::string> load(const std::string& storedName) const override;

    /// MIME type for a stored file, from its extension.
    static std::string contentTypeOf(const std::string& storedName);

private:
    std::string directory_;
};

}  // namespace scp
