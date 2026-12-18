// Smart Campus Parking - the small amount of browser-side behaviour.
// All rules live on the server; this file only refreshes live areas and
// saves a few clicks.

(function () {
  "use strict";

  // ---------- Parking map motion ----------
  // Only bays whose state changed since the last look are animated: a car drives
  // into a bay that became occupied and out of one that was vacated, and the
  // "N free" figure of that lot pops. The last state seen is kept per page in
  // sessionStorage, so the page reload after a simulated camera event animates
  // too. Purely visual: the server stays the only source of truth.
  var DEPART_ANIMATION_MS = 900;
  var INTRO_STAGGER_MS = 35;
  var INTRO_MAX_DELAY_MS = 700;
  var reduceMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  var snapshotKey = "scp-map:" + window.location.pathname;

  function lotName(element) {
    var lot = element.closest(".lot");
    var heading = lot ? lot.querySelector("h3") : null;
    return heading ? heading.textContent : "";
  }

  // The bay's title is "<spot code>, <status>"; the code is unique within its lot.
  function bayKey(bay) {
    return lotName(bay) + "|" + (bay.getAttribute("title") || "").split(",")[0];
  }

  function bayState(bay) {
    var states = ["occupied", "reserved", "out"];
    for (var i = 0; i < states.length; i++) {
      if (bay.classList.contains(states[i])) { return states[i]; }
    }
    return "free";
  }

  function readMap() {
    var map = { bays: {}, free: {} };
    document.querySelectorAll(".bay").forEach(function (bay) { map.bays[bayKey(bay)] = bayState(bay); });
    document.querySelectorAll(".lot-free").forEach(function (badge) { map.free[lotName(badge)] = badge.textContent; });
    return map;
  }

  function loadSnapshot() {
    try { return JSON.parse(window.sessionStorage.getItem(snapshotKey)); } catch (e) { return null; }
  }

  function saveSnapshot(map) {
    try { window.sessionStorage.setItem(snapshotKey, JSON.stringify(map)); } catch (e) { /* storage off: no memory */ }
  }

  function driveOut(bay) {
    var ghost = document.createElement("span");
    ghost.className = "car departing";
    ghost.setAttribute("aria-hidden", "true");
    bay.insertBefore(ghost, bay.firstChild);
    setTimeout(function () { ghost.remove(); }, DEPART_ANIMATION_MS);
  }

  // First visit in this tab: the parked cars drive in one after another.
  function playIntro() {
    document.querySelectorAll(".bay.occupied").forEach(function (bay, index) {
      var car = bay.querySelector(".car");
      if (car) { car.style.animationDelay = Math.min(index * INTRO_STAGGER_MS, INTRO_MAX_DELAY_MS) + "ms"; }
      bay.classList.add("arrived");
    });
  }

  function animateChanges(before) {
    var after = readMap();
    if (!reduceMotion) {
      document.querySelectorAll(".bay").forEach(function (bay) {
        var was = before.bays[bayKey(bay)];
        var now = bayState(bay);
        if (was === undefined || was === now) { return; }
        if (now === "occupied") {
          bay.classList.add("arrived");
        } else if (was === "occupied") {
          driveOut(bay);
        }
      });
      document.querySelectorAll(".lot-free").forEach(function (badge) {
        var was = before.free[lotName(badge)];
        if (was !== undefined && was !== badge.textContent) { badge.classList.add("bumped"); }
      });
    }
    saveSnapshot(after);
  }

  if (document.querySelector(".bay")) {
    var previous = loadSnapshot();
    if (previous && previous.bays) {
      animateChanges(previous);
    } else {
      if (!reduceMotion) { playIntro(); }
      saveSnapshot(readMap());
    }
  }

  // ---------- Other page motion (visual only) ----------
  var COUNT_UP_MS = 700;
  var COUNT_UP_GRACE_MS = 200;
  var BAR_STAGGER_MS = 25;
  if (!reduceMotion) {
    // Whole numbers on the overview figures count up from zero. Money and times
    // ("EGP 120.00", "14:00") are left as they are.
    document.querySelectorAll(".figure b").forEach(function (figure) {
      var text = figure.textContent.trim();
      if (!/^\d+$/.test(text) || text === "0") { return; }
      var target = parseInt(text, 10);
      var start = null;
      var finished = false;
      var step = function (now) {
        if (finished) { return; }
        if (start === null) { start = now; }
        var progress = Math.min((now - start) / COUNT_UP_MS, 1);
        figure.textContent = String(Math.round(target * (1 - Math.pow(1 - progress, 3))));
        if (progress < 1) { window.requestAnimationFrame(step); } else { finished = true; }
      };
      figure.textContent = "0";
      window.requestAnimationFrame(step);
      // Safety net: a tab opened in the background gets no animation frames, but
      // the real number must still be there when someone looks.
      setTimeout(function () { finished = true; figure.textContent = text; }, COUNT_UP_MS + COUNT_UP_GRACE_MS);
    });

    // Report chart: the hourly bars grow one after another, left to right.
    document.querySelectorAll(".bars > div").forEach(function (bar, index) {
      bar.style.animationDelay = index * BAR_STAGGER_MS + "ms";
    });
  }

  // Live areas: any element with data-refresh-url is re-fetched every 2 seconds.
  // This is how the parking map shows a change within the 3 seconds of NFR1.
  // The area is redrawn only when the server's answer differs from the last one,
  // so running animations and hover states are not reset for nothing.
  var REFRESH_INTERVAL_MS = 2000;
  var liveAreas = document.querySelectorAll("[data-refresh-url]");
  if (liveAreas.length > 0) {
    var lastAnswers = [];
    setInterval(function () {
      liveAreas.forEach(function (area, index) {
        fetch(area.getAttribute("data-refresh-url"), { credentials: "same-origin" })
          .then(function (response) { return response.ok ? response.text() : null; })
          .then(function (html) {
            if (html === null || html === lastAnswers[index]) { return; }
            lastAnswers[index] = html;
            var before = readMap();
            area.innerHTML = html;
            animateChanges(before);
          })
          .catch(function () { /* the server is restarting; try again on the next tick */ });
      });
    }, REFRESH_INTERVAL_MS);
  }

  document.addEventListener("click", function (event) {
    var target = event.target;
    if (!(target instanceof Element)) { return; }

    // Demo accounts on the sign-in page: fill the form.
    var account = target.closest("[data-fill-email]");
    if (account) {
      document.getElementById("email").value = account.getAttribute("data-fill-email");
      document.getElementById("password").value = account.getAttribute("data-fill-password");
      document.getElementById("password").focus();
      return;
    }

    // Copy a QR token so it can be pasted into the gate simulator.
    var copy = target.closest("[data-copy]");
    if (copy && navigator.clipboard) {
      navigator.clipboard.writeText(copy.getAttribute("data-copy")).then(function () {
        var original = copy.textContent;
        copy.textContent = "Copied";
        setTimeout(function () { copy.textContent = original; }, 1500);
      });
    }
  });

  // Ask before actions that cannot be undone.
  document.addEventListener("submit", function (event) {
    var form = event.target;
    if (form instanceof HTMLFormElement && form.hasAttribute("data-confirm")) {
      if (!window.confirm(form.getAttribute("data-confirm"))) { event.preventDefault(); }
    }
  });
})();
