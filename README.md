# Nebula OS

A web-based **"operating system of the future"** — a desktop environment that runs entirely in the browser. No build step, no dependencies, just open it.

![Nebula OS](docs/desktop.png)

## Features

- **Boot + lock sequence** — animated kernel boot, then a glassy lock screen with live clock.
- **Window manager** — draggable, resizable, minimizable, maximizable windows with focus + z-ordering.
- **Dock + Launchpad** — macOS-style magnifying dock and a searchable full-screen app grid (`Ctrl/Cmd + Space`).
- **Apps**
  - **Terminal** — a working shell (`nebsh`) with `ls`, `cd`, `cat`, `neofetch`, `theme`, `open`, history, and more.
  - **Files** — a faux file browser with folders and items.
  - **Browser** — a real embedded web view.
  - **Notes** — autosaving notepad (localStorage).
  - **Calculator** — fully functional.
  - **Nova AI** — a chat assistant.
  - **Music** — an animated audio visualizer.
  - **Settings** — theme (dark/light), wallpaper, accent color, reduce-motion — all persisted.
  - **About** — system info.
- **Animated starfield** background and live status widgets (clock, weather, CPU, battery).

## Run

```bash
node server.js        # serves on http://localhost:4173
# or any static server, or just open index.html
```

Then open the printed URL in a browser.

## Tech

Plain HTML + CSS + JavaScript. No frameworks, no build tools. State persists via `localStorage`.

## Structure

| File | Purpose |
|------|---------|
| `index.html` | Markup for boot, lock, desktop shell |
| `styles.css` | All styling + theming variables |
| `apps.js` | Each application's UI and logic |
| `os.js` | Boot, window manager, dock, launchpad, theming |
| `server.js` | Tiny zero-dependency static server |
