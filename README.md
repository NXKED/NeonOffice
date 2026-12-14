<h1 align="center">Taskbar Neon Office</h1>

<p align="center">
  <b>Your Claude Code agents as a tiny cyberpunk office in the Windows 11 taskbar.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Windows-11-22E6FF" alt="Windows 11">
  <img src="https://img.shields.io/badge/works_with-Claude_Code-FF3FA4" alt="Works with Claude Code">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-53FF9A" alt="MIT license"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a> • <a href="#settings">Settings</a> • <a href="#privacy">Privacy</a> • <a href="#troubleshooting">Troubleshooting</a> • <a href="README.de.md">Deutsch</a>
</p>

<p align="center">
  <img src="docs/medium.gif" alt="The office in medium size: agents at their desks, one of them asks for permission, another one walks to the break room">
</p>

Every project is a room and every agent is a character. They type while editing, read while searching, flash when they need you and walk to the break room when they are done. You see all of it at a glance, without switching windows.


To visualize the Claude Usage / Limits without the rooms [HERE](https://github.com/NXKED/NeonLimit)

## Features

- **Live status:** see whether each agent is working, reading, waiting for you or done
- **Subagents:** they appear as their own characters next to the agent that started them
- **Permission alerts:** the room flashes orange when an agent needs an answer, with an optional sound
- **Usage limits:** your 5-hour and 7-day Claude limits with time until reset
- **Context bar:** how much context each agent has left
- **Jump to the agent:** click a character to bring its window to the front
- **Three sizes:** from about two taskbar icons to wide rooms with status text
- **Pets:** a cat, a dog or one of three mini bots
- **Light:** a single EXE, no installer, no admin rights, English and German

<p align="center">
  <img src="docs/cast.gif" alt="All twelve characters and the five pets">
</p>

## Three sizes

**Small** is a close-up that fits almost anywhere.

<img src="docs/small.gif" alt="Small size">

**Medium** shows whole rooms with desks, decoration and a break room.

<img src="docs/medium.gif" alt="Medium size">

**Large** adds screens and a panel with each agent's task and status.

<img src="docs/large.gif" alt="Large size">

Middle-click the office to switch. If space runs out, it uses a smaller size by itself.

## Reading the visor

| | Visor | Meaning |
|---|---|---|
| <img src="docs/visor_working.png" width="48" alt=""> | Cyan | Working |
| <img src="docs/visor_reading.png" width="48" alt=""> | Violet | Reading or searching |
| <img src="docs/visor_waiting.png" width="48" alt=""> | Blinking orange | Needs your permission or an answer |
| <img src="docs/visor_done.png" width="48" alt=""> | Green | Done, waiting for you |
| <img src="docs/visor_break.png" width="48" alt=""> | Dark | Taking a break |

Hover over a room for details:

| A room | Usage limits |
|---|---|
| <img src="docs/card_room.png" width="310" alt="Info card of a room with two agents"> | <img src="docs/card_usage.png" width="310" alt="Info card with the usage limits"> |

## Requirements

- Windows 11, 64-bit
- [Claude Code](https://claude.com/claude-code), in the terminal or the desktop app

## Getting started

1. Download `NeonOffice.exe` from the **Releases** section of this repository.
2. Put it in a permanent folder you can write to, for example `C:\Tools\NeonOffice`. Settings are stored next to it.
3. Start it. Running agents appear on their own.
4. Recommended: right-click the office and choose **Set up Claude hooks…** so it reacts instantly.

The EXE is not signed, so Windows may show a warning on first start. You can also [build it yourself](#build-from-source).

To start it with Windows, press `Win + R`, enter `shell:startup` and put a shortcut to the EXE there.

> **Before you move or delete the EXE**, choose **Remove Claude hooks…** in the menu. Otherwise Claude Code keeps calling a file that no longer exists.

To try it without any agents running:

```powershell
.\NeonOffice.exe --demo
```

## Controls

| Action | Result |
|---|---|
| Left click on a room | Bring the agent's window to the front |
| Left click on the limits | Refresh them |
| Middle click | Switch size |
| Right click | Menu |
| Ctrl + drag | Move the office |
| Mouse wheel | Scroll when not all rooms fit |

## Settings

The most common settings are in the right-click menu. The rest is in `NeonOffice.ini`, and changes apply as soon as you save the file.

**A compact office next to the system tray, with a drone:**

```ini
size=small
anchor=before_tray
pet=drone
```

**Large rooms with a sound when an agent needs you:**

```ini
size=large
soundAsk=1
```

**Hide a private project and the usage limits:**

```ini
exclude=my-secret-project
usage=0
```

| Setting | Values |
|---|---|
| `size` | `small`, `medium`, `large` |
| `anchor` | `after_left`, `left_edge`, `before_start`, `after_apps`, `before_tray` |
| `pet` | `none`, `cat`, `dog`, `drone`, `wheel`, `spider`, `all` |
| `grouping` | `project` or `agent`: one room per project or per agent |
| `seatSeconds` | How long free desks and empty rooms stay, default `120` |
| `language` | `auto`, `de`, `en` |
| `usageMinutes` | How often the limits are refreshed, `0` = never |
| `wallColor`, `floorColor` | `auto` or a hex color such as `28344B` |

## How it works

- **Sessions:** Claude Code lists running sessions below `~/.claude`. The office reads that list and the session transcripts.
- **Hooks (optional):** Claude Code calls `NeonOffice.exe --hook` for events such as a tool call or a permission request. That call passes the event to the running office and ends right away.
- **Usage limits:** the office runs Claude Code's own command `claude -p /usage` every few minutes and reads the result from `~/.claude.json`.
- **Taskbar:** the office is a separate window above the taskbar. It does not modify Explorer, and it uses free space instead of pushing icons aside.

## Privacy

- The office sends nothing to the internet itself and does not read your credentials.
- For the usage limits, Claude Code contacts Anthropic. The query used no tokens when tested.
- Hooks pass on only session details, the project folder, tool name, file name, command and description, never prompts or file contents. They stay on your PC.
- Setting up the hooks changes `~/.claude/settings.json`. The office asks first and makes a backup.

## Build from source

You only need this if you want to change the program. You need [Python 3](https://www.python.org) and [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), a free C++ compiler:

```powershell
winget install MartinStorsjo.LLVM-MinGW.UCRT
```

Open a new terminal in the project folder, then run:

```powershell
pip install pillow
python build.py
```

The result is `dist\NeonOffice.exe`.

| Path | Content |
|---|---|
| `src/` | C++ source, comments in German |
| `art.py` | Draws every sprite from code |
| `settings.py` | All settings in both languages |
| `docs/make_images.py` | Renders the images on this page |
| `test_install.py` | Tests the hook setup in throwaway folders |

## Troubleshooting

- **The office does not appear:** there may be no free space. Choose another **Position** in the menu or set `size=small`. It also hides while an app is in fullscreen.
- **An agent reacts late:** set up the hooks, then restart running Claude sessions.
- **The limits are gray:** the values are outdated. Click them to refresh.
- **Claude Code reports a hook error:** the EXE was probably moved. Start it and choose **Repair Claude hooks…**.

## License

[MIT](LICENSE) © 2026 NXKED

All artwork was drawn for this project.

This is an unofficial project and is not affiliated with or endorsed by Anthropic.
