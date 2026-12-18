// Smart Campus Parking - the small amount of browser-side behaviour.
// All rules live on the server; this file only refreshes live areas and
// saves a few clicks.

(function () {
  "use strict";

  // Live areas: any element with data-refresh-url is re-fetched every 2 seconds.
  // This is how the parking map shows a change within the 3 seconds of NFR1.
  var REFRESH_INTERVAL_MS = 2000;
  var liveAreas = document.querySelectorAll("[data-refresh-url]");
  if (liveAreas.length > 0) {
    setInterval(function () {
      liveAreas.forEach(function (area) {
        fetch(area.getAttribute("data-refresh-url"), { credentials: "same-origin" })
          .then(function (response) { return response.ok ? response.text() : null; })
          .then(function (html) { if (html !== null) { area.innerHTML = html; } })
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
