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

  // Live areas (see the end of this file). Their HTML as the server sent it is
  // kept before any animation class is added, to recognise an unchanged answer.
  // (In Arabic mode i18n.js has already rewritten the page, and has kept the
  // HTML it found in servedHtml for this comparison.)
  var liveAreas = document.querySelectorAll("[data-refresh-url]");
  var servedHtml = Array.prototype.map.call(liveAreas, function (area) {
    return typeof area.servedHtml === "string" ? area.servedHtml : area.innerHTML;
  });
  function translate(text) { return window.scpI18n ? window.scpI18n.text(text) : text; }

  // Lots and bays are followed by their data attributes, never by visible
  // words: the words change with the language.
  function lotKey(element) {
    var lot = element.closest(".lot");
    return lot ? lot.getAttribute("data-lot") || "" : "";
  }

  // The spot code is unique within its lot.
  function bayKey(bay) {
    return lotKey(bay) + "|" + (bay.getAttribute("data-spot") || "");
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
    document.querySelectorAll(".lot-free").forEach(function (badge) { map.free[lotKey(badge)] = badge.getAttribute("data-free"); });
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
        var was = before.free[lotKey(badge)];
        if (was !== undefined && was !== badge.getAttribute("data-free")) { badge.classList.add("bumped"); }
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
  var ROW_STAGGER_MS = 40;
  var ROW_MAX_DELAY_MS = 600;

  // "4,000" -> 4000; the text is shown again with the same separators and decimals.
  function formatAmount(value, decimals) {
    var parts = value.toFixed(decimals).split(".");
    parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ",");
    return parts.join(".");
  }

  if (!reduceMotion) {
    // Figures count up from zero: whole numbers ("12") and money ("EGP 4,000.00",
    // or the amount followed by the currency in Arabic mode).
    // Times ("14:00") and other text are left as they are.
    document.querySelectorAll(".figure b").forEach(function (figure) {
      var text = figure.textContent.trim();
      var match = /^([^\d:]*?)([\d,]+)(\.\d+)?([^\d:]*)$/.exec(text);
      if (!match) { return; }
      var prefix = match[1] || "";
      var suffix = match[4] || "";
      var decimals = match[3] ? match[3].length - 1 : 0;
      var target = parseFloat(match[2].replace(/,/g, "") + (match[3] || ""));
      if (!(target > 0)) { return; }
      var start = null;
      var finished = false;
      var step = function (now) {
        if (finished) { return; }
        if (start === null) { start = now; }
        var progress = Math.min((now - start) / COUNT_UP_MS, 1);
        figure.textContent = prefix + formatAmount(target * (1 - Math.pow(1 - progress, 3)), decimals) + suffix;
        if (progress < 1) { window.requestAnimationFrame(step); } else { finished = true; figure.textContent = text; }
      };
      figure.textContent = prefix + formatAmount(0, decimals) + suffix;
      window.requestAnimationFrame(step);
      // Safety net: a tab opened in the background gets no animation frames, but
      // the real number must still be there when someone looks.
      setTimeout(function () { finished = true; figure.textContent = text; }, COUNT_UP_MS + COUNT_UP_GRACE_MS);
    });

    // Report chart: the hourly bars grow one after another, left to right.
    document.querySelectorAll(".bars > div").forEach(function (bar, index) {
      bar.style.animationDelay = index * BAR_STAGGER_MS + "ms";
    });

    // Table rows slide in one after another, each table on its own.
    document.querySelectorAll("tbody").forEach(function (body) {
      Array.prototype.forEach.call(body.rows, function (row, index) {
        row.style.animationDelay = Math.min(index * ROW_STAGGER_MS, ROW_MAX_DELAY_MS) + "ms";
      });
    });
  }

  // Blocks that start below the window rise in when they are scrolled to,
  // instead of all at once while nobody is looking at them.
  if (!reduceMotion && "IntersectionObserver" in window) {
    var revealer = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) { return; }
        entry.target.classList.add("in");
        revealer.unobserve(entry.target);
      });
    }, { threshold: 0.08 });
    document.querySelectorAll(".main > *").forEach(function (block) {
      if (block.getBoundingClientRect().top > window.innerHeight) {
        block.classList.add("below");
        revealer.observe(block);
      }
    });
  }

  // A pressed button sends out a ring from the place it was pressed.
  var RIPPLE_MS = 600;
  document.addEventListener("pointerdown", function (event) {
    var button = event.target instanceof Element ? event.target.closest(".btn") : null;
    if (!button || reduceMotion || button.disabled) { return; }
    var box = button.getBoundingClientRect();
    var ring = document.createElement("span");
    ring.className = "ripple";
    ring.style.left = event.clientX - box.left + "px";
    ring.style.top = event.clientY - box.top + "px";
    button.appendChild(ring);
    setTimeout(function () { ring.remove(); }, RIPPLE_MS);
  });

  // Leaving the page: style.css draws a yellow progress line while the next page
  // loads. Not for new tabs, in-page anchors or the CSV download (the page stays).
  var LEAVING_TIMEOUT_MS = 5000;
  function markLeaving() {
    if (reduceMotion) { return; }
    document.documentElement.classList.add("leaving");
    setTimeout(function () { document.documentElement.classList.remove("leaving"); }, LEAVING_TIMEOUT_MS);
  }
  // The back button can show this page again from the browser's memory.
  window.addEventListener("pageshow", function () { document.documentElement.classList.remove("leaving"); });
  document.addEventListener("click", function (event) {
    if (event.defaultPrevented || event.button !== 0 || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) { return; }
    var link = event.target instanceof Element ? event.target.closest("a[href]") : null;
    if (!link || link.target || link.hasAttribute("download") || link.origin !== window.location.origin) { return; }
    if (/\.csv$/.test(link.pathname)) { return; }
    if (link.pathname === window.location.pathname && link.search === window.location.search && link.hash) { return; }
    markLeaving();
  });

  // Live areas: any element with data-refresh-url is re-fetched every 2 seconds.
  // This is how the parking map shows a change within the 3 seconds of NFR1.
  // The area is redrawn only when the server's answer differs from the last one,
  // so running animations and hover states are not reset for nothing.
  var REFRESH_INTERVAL_MS = 2000;
  if (liveAreas.length > 0) {
    var lastAnswers = [];
    setInterval(function () {
      liveAreas.forEach(function (area, index) {
        fetch(area.getAttribute("data-refresh-url"), { credentials: "same-origin" })
          .then(function (response) { return response.ok ? response.text() : null; })
          .then(function (html) {
            if (html === null || html === lastAnswers[index]) { return; }
            var firstAnswer = lastAnswers[index] === undefined;
            lastAnswers[index] = html;
            if (firstAnswer) {
              // Same as what the page was served with: keep the running animations.
              var probe = document.createElement("div");
              probe.innerHTML = html;
              if (probe.innerHTML === servedHtml[index]) { return; }
            }
            var before = readMap();
            area.innerHTML = html;
            if (window.scpI18n) { window.scpI18n.apply(area); }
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
        copy.textContent = translate("Copied");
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
    if (!event.defaultPrevented) { markLeaving(); }
  });
})();
