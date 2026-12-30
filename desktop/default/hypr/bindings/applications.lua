

-- Essential application bindings.
o.bind("SUPER + RETURN", "Terminal", o.launch_terminal())
o.bind("SUPER + SHIFT + RETURN", "Browser", { omarchy = "browser" })
o.bind("SUPER + SHIFT + F", "File manager", { omarchy = "files" })
o.bind("SUPER + ALT + SHIFT + F", "File manager (cwd)", { omarchy = "files-cwd" })
o.bind("SUPER + SHIFT + B", "Browser", { omarchy = "browser" })
o.bind("SUPER + SHIFT + ALT + B", "Browser (private)", { omarchy = "browser --private" })
o.bind("SUPER + SHIFT + N", "Editor", { omarchy = "editor" })

o.bind("SUPER + SHIFT + Q", "Baker Calc", "bakercalc")
o.bind("XF86Calculator", "Baker Calc", "bakercalc")
o.bind("SUPER + SHIFT + W", "Markdown", { launch = "ghostwriter" })
o.bind("SUPER + SHIFT + Y", "Yazi", { tui = "yazi" })
o.bind("SUPER + SHIFT + D", "Docker", { tui = "omarchy-launch-docker-tui" })
o.bind("SUPER + ALT + P", "Wallpaper palette", { tui = "baker-palette" })
o.bind("SUPER + ALT + RETURN", "Tmux", { omarchy = "terminal-tmux" })
