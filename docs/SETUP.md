# Development Setup (WSL2 + Ubuntu 24.04) — every team member does this once

1. **Admin PowerShell** (Start → "PowerShell" → right-click → *Run as administrator*):
   `wsl --install -d Ubuntu-24.04` → **reboot**.
2. Ubuntu opens after reboot (or Start → "Ubuntu 24.04"): create a lowercase username + password.
3. **Normal PowerShell:** `wsl -l -v` → `Ubuntu-24.04  Running  2` (VERSION must be 2).
4. **Ubuntu terminal:** `sudo apt update && sudo apt upgrade -y`
   then `sudo apt install -y build-essential gdb valgrind pkg-config libgtk-3-dev`
   (`git --version`; only if missing: `sudo apt install -y git`).
5. Verify: `gcc --version`, `make --version`, `gdb --version`, `valgrind --version`,
   `pkg-config --modversion gtk+-3.0`, `echo $WAYLAND_DISPLAY $DISPLAY`.
6. Smoke tests in `~/smoketest` (C17 + ASan/UBSan, then a GTK 3 window).
7. VS Code: `code --install-extension ms-vscode-remote.remote-wsl` (normal PowerShell), then in Ubuntu
   `cd ~/bytetable && code .`. Install the C/C++ (and Claude Code) extensions **in WSL** when VS Code asks.

## Where the project lives: `~/bytetable` (Linux filesystem)
- Much faster `make`/`git` than `/mnt/d/...` (Windows drives are accessed through a slow bridge).
- Real Linux permissions: our EACCES test (`chmod 000`) does not work on `/mnt/d` by default.
- Correct LF endings and executable bits; no Windows tools rewriting files.
- From Windows Explorer: `\\wsl$\Ubuntu-24.04\home\<user>\bytetable`.
- The distro lives inside a virtual disk on C:. **GitHub is the backup: push regularly.**
  Never run `wsl --unregister Ubuntu-24.04` (it deletes everything).
