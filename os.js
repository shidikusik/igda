/* Nebula OS — system shell: boot, lock, window manager, dock, theming. */
(() => {
  "use strict";

  const $ = (s) => document.querySelector(s);
  const store = {
    get: (k, d) => { try { const v = localStorage.getItem("nebula:" + k); return v === null ? d : v; } catch { return d; } },
    set: (k, v) => { try { localStorage.setItem("nebula:" + k, v); } catch { /* noop */ } },
  };

  const WALLPAPERS = [
    "radial-gradient(1200px 800px at 20% 10%, #1b2a6b 0%, transparent 60%), radial-gradient(1000px 700px at 90% 90%, #5b21b6 0%, transparent 55%), linear-gradient(160deg, #05060d, #0a0f24)",
    "radial-gradient(900px 700px at 80% 20%, #0e7490 0%, transparent 55%), radial-gradient(1000px 800px at 10% 90%, #4c1d95 0%, transparent 60%), linear-gradient(160deg, #05060d, #0b1226)",
    "radial-gradient(1000px 700px at 50% 0%, #be185d 0%, transparent 55%), radial-gradient(900px 700px at 20% 100%, #b45309 0%, transparent 55%), linear-gradient(160deg, #1a0a16, #2a0f1e)",
    "radial-gradient(1000px 800px at 70% 20%, #0369a1 0%, transparent 55%), radial-gradient(900px 700px at 10% 90%, #0f766e 0%, transparent 60%), linear-gradient(160deg, #02040f, #04141f)",
    "radial-gradient(900px 700px at 50% 50%, #052e16 0%, transparent 60%), linear-gradient(160deg, #010402, #021008)",
  ];
  function wallCss(i) { return WALLPAPERS[i] || WALLPAPERS[0]; }

  /* ---------- Theme / wallpaper / accent ---------- */
  function applyTheme() { document.documentElement.dataset.theme = store.get("theme", "dark"); }
  function applyWallpaper() {
    const i = parseInt(store.get("wallpaper", "0"), 10) || 0;
    document.body.style.background = wallCss(i);
  }
  function applyAccent() {
    const a = store.get("accent", "");
    if (a) {
      document.documentElement.style.setProperty("--accent", a);
    }
  }

  const ctx = {
    store,
    wallCss,
    launch: (id) => openApp(id),
    setTheme: (t) => { store.set("theme", t); applyTheme(); },
    setWallpaper: (i) => { store.set("wallpaper", String(i)); applyWallpaper(); },
    setAccent: (a) => { store.set("accent", a); applyAccent(); },
    toggleReduceMotion: () => { store.set("reduceMotion", store.get("reduceMotion", "0") === "1" ? "0" : "1"); },
    refreshApp: (id) => { const w = windows.find((x) => x.id === id); if (w) remountApp(w); },
    notify: () => {},
  };

  /* ---------- Window manager ---------- */
  const windows = [];
  let zTop = 100;
  const winLayer = $("#windows");

  function focusWin(w) {
    windows.forEach((x) => x.el.classList.remove("focused"));
    w.el.classList.add("focused");
    w.el.style.zIndex = ++zTop;
    $("#tb-active").textContent = w.meta.name;
  }

  function remountApp(w) {
    const body = w.el.querySelector(".win-body");
    if (body._cleanup) body._cleanup();
    body.innerHTML = "";
    w.meta.mount(body, ctx);
  }

  function openApp(id) {
    const meta = NebulaApps.find((a) => a.id === id);
    if (!meta) return false;
    if (meta.special === "launchpad") { toggleLaunchpad(); return true; }

    const existing = windows.find((w) => w.id === id);
    if (existing) {
      existing.el.classList.remove("min", "hidden");
      focusWin(existing);
      return true;
    }

    const el = document.createElement("div");
    el.className = "win";
    const w = Math.min(meta.w || 520, window.innerWidth - 60);
    const h = Math.min(meta.h || 380, window.innerHeight - 120);
    el.style.width = w + "px";
    el.style.height = h + "px";
    el.style.left = Math.max(20, (window.innerWidth - w) / 2 + (windows.length * 26) % 120 - 60) + "px";
    el.style.top = Math.max(50, (window.innerHeight - h) / 2 + (windows.length * 22) % 100 - 50) + "px";
    el.innerHTML = `
      <div class="win-bar">
        <div class="win-dots">
          <button class="dot close" title="Close"></button>
          <button class="dot min" title="Minimize"></button>
          <button class="dot max" title="Maximize"></button>
        </div>
        <span class="win-icon">${meta.icon}</span>
        <span class="win-title">${meta.name}</span>
      </div>
      <div class="win-body"></div>
      <div class="win-resize"></div>`;
    winLayer.appendChild(el);

    const win = { id, el, meta, prev: null };
    windows.push(win);
    meta.mount(el.querySelector(".win-body"), ctx);
    focusWin(win);
    markDock(id, true);

    el.addEventListener("mousedown", () => focusWin(win));

    // Controls
    el.querySelector(".close").addEventListener("click", (e) => { e.stopPropagation(); closeWin(win); });
    el.querySelector(".min").addEventListener("click", (e) => { e.stopPropagation(); minimizeWin(win); });
    el.querySelector(".max").addEventListener("click", (e) => { e.stopPropagation(); toggleMax(win); });
    el.querySelector(".win-bar").addEventListener("dblclick", () => toggleMax(win));

    makeDraggable(win);
    makeResizable(win);
    return true;
  }

  function closeWin(win) {
    const body = win.el.querySelector(".win-body");
    if (body._cleanup) body._cleanup();
    win.el.remove();
    windows.splice(windows.indexOf(win), 1);
    markDock(win.id, false);
    $("#tb-active").textContent = windows.length ? windows[windows.length - 1].meta.name : "Desktop";
  }

  function minimizeWin(win) {
    win.el.classList.add("min");
    setTimeout(() => win.el.classList.add("hidden"), 200);
  }

  function toggleMax(win) {
    if (win.el.classList.contains("max")) {
      win.el.classList.remove("max");
      Object.assign(win.el.style, win.prev);
    } else {
      win.prev = { left: win.el.style.left, top: win.el.style.top, width: win.el.style.width, height: win.el.style.height };
      win.el.classList.add("max");
      Object.assign(win.el.style, { left: "0px", top: "38px", width: "100%", height: "calc(100% - 38px)" });
    }
  }

  function makeDraggable(win) {
    const bar = win.el.querySelector(".win-bar");
    let sx, sy, ox, oy, dragging = false;
    bar.addEventListener("mousedown", (e) => {
      if (e.target.classList.contains("dot")) return;
      if (win.el.classList.contains("max")) return;
      dragging = true;
      sx = e.clientX; sy = e.clientY;
      ox = parseInt(win.el.style.left); oy = parseInt(win.el.style.top);
      document.body.style.userSelect = "none";
    });
    window.addEventListener("mousemove", (e) => {
      if (!dragging) return;
      win.el.style.left = Math.max(0, Math.min(window.innerWidth - 60, ox + e.clientX - sx)) + "px";
      win.el.style.top = Math.max(38, Math.min(window.innerHeight - 40, oy + e.clientY - sy)) + "px";
    });
    window.addEventListener("mouseup", () => { dragging = false; document.body.style.userSelect = ""; });
  }

  function makeResizable(win) {
    const grip = win.el.querySelector(".win-resize");
    let sx, sy, ow, oh, resizing = false;
    grip.addEventListener("mousedown", (e) => {
      e.stopPropagation();
      resizing = true;
      sx = e.clientX; sy = e.clientY;
      ow = win.el.offsetWidth; oh = win.el.offsetHeight;
      document.body.style.userSelect = "none";
    });
    window.addEventListener("mousemove", (e) => {
      if (!resizing) return;
      win.el.style.width = Math.max(280, ow + e.clientX - sx) + "px";
      win.el.style.height = Math.max(180, oh + e.clientY - sy) + "px";
    });
    window.addEventListener("mouseup", () => { resizing = false; document.body.style.userSelect = ""; });
  }

  /* ---------- Dock ---------- */
  function buildDock() {
    const dock = $("#dock");
    const order = ["launchpad", "sep", "terminal", "files", "browser", "notes", "calculator", "assistant", "music", "sep", "settings"];
    dock.innerHTML = "";
    order.forEach((id) => {
      if (id === "sep") { const s = document.createElement("div"); s.className = "dock-sep"; dock.appendChild(s); return; }
      const meta = NebulaApps.find((a) => a.id === id);
      const el = document.createElement("div");
      el.className = "dock-app";
      el.dataset.app = id;
      el.innerHTML = `${meta.icon}<span class="tip">${meta.name}</span>`;
      el.addEventListener("click", () => openApp(id));
      dock.appendChild(el);
    });
  }
  function markDock(id, running) {
    const el = document.querySelector(`.dock-app[data-app="${id}"]`);
    if (el) el.classList.toggle("running", running);
  }

  /* ---------- Launchpad ---------- */
  function buildLaunchpad() {
    const grid = $("#launch-grid");
    grid.innerHTML = "";
    NebulaApps.filter((a) => !a.special).forEach((a) => {
      const el = document.createElement("div");
      el.className = "lp-app";
      el.dataset.name = a.name.toLowerCase();
      el.innerHTML = `<div class="lp-icon">${a.icon}</div><div class="lp-name">${a.name}</div>`;
      el.addEventListener("click", () => { toggleLaunchpad(false); openApp(a.id); });
      grid.appendChild(el);
    });
    $("#launch-search").addEventListener("input", (e) => {
      const q = e.target.value.toLowerCase();
      grid.querySelectorAll(".lp-app").forEach((el) =>
        (el.style.display = el.dataset.name.includes(q) ? "" : "none")
      );
    });
  }
  function toggleLaunchpad(force) {
    const lp = $("#launchpad");
    const show = force === undefined ? lp.classList.contains("hidden") : force;
    lp.classList.toggle("hidden", !show);
    if (show) { $("#launch-search").value = ""; $("#launch-search").focus(); buildLaunchpad(); }
  }

  /* ---------- Clocks & status ---------- */
  function tick() {
    const now = new Date();
    const time = now.toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" });
    const date = now.toLocaleDateString(undefined, { weekday: "long", month: "long", day: "numeric" });
    $("#tb-clock").textContent = time;
    $("#widget-time").textContent = time;
    $("#widget-date").textContent = date;
    $("#lock-clock").textContent = time;
    $("#lock-date").textContent = date;
    const cpu = 5 + Math.round(Math.abs(Math.sin(now.getTime() / 3000)) * 30);
    $("#tb-cpu").textContent = "CPU " + cpu + "%";
    const batt = $("#tb-batt");
    batt.textContent = (90 + Math.round(Math.abs(Math.sin(now.getTime() / 60000)) * 10)) + "%";
  }

  /* ---------- Animated background ---------- */
  function startBackground() {
    const canvas = $("#bg-canvas");
    const c = canvas.getContext("2d");
    let stars = [], raf;
    function resize() {
      canvas.width = window.innerWidth;
      canvas.height = window.innerHeight;
      const count = Math.min(160, Math.floor((canvas.width * canvas.height) / 9000));
      stars = Array.from({ length: count }, () => ({
        x: Math.random() * canvas.width,
        y: Math.random() * canvas.height,
        z: Math.random() * 0.8 + 0.2,
        r: Math.random() * 1.6 + 0.3,
      }));
    }
    function frame() {
      const reduce = store.get("reduceMotion", "0") === "1";
      c.clearRect(0, 0, canvas.width, canvas.height);
      for (const s of stars) {
        if (!reduce) { s.y += s.z * 0.25; if (s.y > canvas.height) s.y = 0; }
        c.globalAlpha = s.z;
        c.fillStyle = "#cfe9ff";
        c.beginPath();
        c.arc(s.x, s.y, s.r, 0, Math.PI * 2);
        c.fill();
      }
      c.globalAlpha = 1;
      raf = requestAnimationFrame(frame);
    }
    window.addEventListener("resize", resize);
    resize();
    frame();
  }

  /* ---------- Boot sequence ---------- */
  function boot() {
    const steps = [
      "Initializing kernel…",
      "Mounting quantum filesystem…",
      "Loading Stellar desktop…",
      "Waking Nova assistant…",
      "Calibrating starfield…",
      "Welcome to Nebula OS",
    ];
    let i = 0;
    const fill = $("#boot-fill");
    const status = $("#boot-status");
    const t = setInterval(() => {
      i++;
      fill.style.width = Math.min(100, (i / steps.length) * 100) + "%";
      status.textContent = steps[Math.min(i, steps.length - 1)];
      if (i >= steps.length) {
        clearInterval(t);
        setTimeout(() => {
          $("#boot").classList.add("fade-out");
          setTimeout(() => { $("#boot").classList.add("hidden"); $("#lock").classList.remove("hidden"); }, 600);
        }, 500);
      }
    }, 550);
  }

  function enterDesktop() {
    $("#lock").classList.add("fade-out");
    setTimeout(() => {
      $("#lock").classList.add("hidden");
      $("#desktop").classList.remove("hidden");
    }, 600);
  }

  /* ---------- Keyboard shortcuts ---------- */
  function keys() {
    window.addEventListener("keydown", (e) => {
      if (e.key === "Escape") toggleLaunchpad(false);
      if ((e.metaKey || e.ctrlKey) && e.key === " ") { e.preventDefault(); toggleLaunchpad(); }
    });
  }

  /* ---------- Init ---------- */
  function init() {
    applyTheme();
    applyWallpaper();
    applyAccent();
    startBackground();
    buildDock();
    tick();
    setInterval(tick, 1000);
    keys();

    $("#lock-enter").addEventListener("click", enterDesktop);
    $("#menu-btn").addEventListener("click", () => toggleLaunchpad());
    $("#launchpad").addEventListener("click", (e) => { if (e.target.id === "launchpad") toggleLaunchpad(false); });

    boot();
  }

  document.addEventListener("DOMContentLoaded", init);
})();
