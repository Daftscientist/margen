// Margen documentation: theme toggle, language switcher, search, copy buttons, the "on this page" highlight and the
// small-screen menu. No dependencies.
(function () {
  "use strict";
  var html = document.documentElement;
  var root = html.dataset.root || "";
  var lang = html.dataset.lang || "";
  var path = html.dataset.path || "";
  var langs = (html.dataset.langs || "").split(" ").filter(Boolean);
  var store = {
    get: function (k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
    set: function (k, v) { try { localStorage.setItem(k, v); } catch (e) {} }
  };

  // Theme.
  var themeButton = document.querySelector(".theme");
  if (themeButton) {
    themeButton.addEventListener("click", function () {
      var next = html.dataset.theme === "dark" ? "light" : "dark";
      html.dataset.theme = next;
      store.set("margen-theme", next);
    });
  }

  // Language switcher: the same page and section in the chosen language, or that language's home if the page exists
  // only for some languages (the C memory guide).
  if (lang) store.set("margen-lang", lang);
  var select = document.getElementById("lang");
  if (select) {
    if (!lang) {
      var saved = store.get("margen-lang");
      if (saved) select.dataset.saved = saved;
    }
    select.addEventListener("change", function () {
      var to = select.value;
      if (!to) return;
      store.set("margen-lang", to);
      var target = path && (langs.length === 0 || langs.indexOf(to) >= 0) ? path : "index";
      location.href = root + to + "/" + target + ".html" + (target === path ? location.hash : "");
    });
  }

  // Search over the language's index (search.json), loaded on first use.
  var input = document.getElementById("search-input");
  var list = document.getElementById("search-results");
  var index = null, loading = null, selected = -1, results = [];
  var searchLang = lang || store.get("margen-lang") || "rust";
  if (input && !lang) input.placeholder = "Search the reference";

  function load() {
    if (index || loading) return loading;
    loading = fetch(root + searchLang + "/search.json").then(function (r) { return r.json(); }).then(function (data) {
      index = data.map(function (e) { e.lt = e.t.toLowerCase(); e.ls = e.s.toLowerCase(); return e; });
    }).catch(function () { index = []; });
    return loading;
  }

  function score(e, terms, q) {
    var s = 0;
    for (var i = 0; i < terms.length; i++) {
      var t = terms[i], at = e.lt.indexOf(t);
      if (at < 0) {
        if (e.ls.indexOf(t) < 0) return 0;
        s += 1;
        continue;
      }
      s += 10;
      if (at === 0 || /[\s.(_:]/.test(e.lt.charAt(at - 1))) s += 8;
    }
    var name = e.lt.split(" ")[0];
    if (name === q || name.endsWith("." + q) || name.endsWith("::" + q)) s += 40;
    if (e.k === "interface") s += 6;
    if (e.k === "guide") s += 3;
    return s - e.t.length / 40;
  }

  function escapeHtml(s) {
    return s.replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; });
  }

  function render() {
    list.innerHTML = "";
    if (!results.length) {
      list.innerHTML = '<li class="empty">Nothing matches. Try a member name such as querySelector or class_list.</li>';
    }
    results.forEach(function (e, i) {
      var li = document.createElement("li");
      li.setAttribute("role", "option");
      li.id = "sr-" + i;
      if (i === selected) li.setAttribute("aria-selected", "true");
      li.innerHTML = '<a href="' + root + searchLang + "/" + e.u + '"><span class="r-kind">' + escapeHtml(e.k) + '</span><span class="r-title">' +
        escapeHtml(e.t) + "</span>" + (e.s ? '<span class="r-sum">' + escapeHtml(e.s) + "</span>" : "") + "</a>";
      list.appendChild(li);
    });
    list.hidden = false;
    input.setAttribute("aria-expanded", "true");
  }

  function search() {
    var q = input.value.trim().toLowerCase();
    if (!q) { close(); return; }
    load().then(function () {
      var terms = q.split(/\s+/);
      results = index.map(function (e) { return [score(e, terms, q), e]; })
        .filter(function (x) { return x[0] > 0; })
        .sort(function (a, b) { return b[0] - a[0]; })
        .slice(0, 24).map(function (x) { return x[1]; });
      selected = results.length ? 0 : -1;
      render();
    });
  }

  function close() {
    if (!list) return;
    list.hidden = true;
    input.setAttribute("aria-expanded", "false");
  }

  if (input) {
    input.addEventListener("focus", load);
    input.addEventListener("input", search);
    input.addEventListener("keydown", function (ev) {
      if (ev.key === "ArrowDown" || ev.key === "ArrowUp") {
        if (!results.length) return;
        ev.preventDefault();
        selected = (selected + (ev.key === "ArrowDown" ? 1 : results.length - 1)) % results.length;
        render();
        var el = document.getElementById("sr-" + selected);
        if (el) el.scrollIntoView({ block: "nearest" });
      } else if (ev.key === "Enter" && selected >= 0 && results[selected]) {
        ev.preventDefault();
        location.href = root + searchLang + "/" + results[selected].u;
      } else if (ev.key === "Escape") {
        close();
        input.blur();
      }
    });
    document.addEventListener("click", function (ev) { if (!ev.target.closest(".search")) close(); });
    document.addEventListener("keydown", function (ev) {
      var tag = (ev.target.tagName || "").toLowerCase();
      if (ev.key === "/" && tag !== "input" && tag !== "textarea" && tag !== "select") {
        ev.preventDefault();
        input.focus();
      }
    });
  }

  // Copy buttons on code blocks.
  document.querySelectorAll(".code .copy").forEach(function (b) {
    b.addEventListener("click", function () {
      var code = b.parentNode.querySelector("code").innerText;
      navigator.clipboard.writeText(code).then(function () {
        b.textContent = "Copied";
        b.classList.add("done");
        setTimeout(function () { b.textContent = "Copy"; b.classList.remove("done"); }, 1400);
      });
    });
  });

  // Small screens: the navigation as a panel.
  var menu = document.querySelector(".menu");
  if (menu) {
    menu.addEventListener("click", function () {
      var open = document.body.classList.toggle("nav-open");
      menu.setAttribute("aria-expanded", open ? "true" : "false");
    });
  }

  // Keep the current page visible in the sidebar.
  var current = document.querySelector(".sidebar a.current");
  if (current && current.scrollIntoView) current.scrollIntoView({ block: "center" });

  // Highlight the section being read in "On this page".
  var tocLinks = Array.prototype.slice.call(document.querySelectorAll(".toc a"));
  if (tocLinks.length && "IntersectionObserver" in window) {
    var byId = {};
    tocLinks.forEach(function (a) { byId[decodeURIComponent(a.hash.slice(1))] = a; });
    var visible = {};
    var obs = new IntersectionObserver(function (entries) {
      entries.forEach(function (e) { visible[e.target.id] = e.isIntersecting; });
      var first = null;
      document.querySelectorAll(".content h2[id], .content h3[id]").forEach(function (h) { if (!first && visible[h.id] && byId[h.id]) first = h.id; });
      if (first) {
        tocLinks.forEach(function (a) { a.classList.remove("active"); });
        byId[first].classList.add("active");
      }
    }, { rootMargin: "-60px 0px -60% 0px" });
    document.querySelectorAll(".content h2[id], .content h3[id]").forEach(function (h) { obs.observe(h); });
  }
})();
