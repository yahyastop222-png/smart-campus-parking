#pragma once

#include <string>
#include <utility>
#include <vector>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp::views {

// Small building blocks shared by every page. Views only turn data into HTML;
// they never decide anything and never call a service.

/// Escapes text for safe inclusion in HTML. Every value that came from a user
/// or the database passes through this, which prevents script injection (XSS).
std::string esc(const std::string& text);

/// A number plate drawn like a plate: "ABC 1234".
std::string plateBadge(const std::string& plate, bool big = false);

/// A small coloured status label. `tone` is one of: ok, warn, bad, info, muted.
std::string chip(const std::string& label, const std::string& tone);
std::string statusChip(PermitStatus status);
std::string statusChip(ViolationStatus status);
std::string statusChip(PaymentStatus status);
std::string statusChip(VisitorPassStatus status);
std::string statusChip(AppealStatus status);

std::string pageHead(const std::string& title, const std::string& lede = "");
std::string emptyState(const std::string& message);
std::string hiddenField(const std::string& name, const std::string& value);
/// <option> elements; the one whose value equals `selected` is preselected.
std::string selectOptions(const std::vector<std::pair<std::string, std::string>>& valueAndLabel,
                          const std::string& selected = "");
std::string dateTime(TimePoint time);

/// A real, scannable QR code for `token` as inline SVG, with the token text and a copy button.
std::string qrPanel(const std::string& token);

/// The stand-in for the external payment provider's page: two buttons that
/// answer "approved" or "declined". No card field exists anywhere (NFR4).
std::string gatewayPanel(const std::string& formAction,
                         const std::vector<std::pair<std::string, std::string>>& hiddenFields, Money amount);

}  // namespace scp::views
