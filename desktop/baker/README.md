# Baker OS 0.3

A local Omarchy fork for an engineering workstation. The desktop runs on Arch Linux. The freestanding Baker OS kernel is a separate research project. This tree has two deliverables.

- The fork changes new-install package lists, user provisioning, file associations, shell defaults, shortcuts, themes and game launchers. Building a distribution image also requires the upstream packaging and ISO projects. Include the Baker package in that image for the calculator and palette utility.
- The x86-64 Arch package adds the calculator, palette generator, web styles and an opt-in profile for an existing Omarchy 4 desktop. It uses the installed shell. It does not replace system Omarchy files or uninstall software.

## Fast installation on existing Omarchy systems

Use a trusted copy of `baker-install.run` on x86-64 Omarchy 4. Run as your regular desktop user. The installer includes a precompiled calculator and profile. Only missing dependencies need downloading. No compiler, npm install or source checkout is needed on the target machine.

```bash
./baker-install.run --plan
./baker-install.run --cache
./baker-install.run --install
```

The first command previews the transaction and stages the profile in a temporary directory. The second is optional and warms the pacman cache ahead of time. The third asks before installing packages and applying settings. Sign out and back in afterward. The default action is the preview. `--verify` checks for payload corruption, without authenticating the source.

To build from source, run `make desktop-installer` from the Baker OS root on an Omarchy development machine with the tools below, npm and the Qt 6 development tools. The result is `build/baker-install.run`. The installer does not partition disks, install a bootloader or provide a live ISO.

## Try the build without installing

For the following commands, start in the `desktop` directory.

```bash
baker/calc/build/bakercalc
baker/baker-palette themes/baker/backgrounds/1-lain.webp
baker/check
```

The check extracts the local package into a temporary directory, stages the profile, checks the MIME-independent shell settings and exercises the engine. Running the palette tool with an image prints suggested colors. No theme is applied unless you request it.

## Manual package installation

```bash
sudo pacman -U baker/baker-desktop-0.3.0-1-x86_64.pkg.tar.zst
baker-profile --stage "$HOME/baker-preview"
```

The preview directory must not already exist. Inspect its hidden directories. Run `baker-profile --apply` as your desktop user only when ready. This replaces the bar and dock layout, keeps unrelated plugins and idle settings, adds keybindings, hides inherited launchers, changes file associations and applies the theme and glass mode. It prints a backup directory for existing affected files. Sign out and back in. Omarchy's theme command may regenerate additional app settings. A failed profile application restores the managed files and MIME defaults. Pacman packages remain installed. Theme changes made by other processes may remain. The backup covers existing files, so manually copying it back later does not remove new files.

To benchmark local package installation, run `baker/bench-install baker/baker-desktop-0.3.0-1-x86_64.pkg.tar.zst`. This uses fakeroot and five disposable pacman roots, skips dependency resolution and package scripts, and separately times profile staging. It does not measure network time, live desktop activation or a full OS installation.

The package leaves Docker daemon and group permissions alone. The Docker shortcut uses Omarchy's authorization helper. Yazi is the terminal file manager and Dolphin is the graphical one. LibreOffice, DiskTree and btop++ remain available.

| Shortcut | Action |
| --- | --- |
| Super + Space | Open or close the dock app grid |
| Super + Alt + Space | Desktop menu |
| Super + Shift + F | Dolphin |
| Super + Shift + Y | Yazi |
| Super + Shift + D | Lazydocker |
| Super + Shift + W | Ghostwriter |
| Super + Shift + Q or Calculator | Baker Calc |
| Super + Alt + P | Pick wallpaper and edit colors |

The top bar and bottom glass dock stay visible on normal workspaces. The dock shows pinned and running apps without a Start button. Press Super + Space, type to search, navigate with arrows and press Enter to launch. Esc clears the filter or closes the grid. The dock strip takes no pointer input. Maximized and fullscreen windows can hide it. The profile uses a local clone of the installed dock plugin. Reapply the profile to regenerate that clone after upstream dock changes.

