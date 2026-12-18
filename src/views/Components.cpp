#include "views/Components.h"

#include <cstddef>
#include <sstream>

#include <qrcodegen.hpp>

#include "common/TimeUtil.h"

namespace scp::views {

std::string esc(const std::string& text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (const char c : text) {
        switch (c) {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            case '"':
                escaped += "&quot;";
                break;
            case '\'':
                escaped += "&#39;";
                break;
            default:
                escaped.push_back(c);
        }
    }
    return escaped;
}

std::string plateBadge(const std::string& plate, bool big) {
    // Show a gap between the letters and the digits, as on a real plate.
    std::size_t firstDigit = 0;
    while (firstDigit < plate.size() && (plate[firstDigit] < '0' || plate[firstDigit] > '9')) {
        ++firstDigit;
    }
    const bool splittable = firstDigit > 0 && firstDigit < plate.size();
    const std::string shown = splittable ? plate.substr(0, firstDigit) + " " + plate.substr(firstDigit) : plate;
    return std::string("<span class=\"plate") + (big ? " big" : "") + "\"><span>" + esc(shown) + "</span></span>";
}

std::string chip(const std::string& label, const std::string& tone) {
    return "<span class=\"chip " + tone + "\">" + esc(label) + "</span>";
}

std::string statusChip(PermitStatus status) {
    switch (status) {
        case PermitStatus::Active:
            return chip(toLabel(status), "ok");
        case PermitStatus::PendingPayment:
        case PermitStatus::PendingValidation:
            return chip(toLabel(status), "warn");
        case PermitStatus::Suspended:
        case PermitStatus::Rejected:
            return chip(toLabel(status), "bad");
        case PermitStatus::Expired:
            return chip(toLabel(status), "muted");
    }
    return chip(toLabel(status), "muted");
}

std::string statusChip(ViolationStatus status) {
    switch (status) {
        case ViolationStatus::Unpaid:
            return chip(toLabel(status), "bad");
        case ViolationStatus::UnderAppeal:
        case ViolationStatus::Detected:
            return chip(toLabel(status), "warn");
        case ViolationStatus::Paid:
            return chip(toLabel(status), "ok");
        case ViolationStatus::Waived:
        case ViolationStatus::Dismissed:
            return chip(toLabel(status), "muted");
    }
    return chip(toLabel(status), "muted");
}

std::string statusChip(PaymentStatus status) {
    switch (status) {
        case PaymentStatus::Completed:
            return chip(toLabel(status), "ok");
        case PaymentStatus::Pending:
            return chip(toLabel(status), "warn");
        case PaymentStatus::Failed:
            return chip(toLabel(status), "bad");
        case PaymentStatus::Refunded:
        case PaymentStatus::PartiallyRefunded:
            return chip(toLabel(status), "info");
    }
    return chip(toLabel(status), "muted");
}

std::string statusChip(VisitorPassStatus status) {
    switch (status) {
        case VisitorPassStatus::Issued:
            return chip(toLabel(status), "info");
        case VisitorPassStatus::Inside:
            return chip(toLabel(status), "ok");
        case VisitorPassStatus::Closed:
        case VisitorPassStatus::Expired:
            return chip(toLabel(status), "muted");
    }
    return chip(toLabel(status), "muted");
}

std::string statusChip(AppealStatus status) {
    switch (status) {
        case AppealStatus::Pending:
            return chip(toLabel(status), "warn");
        case AppealStatus::Accepted:
            return chip(toLabel(status), "ok");
        case AppealStatus::Rejected:
            return chip(toLabel(status), "bad");
    }
    return chip(toLabel(status), "muted");
}

std::string pageHead(const std::string& title, const std::string& lede) {
    std::string html = "<header class=\"page-head\"><h1>" + esc(title) + "</h1>";
    if (!lede.empty()) {
        html += "<p>" + esc(lede) + "</p>";
    }
    return html + "</header>";
}

std::string emptyState(const std::string& message) {
    return "<p class=\"empty\">" + esc(message) + "</p>";
}

std::string hiddenField(const std::string& name, const std::string& value) {
    return "<input type=\"hidden\" name=\"" + esc(name) + "\" value=\"" + esc(value) + "\">";
}

std::string selectOptions(const std::vector<std::pair<std::string, std::string>>& valueAndLabel,
                          const std::string& selected) {
    std::string html;
    for (const auto& option : valueAndLabel) {
        html += "<option value=\"" + esc(option.first) + "\"" + (option.first == selected ? " selected" : "") + ">" +
                esc(option.second) + "</option>";
    }
    return html;
}

std::string dateTime(TimePoint time) {
    return "<span class=\"nowrap\">" + esc(formatDateTime(time)) + "</span>";
}

std::string qrPanel(const std::string& token) {
    using qrcodegen::QrCode;
    const QrCode code = QrCode::encodeText(token.c_str(), QrCode::Ecc::MEDIUM);
    const int border = 2;
    const int size = code.getSize() + border * 2;

    // One SVG path made of a 1x1 square per dark module.
    std::ostringstream path;
    for (int y = 0; y < code.getSize(); ++y) {
        for (int x = 0; x < code.getSize(); ++x) {
            if (code.getModule(x, y)) {
                path << "M" << (x + border) << "," << (y + border) << "h1v1h-1z";
            }
        }
    }
    std::ostringstream html;
    html << "<div class=\"qr\"><svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " << size << " " << size
         << "\" role=\"img\" aria-label=\"QR code\"><rect width=\"100%\" height=\"100%\" fill=\"#fff\"/>"
         << "<path d=\"" << path.str() << "\" fill=\"#161b21\"/></svg>" << "<code>" << esc(token) << "</code>"
         << "<button type=\"button\" class=\"btn secondary small\" style=\"width:100%;margin-top:.4rem\" data-copy=\""
         << esc(token) << "\">Copy code</button></div>";
    return html.str();
}

std::string gatewayPanel(const std::string& formAction,
                         const std::vector<std::pair<std::string, std::string>>& hiddenFields, Money amount) {
    std::string hidden;
    for (const auto& field : hiddenFields) {
        hidden += hiddenField(field.first, field.second);
    }
    return "<div class=\"gateway\"><h3>Payment gateway (simulated)</h3>"
           "<p class=\"small muted\">In the real system this step happens on the payment provider's own page, "
           "where the card is entered. The campus system never sees card details; it only learns whether "
           "the provider approved <strong>" +
           esc(amount.format()) +
           "</strong>.</p>"
           "<form method=\"post\" action=\"" +
           esc(formAction) + "\" class=\"actions-row\">" + hidden +
           "<button class=\"btn go\" name=\"gateway\" value=\"approve\">Provider approves</button>"
           "<button class=\"btn danger\" name=\"gateway\" value=\"decline\">Provider declines</button>"
           "</form></div>";
}

}  // namespace scp::views
