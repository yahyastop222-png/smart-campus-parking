#pragma once

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "app/Application.h"

namespace scp {

/// The "full demo": the standard demo data plus two weeks of life on a busy
/// campus, so that every screen has something to show. There are permits in every
/// state, daily gate traffic, tickets, appeals, cash and card payments, refunds,
/// visitors, security alerts and a partly full parking map.
///
/// Every record is created through the services, the same way the screens
/// create it, so the data obeys the business rules. Fines, statuses and
/// notifications are the system's own results, not typed in. To spread the
/// history over two weeks, the seeder moves the clock back, lives the days
/// forward and then returns to the time it started.
class ShowcaseDataSeeder {
public:
    /// Moves the application's clock to the given time.
    using SetClock = std::function<void(TimePoint)>;
    /// How many days of history come before today.
    static constexpr int kHistoryDays = 15;

    ShowcaseDataSeeder(Application& application, SetClock setClock);

    /// Expects an empty database. Seeds the standard demo data first, then the history.
    void seed();

private:
    struct Commuter {
        std::string plate;
        ZoneType zone;
        int firstDay;
        int lastDay;
        int everyNthDay;  // 1 = every day, 2 = every other day
    };

    // --- Time -------------------------------------------------------------------------
    TimePoint dayAt(int day, int hour, int minute) const;
    void goTo(TimePoint time);

    // --- People and things -------------------------------------------------------------
    Id addMember(const std::string& name, const std::string& email, const std::string& phone,
                 MemberCategory category, const std::string& universityId, const std::string& department);
    Id memberId(const std::string& email) const;
    std::unique_ptr<User> staffUser(const std::string& email) const;
    void addCar(const std::string& email, const std::string& plate, const std::string& model,
                const std::string& colour);
    DigitalPermit buyPermit(const std::string& email, ZoneType zone, PermitPlan plan, const std::string& plate);
    Id lotOf(ZoneType zone) const;
    Id gateOf(ZoneType zone) const;
    Id spotByCode(ZoneType zone, const std::string& code) const;
    Id paymentFor(PayableType type, Id payableId) const;

    // --- Events -----------------------------------------------------------------------
    void driveIn(const std::string& plate, ZoneType zone);
    void driveOut(const std::string& plate, ZoneType zone);
    void parkInHeldSpot(const std::string& plate, ZoneType zone);
    Violation ticket(const std::string& plate, ZoneType lotZone, const std::string& ruleCode,
                     const std::string& description);
    VisitorPass requestVisitorPass(const std::string& name, const std::string& phone, const std::string& plate,
                                   TimePoint visitTime, const std::string& hostEmail = "");
    void visitorIn(const VisitorPass& pass);
    void visitorOut(const VisitorPass& pass);

    // --- The story ---------------------------------------------------------------------
    void seedPeople();
    void seedFirstMorning();
    void seedDay(int day);
    void seedToday();
    void commute(int day, bool morning);

    Application& app_;
    SetClock setClock_;
    TimePoint startedAt_{};
    TimePoint historyStart_{};
    std::vector<Commuter> commuters_;
    std::set<std::string> inside_;
    std::map<std::string, Id> visitorPasses_;
};

}  // namespace scp
