// Smart Campus Parking - motion on the welcome page.
// Visual only. Every figure on the page was written by the server; this file
// decides when things appear and makes a few of them follow the pointer or the
// scroll position. With reduced motion switched on it does nothing but show them.

(function () {
  "use strict";

  var COUNT_UP_MS = 1100;
  var STAGGER_MS = 90;
  var TILT_DEGREES = 7;
  var reduceMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  var root = document.documentElement;

  // ---------- Headline: wrap each word so style sheet can raise them one by one ----------
  // Runs after i18n.js, so it wraps whichever language is on the page.
  var wordIndex = 0;
  function wrapWords(node) {
    Array.prototype.slice.call(node.childNodes).forEach(function (child) {
      if (child.nodeType === 1) { wrapWords(child); return; }
      if (child.nodeType !== 3) { return; }
      var pieces = document.createDocumentFragment();
      child.textContent.split(/(\s+)/).forEach(function (part) {
        if (part === "") { return; }
        if (/^\s+$/.test(part)) { pieces.appendChild(document.createTextNode(" ")); return; }
        var word = document.createElement("span");
        word.className = "w";
        word.style.setProperty("--i", wordIndex++);
        word.textContent = part;
        pieces.appendChild(word);
      });
      node.replaceChild(pieces, child);
    });
  }
  document.querySelectorAll("[data-words]").forEach(wrapWords);

  // ---------- Figures count up when they are scrolled to ----------
  function countUp(figure) {
    var text = figure.getAttribute("data-count");
    var match = /^([\d,]+)(\.\d+)?$/.exec(text);
    if (!match || reduceMotion) { return; }
    var decimals = match[2] ? match[2].length - 1 : 0;
    var target = parseFloat(text.replace(/,/g, ""));
    var start = null;
    var done = false;
    function show(value) {
      var parts = value.toFixed(decimals).split(".");
      parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ",");
      figure.textContent = parts.join(".");
    }
    function step(now) {
      if (done) { return; }
      if (start === null) { start = now; }
      var progress = Math.min((now - start) / COUNT_UP_MS, 1);
      show(target * (1 - Math.pow(1 - progress, 4)));
      if (progress < 1) { window.requestAnimationFrame(step); } else { done = true; show(target); }
    }
    show(0);
    window.requestAnimationFrame(step);
    // A tab in the background gets no animation frames; the real number must still appear.
    setTimeout(function () { done = true; show(target); }, COUNT_UP_MS + 300);
  }

  // ---------- Blocks rise in when they are scrolled to ----------
  var revealed = document.querySelectorAll(".reveal");
  function show(element) {
    element.classList.add("in");
    element.querySelectorAll("[data-count]").forEach(countUp);
    if (element.hasAttribute("data-count")) { countUp(element); }
  }
  // Neighbours in the same row come in one after another.
  Array.prototype.forEach.call(revealed, function (element) {
    var position = Array.prototype.indexOf.call(element.parentNode.children, element);
    element.style.setProperty("--d", Math.min(position, 6) * STAGGER_MS + "ms");
  });
  if (reduceMotion || !("IntersectionObserver" in window)) {
    Array.prototype.forEach.call(revealed, function (element) { element.classList.add("in"); });
  } else {
    var observer = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) { return; }
        show(entry.target);
        observer.unobserve(entry.target);
      });
    }, { threshold: 0.2, rootMargin: "0px 0px -6% 0px" });
    Array.prototype.forEach.call(revealed, function (element) { observer.observe(element); });
  }

  // ---------- Things that follow the scroll ----------
  var topBar = document.querySelector(".l-top");
  var steps = document.querySelector(".l-steps");
  var waiting = false;
  function onScroll() {
    waiting = false;
    var scrollable = root.scrollHeight - window.innerHeight;
    root.style.setProperty("--scroll", scrollable > 0 ? (window.scrollY / scrollable).toFixed(4) : "0");
    if (topBar) { topBar.classList.toggle("scrolled", window.scrollY > 24); }
    if (steps && !reduceMotion) {
      // The little car on the road is at the start when the road enters the
      // window from below and at the end when it is about to leave at the top.
      var box = steps.getBoundingClientRect();
      var travelled = (window.innerHeight * 0.85 - box.top) / (window.innerHeight * 0.6);
      steps.style.setProperty("--p", Math.max(0, Math.min(1, travelled)).toFixed(3));
    }
  }
  window.addEventListener("scroll", function () {
    if (!waiting) { waiting = true; window.requestAnimationFrame(onScroll); }
  }, { passive: true });
  onScroll();

  if (reduceMotion) { return; }

  // ---------- Things that follow the pointer ----------
  var hero = document.querySelector(".l-hero");
  if (hero) {
    hero.addEventListener("pointermove", function (event) {
      var box = hero.getBoundingClientRect();
      hero.style.setProperty("--mx", ((event.clientX - box.left) / box.width * 100).toFixed(1) + "%");
      hero.style.setProperty("--my", ((event.clientY - box.top) / box.height * 100).toFixed(1) + "%");
    });
  }
  document.querySelectorAll("[data-tilt]").forEach(function (card) {
    card.addEventListener("pointermove", function (event) {
      var box = card.getBoundingClientRect();
      var x = (event.clientX - box.left) / box.width;
      var y = (event.clientY - box.top) / box.height;
      card.style.setProperty("--ry", ((x - 0.5) * 2 * TILT_DEGREES).toFixed(2) + "deg");
      card.style.setProperty("--rx", ((0.5 - y) * 2 * TILT_DEGREES).toFixed(2) + "deg");
      card.style.setProperty("--mx", (x * 100).toFixed(1) + "%");
      card.style.setProperty("--my", (y * 100).toFixed(1) + "%");
    });
    card.addEventListener("pointerleave", function () {
      card.style.removeProperty("--rx");
      card.style.removeProperty("--ry");
    });
  });
})();
