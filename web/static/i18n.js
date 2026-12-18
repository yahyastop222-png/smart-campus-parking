// Smart Campus Parking - Arabic mode.
//
// The server always writes the pages in English. When the reader has chosen
// Arabic, this file rewrites the text of the page in the browser and turns the
// layout right-to-left. The model, the services and the C++ views know nothing
// about it, so the second language cannot change a rule or a calculation.
//
// How a sentence is translated:
//   1. The parts that are data, not language, are taken out and replaced by "#":
//      numbers, dates, amounts of money, number plates, QR and receipt codes,
//      spot codes, and the names of lots and gates.
//        "Spot A-03 is held for ABC1234 until 2026-12-18 14:05."
//        becomes the template "Spot # is held for # until #."
//   2. The template is looked up in the dictionary (i18n-ar.js), and the data
//      is put back into the Arabic sentence, in order ("#") or by position ("{2}").
//   3. Sentences that contain free text the system cannot know (a person's
//      name, a reason someone typed) are matched by the patterns that use "*".
// Anything that is not found stays in English, so nothing ever disappears.
//
// The dictionary itself is in i18n-ar.js, which the page loads just before this
// file (it fills window.scpArabic). To see what is still untranslated on a
// page, run in the browser console:  scpI18n.missing()

(function () {
  "use strict";

  var STORAGE_KEY = "scp-lang";
  var LRI = "\u2066";  // left-to-right isolate: keeps a plate or a date readable inside Arabic text
  var FSI = "\u2068";  // first-strong isolate: typed text keeps the direction of its own language
  var PDI = "\u2069";

  var language = "en";
  var debug = false;
  try {
    language = window.localStorage.getItem(STORAGE_KEY) === "ar" ? "ar" : "en";
    debug = window.localStorage.getItem("scp-i18n-debug") === "1";
  } catch (e) { /* storage switched off: English */ }

  var arabic = window.scpArabic || { exact: {}, patterns: [], names: {} };
  var missing = {};

  // ---------- Step 1: take the data out ----------
  // One alternative per kind of data; the order matters where two could match.
  var TOKEN = new RegExp([
    "(\\d{4}-\\d{2}-\\d{2}(?: \\d{2}:\\d{2})?)",              // 1 date, or date and time
    "(-?EGP [\\d,]+(?:\\.\\d{2})?)",                           // 2 money
    "([\\w.+-]+@[\\w.-]*\\w|\\b[A-Z]{2,5}-[A-Z0-9]+(?:-[A-Z0-9]+)*\\b)",  // 3 e-mail; QR, receipt and staff codes
    "\\b([A-Z]{2,3} ?\\d{3,4})\\b",                            // 4 number plate
    "\\b([A-Z]-\\d{2,3})\\b",                                  // 5 spot code
    "(Gate \\d+ \\((?:Student|Staff|Visitor|Accessible) Lot [A-Z]\\))",  // 6 gate name
    "((?:Student|Staff|Visitor|Accessible) Lot [A-Z])",        // 7 lot name
    "(\\d+(?:,\\d{3})*(?:\\.\\d+)?)"                           // 8 any other number
  ].join("|"), "g");

  function isolate(text) { return LRI + text + PDI; }

  function lotName(name) {
    var parts = /^(\w+) Lot ([A-Z])$/.exec(name);
    return parts ? (arabic.names[parts[1]] || parts[1]) + " " + isolate(parts[2]) : name;
  }

  /// How one piece of data is written inside an Arabic sentence.
  function showToken(kind, value) {
    switch (kind) {
      // The word joiners keep a date and its time on one line: broken in two, the halves swap places.
      case 1: return isolate(value.replace(/-/g, "-\u2060").replace(" ", "\u00a0"));
      case 2: return isolate(value.replace("EGP ", "")) + " " + (arabic.names.EGP || "EGP");
      case 6: {
        var gate = /^Gate (\d+) \((.+)\)$/.exec(value);
        return (arabic.names.Gate || "Gate") + " " + gate[1] + " (" + lotName(gate[2]) + ")";
      }
      case 7: return lotName(value);
      case 8: return value;
      default: return isolate(value);
    }
  }

  function tokenise(text) {
    var values = [];
    var template = text.replace(TOKEN, function (match) {
      for (var kind = 1; kind <= 8; kind++) {
        if (arguments[kind] !== undefined) { values.push(showToken(kind, match)); break; }
      }
      return "#";
    });
    return { template: template, values: values };
  }

  // ---------- Step 2: look the template up and put the data back ----------
  function fill(arabicTemplate, values, captures) {
    var nextValue = 0;
    var nextCapture = 0;
    return arabicTemplate.replace(/\{(\d)\}|#|\*/g, function (mark, position) {
      if (position) { return values[Number(position) - 1] || ""; }
      if (mark === "#") { return values[nextValue++] || ""; }
      return captures[nextCapture++] || "";
    });
  }

  function countMarks(text) { return (text.match(/#/g) || []).length; }

  // ---------- Step 3: sentences with free text in them ----------
  var compiled = null;
  function compilePatterns() {
    compiled = (arabic.patterns || []).map(function (pair) {
      var literals = pair[0].split("*");
      var source = literals.map(function (literal) {
        return literal.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
      }).join("(.+?)");
      return { literals: literals, regex: new RegExp("^" + source + "$"), arabic: pair[1] };
    });
  }

  function matchPattern(template, values) {
    if (compiled === null) { compilePatterns(); }
    for (var i = 0; i < compiled.length; i++) {
      var found = compiled[i].regex.exec(template);
      if (!found) { continue; }
      // Share the data out: each "#" belongs either to the fixed words of the
      // pattern or to one of the captured pieces of free text.
      var outer = [];
      var captures = [];
      var used = 0;
      for (var part = 0; part < compiled[i].literals.length; part++) {
        var inLiteral = countMarks(compiled[i].literals[part]);
        outer = outer.concat(values.slice(used, used + inLiteral));
        used += inLiteral;
        if (part + 1 < found.length) {
          var inCapture = countMarks(found[part + 1]);
          // A captured name or typed reason has no translation: it is shown as it was written.
          var captureValues = values.slice(used, used + inCapture);
          var capture = render(found[part + 1], captureValues, true);
          captures.push(capture === null ? FSI + fill(found[part + 1], captureValues, []) + PDI : capture);
          used += inCapture;
        }
      }
      return fill(compiled[i].arabic, outer, captures);
    }
    return null;
  }

  /// A template with its data, in Arabic. `quiet`: do not report it as missing
  /// (a captured name or a typed reason is not expected to be in the dictionary).
  function render(template, values, quiet) {
    if (Object.prototype.hasOwnProperty.call(arabic.exact, template)) {
      return fill(arabic.exact[template], values, []);
    }
    var byPattern = matchPattern(template, values);
    if (byPattern !== null) { return byPattern; }
    if (!/[A-Za-z]{2}/.test(template)) {
      return fill(template, values, []);  // only data: nothing to translate
    }
    if (!quiet) { report(template); }
    return null;
  }

  function report(template) {
    if (missing[template]) { return; }
    missing[template] = true;
    if (debug && window.console) { window.console.log("[i18n-missing] " + template); }
  }

  /// One piece of text, in Arabic when a translation is known; otherwise unchanged.
  function translateText(text) {
    // "№" stands for a "#" printed on the page ("Ticket #12"), so that "#" can
    // mean "a piece of data" in the dictionary.
    var core = text.replace(/\s+/g, " ").trim().replace(/#/g, "\u2116");
    if (core === "" || !/[A-Za-z]{2}/.test(core)) {
      // Only data, such as a date alone in a table cell: nothing to translate, but
      // inside right-to-left text its parts would be shown in reverse order.
      if (/\d\D+\d/.test(core) && core.indexOf(LRI) < 0) {
        return text.replace(/\S[\s\S]*\S/, function (data) { return isolate(data); });
      }
      return text;
    }
    if (Object.prototype.hasOwnProperty.call(arabic.exact, core)) {
      return text.replace(/\S[\s\S]*\S|\S/, arabic.exact[core]);
    }
    var parts = tokenise(core);
    var result = render(parts.template, parts.values, false);
    if (result === null) {
      // Left as it was written (a name, a typed note). The isolate keeps its own
      // punctuation in place: without it the full stop of an English sentence
      // jumps to the wrong end inside the right-to-left page.
      if (core.indexOf(FSI) >= 0 || core.indexOf(LRI) >= 0) { return text; }
      return text.replace(/\S[\s\S]*\S|\S/, function (kept) { return FSI + kept + PDI; });
    }
    // keep the spaces that separated this text from its neighbours
    return text.replace(/\S[\s\S]*\S|\S/, function () { return result; });
  }

  // ---------- The page ----------
  var ATTRIBUTES = ["placeholder", "title", "aria-label", "data-confirm", "alt"];
  var SKIP = "script, style, code, pre, textarea, [data-no-i18n], .plate";

  function applyTo(root, dryRun) {
    var walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT, null);
    var nodes = [];
    while (walker.nextNode()) { nodes.push(walker.currentNode); }
    nodes.forEach(function (node) {
      var parent = node.parentElement;
      if (!parent || parent.closest(SKIP)) { return; }
      var translated = translateText(node.nodeValue);
      if (!dryRun && translated !== node.nodeValue) { node.nodeValue = translated; }
    });
    var holders = root.querySelectorAll ? root.querySelectorAll("[placeholder], [title], [aria-label], [data-confirm], [alt]") : [];
    Array.prototype.forEach.call(holders, function (element) {
      if (element.closest("[data-no-i18n]")) { return; }
      ATTRIBUTES.forEach(function (name) {
        if (!element.hasAttribute(name)) { return; }
        var translated = translateText(element.getAttribute(name));
        if (!dryRun && translated !== element.getAttribute(name)) { element.setAttribute(name, translated); }
      });
    });
  }

  function start() {
    var root = document.documentElement;
    if (language === "ar") {
      root.lang = "ar";
      root.dir = "rtl";
      // app.js compares live areas with what the server sent: keep that for it.
      Array.prototype.forEach.call(document.querySelectorAll("[data-refresh-url]"), function (area) {
        area.servedHtml = area.innerHTML;
      });
      applyTo(document.body, false);
      document.title = translateText(document.title.replace(" - Smart Campus Parking", "")) + " - " +
          translateText("Smart Campus Parking");
    } else if (debug) {
      applyTo(document.body, true);  // only lists what a switch to Arabic would leave in English
    }
    // The button shows the name of the other language.
    Array.prototype.forEach.call(document.querySelectorAll("[data-lang-toggle]"), function (button) {
      var label = button.querySelector("b");
      if (language === "ar" && label) { label.textContent = "English"; label.lang = "en"; }
      button.addEventListener("click", function () {
        try { window.localStorage.setItem(STORAGE_KEY, language === "ar" ? "en" : "ar"); } catch (e) { return; }
        window.location.reload();
      });
    });
    root.classList.remove("i18n-wait");
  }

  window.scpI18n = {
    language: language,
    /// Translates one piece of text (used by app.js for the few words it writes itself).
    text: function (text) { return language === "ar" ? translateText(text) : text; },
    /// Translates a part of the page that was just replaced (the live areas).
    apply: function (root) { if (language === "ar") { applyTo(root, false); } else if (debug) { applyTo(root, true); } },
    /// The templates met so far that have no Arabic yet.
    missing: function () { return Object.keys(missing).sort(); }
  };

  start();
})();
