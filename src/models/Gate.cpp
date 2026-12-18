#include "models/Gate.h"

#include <algorithm>
#include <utility>

#include "common/StringUtil.h"

namespace scp {

Gate::Gate(Id id, std::string name, Id lotId, bool online, std::vector<std::string> offlineAllowList)
    : id_(id), name_(std::move(name)), lotId_(lotId), online_(online), offlineAllowList_(std::move(offlineAllowList)) {}

void Gate::syncOfflineAllowList(const std::vector<std::string>& plates) {
    offlineAllowList_.clear();
    for (const std::string& plate : plates) {
        const std::string normalized = normalizePlate(plate);
        if (!normalized.empty() && !isOnAllowList(normalized)) {
            offlineAllowList_.push_back(normalized);
        }
    }
    std::sort(offlineAllowList_.begin(), offlineAllowList_.end());
}

bool Gate::isOnAllowList(const std::string& plate) const {
    const std::string normalized = normalizePlate(plate);
    return std::find(offlineAllowList_.begin(), offlineAllowList_.end(), normalized) != offlineAllowList_.end();
}

}  // namespace scp
