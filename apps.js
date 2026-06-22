/* Nebula OS — application definitions.
 * Each app exposes: id, name, icon, and a mount(bodyEl, ctx) function.
 * ctx provides helpers: { launch, notify, setWallpaper, store }.
 */
const NebulaApps = (() => {
  /* ---------------- Terminal ---------------- */
  function terminal(body, ctx) {
    body.innerHTML = `<div class="term" id="term"></div>`;
    const term = body.querySelector("#term");
    const fs = {
      "~": ["Documents", "Downloads", "Pictures", "readme.txt"],
      "~/Documents": ["roadmap.md", "ideas.txt"],
      "~/Pictures": ["nebula.png", "aurora.jpg"],
    };
    let cwd = "~";
    const history = [];
    let hIdx = 0;

    function print(text, cls = "") {
      const div = document.createElement("div");
      div.className = "term-line " + cls;
      div.textContent = text;
      term.appendChild(div);
      term.scrollTop = term.scrollHeight;
    }

    const commands = {
      help: () =>
        print(
          "Commands: help, ls, cd <dir>, pwd, cat <file>, echo <text>, whoami, date, neofetch, theme <name>, open <app>, clear, banner"
        ),
      ls: () => print((fs[cwd] || []).join("   ") || "(empty)"),
      pwd: () => print(cwd),
      whoami: () => print("nebula-user"),
      date: () => print(new Date().toString()),
      clear: () => (term.innerHTML = ""),
      echo: (a) => print(a.join(" ")),
      banner: () =>
        print(
          " _   _      _           _\n| \\ | | ___| |__  _   _| | __ _\n|  \\| |/ _ \\ '_ \\| | | | |/ _` |\n| |\\  |  __/ |_) | |_| | | (_| |\n|_| \\_|\\___|_.__/ \\__,_|_|\\__,_|",
          "term-prompt"
        ),
      neofetch: () =>
        print(
          `nebula-user@nebula\n-----------------\nOS: Nebula OS 1.0 "Aurora"\nKernel: web-quantum 6.2\nShell: nebsh\nDE: Stellar\nCPU: Quantum Core x12\nMemory: 32 GiB\nTheme: ${ctx.store.get("theme", "dark")}`,
          "term-prompt"
        ),
      cd: (a) => {
        const t = a[0];
        if (!t || t === "~") { cwd = "~"; return; }
        const target = t.startsWith("~") ? t : cwd + "/" + t;
        if (fs[target]) cwd = target;
        else print("cd: no such directory: " + t);
      },
      cat: (a) => {
        if (!a[0]) return print("cat: missing file");
        const samples = {
          "readme.txt": "Welcome to Nebula OS — the operating system of the future.",
          "roadmap.md": "# Roadmap\n- [x] Window manager\n- [x] AI assistant\n- [ ] Neural interface",
          "ideas.txt": "Holographic dock, thought-based search, ambient computing.",
        };
        print(samples[a[0]] || "cat: " + a[0] + ": No such file");
      },
      theme: (a) => {
        if (["dark", "light"].includes(a[0])) { ctx.setTheme(a[0]); print("theme set to " + a[0]); }
        else print("usage: theme dark|light");
      },
      open: (a) => {
        if (ctx.launch(a[0])) print("launching " + a[0] + "…");
        else print("open: unknown app: " + a[0]);
      },
    };

    function prompt() {
      const row = document.createElement("div");
      row.className = "term-line term-input-row";
      row.innerHTML = `<span class="term-prompt">${cwd} ▸</span>`;
      const input = document.createElement("input");
      input.className = "term-input";
      input.autofocus = true;
      row.appendChild(input);
      term.appendChild(row);
      input.focus();
      term.scrollTop = term.scrollHeight;

      input.addEventListener("keydown", (e) => {
        if (e.key === "Enter") {
          const raw = input.value.trim();
          const promptText = `${cwd} ▸ ${raw}`;
          row.remove();
          print(promptText, "term-prompt");
          if (raw) {
            history.push(raw); hIdx = history.length;
            const [cmd, ...args] = raw.split(/\s+/);
            if (commands[cmd]) commands[cmd](args);
            else print(`nebsh: command not found: ${cmd}`);
          }
          prompt();
        } else if (e.key === "ArrowUp") {
          if (hIdx > 0) { hIdx--; input.value = history[hIdx]; }
          e.preventDefault();
        } else if (e.key === "ArrowDown") {
          if (hIdx < history.length - 1) { hIdx++; input.value = history[hIdx]; }
          else { hIdx = history.length; input.value = ""; }
          e.preventDefault();
        }
      });
    }

    print("Nebula Shell (nebsh) v1.0 — type 'help' to begin.", "term-prompt");
    prompt();
    body.addEventListener("click", () => {
      const inp = term.querySelector(".term-input");
      if (inp) inp.focus();
    });
  }

  /* ---------------- Files ---------------- */
  function files(body) {
    const tree = {
      Home: [["📁", "Documents"], ["📁", "Downloads"], ["📁", "Pictures"], ["📄", "readme.txt"], ["🎵", "aurora.flac"]],
      Documents: [["📝", "roadmap.md"], ["📄", "ideas.txt"], ["📊", "metrics.csv"]],
      Downloads: [["📦", "nebula-sdk.zip"], ["🖼️", "wallpaper.png"]],
      Pictures: [["🖼️", "nebula.png"], ["🖼️", "aurora.jpg"], ["🖼️", "neo-kyoto.jpg"]],
      Trash: [],
    };
    body.innerHTML = `
      <div class="files">
        <div class="files-side">
          ${Object.keys(tree).map((k, i) => `<div class="${i === 0 ? "active" : ""}" data-dir="${k}">${k}</div>`).join("")}
        </div>
        <div class="files-main"><div class="file-grid"></div></div>
      </div>`;
    const grid = body.querySelector(".file-grid");
    function render(dir) {
      const items = tree[dir] || [];
      grid.innerHTML = items.length
        ? items.map(([e, n]) => `<div class="file-item"><div class="file-emoji">${e}</div><div class="file-name">${n}</div></div>`).join("")
        : `<div style="color:var(--muted);font-size:13px">This folder is empty.</div>`;
    }
    body.querySelectorAll(".files-side div").forEach((d) =>
      d.addEventListener("click", () => {
        body.querySelectorAll(".files-side div").forEach((x) => x.classList.remove("active"));
        d.classList.add("active");
        render(d.dataset.dir);
      })
    );
    render("Home");
  }

  /* ---------------- Settings ---------------- */
  function settings(body, ctx) {
    const theme = ctx.store.get("theme", "dark");
    const wp = ctx.store.get("wallpaper", "0");
    const reduce = ctx.store.get("reduceMotion", "0") === "1";
    const wallpapers = ["aurora", "nebula", "sunset", "ocean", "matrix"];
    body.innerHTML = `
      <div class="settings">
        <div class="set-row">
          <div><h4>Appearance</h4><p>Switch between dark and light mode</p></div>
          <div class="swatches">
            <div class="swatch ${theme === "dark" ? "active" : ""}" data-theme="dark" style="background:#0b1022"></div>
            <div class="swatch ${theme === "light" ? "active" : ""}" data-theme="light" style="background:#e8ecf6"></div>
          </div>
        </div>
        <div class="set-row">
          <div><h4>Wallpaper</h4><p>Choose your desktop background</p></div>
          <div class="wall-grid">
            ${wallpapers.map((w, i) => `<div class="wall ${String(i) === wp ? "active" : ""}" data-wp="${i}" style="background:${ctx.wallCss(i)}"></div>`).join("")}
          </div>
        </div>
        <div class="set-row">
          <div><h4>Reduce motion</h4><p>Calm the animated background</p></div>
          <div class="toggle ${reduce ? "on" : ""}" id="rm-toggle"></div>
        </div>
        <div class="set-row">
          <div><h4>Accent color</h4><p>Personalize the system accent</p></div>
          <div class="swatches">
            ${["#6ee7ff", "#a78bfa", "#34d399", "#fb7185", "#fbbf24"].map((c) => `<div class="swatch" data-accent="${c}" style="background:${c}"></div>`).join("")}
          </div>
        </div>
        <div class="set-row">
          <div><h4>About this system</h4><p>Nebula OS 1.0 "Aurora"</p></div>
          <button class="lock-enter" id="open-about">View</button>
        </div>
      </div>`;
    body.querySelectorAll("[data-theme]").forEach((s) =>
      s.addEventListener("click", () => { ctx.setTheme(s.dataset.theme); ctx.refreshApp("settings"); })
    );
    body.querySelectorAll("[data-wp]").forEach((s) =>
      s.addEventListener("click", () => { ctx.setWallpaper(s.dataset.wp); ctx.refreshApp("settings"); })
    );
    body.querySelectorAll("[data-accent]").forEach((s) =>
      s.addEventListener("click", () => ctx.setAccent(s.dataset.accent))
    );
    body.querySelector("#rm-toggle").addEventListener("click", () => {
      ctx.toggleReduceMotion(); ctx.refreshApp("settings");
    });
    body.querySelector("#open-about").addEventListener("click", () => ctx.launch("about"));
  }

  /* ---------------- Browser ---------------- */
  function browser(body) {
    body.innerHTML = `
      <div style="display:flex;flex-direction:column;height:100%">
        <div style="display:flex;gap:8px;padding:10px;border-bottom:1px solid var(--stroke)">
          <input id="url" value="https://www.wikipedia.org" style="flex:1;padding:8px 12px;border-radius:8px;border:1px solid var(--stroke);background:var(--glass);color:var(--text);outline:none"/>
          <button class="ai-send" id="go">Go</button>
        </div>
        <iframe id="frame" src="https://www.wikipedia.org" style="flex:1;border:none;background:#fff"></iframe>
      </div>`;
    const go = () => {
      let u = body.querySelector("#url").value.trim();
      if (!/^https?:\/\//.test(u)) u = "https://" + u;
      body.querySelector("#frame").src = u;
    };
    body.querySelector("#go").addEventListener("click", go);
    body.querySelector("#url").addEventListener("keydown", (e) => e.key === "Enter" && go());
  }

  /* ---------------- Notes ---------------- */
  function notes(body, ctx) {
    body.innerHTML = `<textarea class="notes-area" placeholder="Write something for the future…"></textarea>`;
    const ta = body.querySelector(".notes-area");
    ta.value = ctx.store.get("notes", "");
    ta.addEventListener("input", () => ctx.store.set("notes", ta.value));
  }

  /* ---------------- Calculator ---------------- */
  function calculator(body) {
    body.innerHTML = `
      <div class="calc">
        <div class="calc-display" id="disp">0</div>
        <div class="calc-grid">
          ${["C", "±", "%", "÷", "7", "8", "9", "×", "4", "5", "6", "−", "1", "2", "3", "+"]
            .map((k) => `<button class="calc-btn ${"÷×−+%".includes(k) ? "op" : ""}" data-k="${k}">${k}</button>`).join("")}
          <button class="calc-btn wide" data-k="0">0</button>
          <button class="calc-btn" data-k=".">.</button>
          <button class="calc-btn eq" data-k="=">=</button>
        </div>
      </div>`;
    const disp = body.querySelector("#disp");
    let expr = "";
    const map = { "÷": "/", "×": "*", "−": "-", "+": "+" };
    body.querySelectorAll(".calc-btn").forEach((b) =>
      b.addEventListener("click", () => {
        const k = b.dataset.k;
        if (k === "C") expr = "";
        else if (k === "=") {
          try { expr = String(Function("return (" + expr.replace(/[^0-9.+\-*/]/g, "") + ")")()); }
          catch { expr = "Error"; }
        } else if (k === "±") expr = expr.startsWith("-") ? expr.slice(1) : "-" + expr;
        else if (k === "%") { try { expr = String(parseFloat(expr) / 100); } catch { /* noop */ } }
        else expr += map[k] || k;
        disp.textContent = expr || "0";
      })
    );
  }

  /* ---------------- AI Assistant ---------------- */
  function assistant(body) {
    body.innerHTML = `
      <div class="ai">
        <div class="ai-log" id="log"></div>
        <div class="ai-input-row">
          <input class="ai-input" id="ai-in" placeholder="Ask Nova anything…"/>
          <button class="ai-send" id="ai-go">Send</button>
        </div>
      </div>`;
    const log = body.querySelector("#log");
    function add(text, who) {
      const m = document.createElement("div");
      m.className = "ai-msg " + who;
      m.textContent = text;
      log.appendChild(m);
      log.scrollTop = log.scrollHeight;
    }
    function reply(q) {
      const s = q.toLowerCase();
      if (/hello|hi|hey/.test(s)) return "Hey! I'm Nova, your Nebula assistant. Ask me about the OS or just chat.";
      if (/time/.test(s)) return "It's " + new Date().toLocaleTimeString() + " right now.";
      if (/date|day/.test(s)) return "Today is " + new Date().toLocaleDateString(undefined, { weekday: "long", year: "numeric", month: "long", day: "numeric" }) + ".";
      if (/your name|who are you/.test(s)) return "I'm Nova — the ambient intelligence woven into Nebula OS.";
      if (/joke/.test(s)) return "Why did the OS go to therapy? It had too many unresolved processes.";
      if (/app|open|launch/.test(s)) return "You can open apps from the dock or the launchpad (the grid icon). Try the Terminal!";
      if (/theme|dark|light/.test(s)) return "Head to Settings to switch themes, wallpapers and the accent color.";
      if (/future/.test(s)) return "The future is ambient, anticipatory, and beautiful — Nebula is a glimpse of it.";
      if (/thank/.test(s)) return "Anytime. ✨";
      return "Interesting. I'm a prototype assistant, but I can chat about Nebula OS, tell the time, crack a joke, or help you find apps.";
    }
    function send() {
      const inp = body.querySelector("#ai-in");
      const q = inp.value.trim();
      if (!q) return;
      add(q, "user");
      inp.value = "";
      setTimeout(() => add(reply(q), "bot"), 350);
    }
    body.querySelector("#ai-go").addEventListener("click", send);
    body.querySelector("#ai-in").addEventListener("keydown", (e) => e.key === "Enter" && send());
    add("Hi, I'm Nova ✨ — your assistant inside Nebula OS. How can I help?", "bot");
  }

  /* ---------------- Music visualizer ---------------- */
  function music(body) {
    body.innerHTML = `
      <div class="music">
        <canvas id="viz"></canvas>
        <div style="text-align:center">
          <div class="music-title">Stellar Drift</div>
          <div class="music-sub">Nebula Sound · Ambient</div>
        </div>
        <div class="music-controls">
          <button class="music-btn">⏮</button>
          <button class="music-btn play" id="play">▶</button>
          <button class="music-btn">⏭</button>
        </div>
      </div>`;
    const canvas = body.querySelector("#viz");
    const ctx2 = canvas.getContext("2d");
    let playing = false, raf, t = 0;
    function resize() { canvas.width = canvas.clientWidth; canvas.height = canvas.clientHeight; }
    function draw() {
      resize();
      ctx2.clearRect(0, 0, canvas.width, canvas.height);
      const bars = 48, w = canvas.width / bars;
      for (let i = 0; i < bars; i++) {
        const h = playing
          ? (Math.sin(t / 8 + i / 2) * 0.5 + 0.5) * (Math.sin(t / 20 + i) * 0.4 + 0.6) * canvas.height
          : canvas.height * 0.08;
        const grad = ctx2.createLinearGradient(0, canvas.height, 0, canvas.height - h);
        grad.addColorStop(0, "#6ee7ff");
        grad.addColorStop(1, "#a78bfa");
        ctx2.fillStyle = grad;
        ctx2.fillRect(i * w + 2, canvas.height - h, w - 4, h);
      }
      t++;
      raf = requestAnimationFrame(draw);
    }
    draw();
    body.querySelector("#play").addEventListener("click", (e) => {
      playing = !playing;
      e.target.textContent = playing ? "⏸" : "▶";
    });
    body._cleanup = () => cancelAnimationFrame(raf);
  }

  /* ---------------- About ---------------- */
  function about(body) {
    body.innerHTML = `
      <div class="about">
        <div style="font-size:54px">◈</div>
        <h2>Nebula OS</h2>
        <p>Version 1.0 "Aurora" · The operating system of the future</p>
        <div class="specs">
          Kernel · web-quantum 6.2<br/>
          Desktop · Stellar Shell<br/>
          Assistant · Nova AI<br/>
          Memory · 32 GiB Quantum RAM<br/>
          Built with · HTML · CSS · JavaScript
        </div>
        <p style="margin-top:16px">A web-based concept by Devin.</p>
      </div>`;
  }

  return [
    { id: "launchpad", name: "Launchpad", icon: "▦", special: "launchpad" },
    { id: "terminal", name: "Terminal", icon: "⌘", mount: terminal, w: 620, h: 400 },
    { id: "files", name: "Files", icon: "📁", mount: files, w: 640, h: 420 },
    { id: "browser", name: "Browser", icon: "🌐", mount: browser, w: 800, h: 540 },
    { id: "notes", name: "Notes", icon: "📝", mount: notes, w: 460, h: 420 },
    { id: "calculator", name: "Calculator", icon: "🧮", mount: calculator, w: 300, h: 440 },
    { id: "assistant", name: "Nova AI", icon: "✨", mount: assistant, w: 440, h: 520 },
    { id: "music", name: "Music", icon: "🎵", mount: music, w: 420, h: 380 },
    { id: "settings", name: "Settings", icon: "⚙", mount: settings, w: 560, h: 480 },
    { id: "about", name: "About", icon: "◈", mount: about, w: 420, h: 420 },
  ];
})();
