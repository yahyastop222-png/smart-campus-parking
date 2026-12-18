#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace scp {

/// A physical gate at the entrance of one parking lot.
///
/// This is the class Phase 2 called `GateController`. It was renamed to `Gate`
/// because it models the hardware unit, not an MVC controller; the MVC class
/// that handles gate requests is GateAccessController.
///
/// Phase 2 also gave it scanLicensePlate(), detectCarFeatures(), scanQRCode()
/// and openBarrier(). Those are four different devices, so they became separate
/// small interfaces (PlateRecognizer, Barrier) in the service layer (Interface
/// Segregation). What stays here is the gate's own state: whether it can reach
/// the campus server and its offline allow-list (NFR3).
class Gate {
public:
    Gate(Id id, std::string name, Id lotId, bool online, std::vector<std::string> offlineAllowList);

    Id id() const { return id_; }
    const std::string& name() const { return name_; }
    Id lotId() const { return lotId_; }
    /// False simulates "campus server unreachable" (UC-03 3d).
    bool isOnline() const { return online_; }
    const std::vector<std::string>& offlineAllowList() const { return offlineAllowList_; }

    void assignId(Id id) { id_ = id; }
    void setOnline(bool online) { online_ = online; }

    /// Class diagram: syncOfflineWhitelist(plates). Replaces the cached list.
    void syncOfflineAllowList(const std::vector<std::string>& plates);
    /// True if the plate is on the locally cached list of authorised vehicles.
    bool isOnAllowList(const std::string& plate) const;

private:
    Id id_;
    std::string name_;
    Id lotId_;
    bool online_;
    std::vector<std::string> offlineAllowList_;
};

}  // namespace scp