The taskbar remains interactive. RAM is computed every two seconds from Linux MemTotal and MemAvailable. Click it to launch or focus btop. Hyprland rounds shell surfaces to 14 pixels. Individual app menus may use their own decorations. The supplied wallpaper is preserved at 1080 × 607. Check rights before redistributing it.

## App colors

Omarchy generates VS Code, VSCodium, terminal ANSI, Foot, Kitty, Alacritty, Ghostty, Chromium, Qt, Neovim and btop palettes. The generated VS Code theme is called Omarchy. Its colors come from the active Baker palette. Keep Omarchy theme syncing enabled in each editor.

The Baker theme hook adds a KDE color scheme for Dolphin and Ghostwriter, GTK 3/4 named colors, a Yazi flavor, transparent btop defaults and an Arduino IDE 2 theme extension. The extension is written to `~/.arduinoIDE/plugins/baker-theme.vsix`. Quit and reopen Arduino after changing themes. Choose Baker in its theme preferences if necessary. Other applications may need a restart too.

Existing nonempty Yazi themes, custom Alacritty import tables, linked files and non-JSON Arduino settings can require manual selection. The hook stores first copies of files it edits under `~/.local/state/baker/originals`. It cannot force colors on applications that draw their own interface, sandboxed applications without access to the theme files, or site content. Glass opacity is separate from app colors.

## Personalize

```bash
baker-palette ~/Pictures/wallpaper.jpg --set 'accent=#cba6f7' --apply
baker-palette ~/Pictures/wallpaper.jpg --moodle learn.university.edu --export ~/baker-colors
```

With no arguments the picker asks for a path, shows swatches and accepts individual edits before confirmation. Blank input finishes editing. Use --stock for the original Catppuccin palette. The generated browser and firefox folders use the exported colors. An explicit Moodle host is needed for campus-specific domains. Do not add unrelated domains.

For Chrome and Chromium, enable developer mode on the extensions page and load the unpacked directory `/usr/share/baker/web` or your exported `browser` directory. For Firefox, use about:debugging to try the web manifest and the separate `/usr/share/baker/firefox/manifest.json` theme temporarily. Persistent Firefox extension deployment requires signing. Reload extensions and tabs after palette changes. No site credentials or page data are collected. The CSS targets YouTube, Instagram, Facebook, X/Twitter, GitHub and Moodle. Site redesigns and browser restrictions may limit coverage. The Omarchy theme pipeline supplies the Chromium color, while the web extension styles page surfaces.

## Calculator

Select one of 12 modes with the arrow keys and Enter. Esc or Home returns to the grid. F1 opens editable examples for that mode. Use arrows and Enter to insert one, then Enter or EXE to compute. F2 switches degrees, radians and gradians. F3 cycles decimal, fraction, scientific and engineering output. Evaluate again after changing a setting. Up and Down recall previous expressions. Use A=42 to store a value, then A or Ans to recall it.

The Qt Quick interface uses a local Node worker with mathjs and jStat. It works offline after installation. A five-second timeout resets stalled calculations. The spreadsheet accepts cell assignments, not a graphical grid. The integral uses composite Simpson quadrature and the solver uses a numerical derivative. Check convergence and conditioning independently. This is an original scientific calculator with a CW-style home menu. It does not emulate the hardware, textbook expression layout, every submenu or every calculation feature.

## Rebuild

Install Arch base-devel, cmake, Qt 6 base/declarative/SVG, nodejs, npm, Python Pillow, jq and desktop-file-utils. Run as an ordinary user.

```bash
cd baker/calc
npm ci --ignore-scripts
bin/test
node tests/math.cjs
cd ..
makepkg --force --clean
cd ..
baker/check
```

The local PKGBUILD uses the adjacent source tree. On a build machine without the desktop runtime dependencies installed, makepkg --nodeps skips their build-time check. Pacman still resolves package dependencies at installation.
