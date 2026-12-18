#pragma once

namespace scp {

/// Every business value that Phase 1 and Phase 2 left open lives here, so that
/// no "magic number" is scattered through the services. Prices and fine amounts
/// are data (tariffs and violation rules in the database) and are edited by the
/// Parking Admin at run time (UC-08).
struct AppConfig {
    /// UC-01 4b: maximum vehicles a member may register.
    int maxVehiclesPerAccount = 3;

    /// UC-06 5a: a visitor who leaves within this many minutes pays nothing.
    int visitorGraceMinutes = 15;

    /// A visitor pass can be used for entry up to this many hours after the planned visit time.
    int visitorPassValidityHours = 24;

    /// UC-05 3a: a pass is requested for a visit that is still to come. The visit
    /// time may be this many minutes in the past at most, which covers the time
    /// spent filling in the form; an earlier time is refused.
    int visitorLateRequestMinutes = 15;

    /// A fine becomes overdue this many days after it is issued. An overdue fine
    /// suspends the owner's permits (STD-1 "Violation Flagged").
    int fineDueDays = 14;

    /// UC-04 3a: a ticket can be appealed within this many days of being issued.
    int appealWindowDays = 7;

    /// AD-3 / STD-2: how long a spot stays Reserved before it is released again.
    int spotReservationMinutes = 10;

    /// Phase 1 constraint: access logs not linked to a violation are purged after 30 days.
    int accessLogRetentionDays = 30;

    /// SD-5 "calculatePenalty(violationType, history)": every earlier confirmed
    /// violation adds this percentage to the base fine, up to the cap. 0 disables it.
    int repeatOffenderSurchargePercent = 25;
    int repeatOffenderSurchargeCapPercent = 100;

    /// UC-02 4a: permits sold per zone may not exceed capacity x this percentage.
    int permitAllocationPercent = 200;

    /// NFR1 limits, in milliseconds.
    int gateDecisionLimitMs = 2000;
    int occupancyUpdateLimitMs = 3000;
};

}  // namespace scp
