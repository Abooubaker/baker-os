"""Stage a complete profile before updating any user files."""
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HOME = Path.home()
ROOT = Path(__file__).resolve().parent
MIME = {
    'org.kde.dolphin': ['inode/directory'],
    'org.kde.ark': ['application/zip', 'application/x-7z-compressed', 'application/x-tar'],
    'org.kde.gwenview': ['image/jpeg', 'image/png', 'image/webp', 'image/gif'],
    'mpv': ['video/mp4', 'video/webm', 'audio/mpeg'],
    'org.kde.ghostwriter': ['text/markdown', 'text/x-markdown'],
}


def run(*args):
    subprocess.run(args, check=True)


def copy_atomic(src, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as work:
        temp = Path(work) / 'new'
        shutil.copy2(src, temp)
        os.replace(temp, dest)


def prepare(stage):
    run('/bin/bash', ROOT/'baker-profile', '--stage', stage)
    for name in ['bindings.lua', 'looknfeel.lua']:
        path = Path('.config/hypr')/name
        old = HOME/path
        if old.is_file():
            text = old.read_text()
            for block in (stage/path).read_text().strip().split('\n\n'):
                if block.splitlines()[0] not in text.splitlines():
                    text += '\n\n' + block + '\n'
            (stage/path).write_text(text)
    path = Path('.config/omarchy/shell.json')
    if (HOME/path).exists():
        old = json.loads((HOME/path).read_text())
        layout = json.loads((stage/path).read_text())
        old.update(bar=layout['bar'], dock=layout['dock'])
        old['plugins'] = [p for p in old.get('plugins',[]) if p.get('id') not in
                          ('baker.dock','omarchy.dock')] + layout['plugins']
        old['disabledPlugins'] = sorted((set(old.get('disabledPlugins',[])) -
                                         {'baker.dock'}) | {'omarchy.dock'})
        (stage/path).write_text(json.dumps(old, indent=2)+'\n')
    plugin = HOME/'.config/omarchy/plugins/baker.dock'
    if plugin.exists() and any(plugin.iterdir()):
        data = json.loads((plugin/'manifest.json').read_text())
        if data.get('id') != 'baker.dock' or data.get('omarchy',{}).get('clonedFrom') != 'omarchy.dock':
            raise SystemExit('Existing baker.dock is not a Baker-managed plugin.')
    files = [p.relative_to(stage) for p in stage.rglob('*') if p.is_file()]
    for path in files:
        dst = HOME/path
        if dst.is_symlink() or (dst.exists() and not dst.is_file()):
            raise SystemExit(f'Cannot replace {dst}')
        if path.is_relative_to('.config/omarchy/themes/baker') and dst.exists():
            if dst.read_bytes() != (stage/path).read_bytes():
                raise SystemExit(f'Preserving customized theme at {dst}')
    return files


def apply(stage, offline=False):
    files = prepare(stage)
    if offline:
        toggle = Path('.local/state/omarchy/toggles/hypr/window-glassy.lua')
        copy_atomic(Path(os.environ['OMARCHY_PATH']) / 'default/hypr/toggles/window-glassy.lua',
                    stage / toggle)
        files.append(toggle)
    mime_files = [Path('.config/mimeapps.list'), Path('.local/share/applications/mimeapps.list')]
    mime_files += [Path('.config')/(name.lower()+'-mimeapps.list')
                   for name in os.getenv('XDG_CURRENT_DESKTOP','Hyprland').split(':')
                   if name.isalnum()]
    tracked = files + mime_files
    backup = Path(tempfile.mkdtemp(prefix='baker-backup.', dir=HOME))
    print('Backup:', backup, flush=True)
    for path in tracked:
        dst = HOME/path
        if dst.is_symlink():
            raise SystemExit(f'Cannot safely update {dst}')
        if dst.is_file():
            copy_atomic(dst, backup/path)
    changed = []
    created = {p for path in files for p in (HOME/path).parents if not p.exists()}
    try:
        for path in files:
            if (HOME/path).exists() and (HOME/path).read_bytes() == (stage/path).read_bytes():
                continue
            copy_atomic(stage/path, HOME/path)
            changed.append(path)
        changed.extend(mime_files)
        for app, types in MIME.items():
            run('xdg-mime', 'default', app+'.desktop', *types)
        run('omarchy-theme-set', 'baker')
        if offline:
            run('/bin/bash', ROOT/'80-baker-colors')
        else:
            run('omarchy-hyprland-window-transparency', 'glassy')
    except (OSError, subprocess.CalledProcessError, KeyboardInterrupt):
        print('Restoring desktop files and file associations. External theme changes may remain.')
        for path in reversed(changed):
            if (backup/path).is_file():
                copy_atomic(backup/path, HOME/path)
            else:
                (HOME/path).unlink(missing_ok=True)
        for folder in sorted(created, key=lambda p: len(p.parts), reverse=True):
            if folder.is_dir() and not any(folder.iterdir()):
                folder.rmdir()
        raise
    print('Baker profile applied. Sign out and back in to load the new shell.')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        lock = os.open(HOME, os.O_RDONLY | os.O_DIRECTORY)
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if sys.argv[1:] == ['--preflight']:
            prepare(Path(work)/'stage')
            print('Baker desktop profile compatibility check passed.')
        elif sys.argv[1:] == ['--offline'] and os.geteuid() != 0:
            apply(Path(work)/'stage', offline=True)
        elif len(sys.argv) == 1:
            apply(Path(work)/'stage')
        else:
            raise SystemExit('Unknown option')
