"""Extra phases for the pinned Omarchy installer, loaded from the live overlay."""
from pathlib import Path
import hashlib
import shutil
import tempfile

from .phases_impl import _join_target_keyring_init, _run_target_setup_command

MEDIA = Path('/run/archiso/bootmnt/baker')
MANIFEST = Path("/etc/baker.sha256")


def verify(ctx):
    if ctx.defer_provisioning:
        raise RuntimeError("Baker OS requires creating the owner during installation.")
    packages = {}
    for line in MANIFEST.read_text().splitlines():
        digest, name = line.split()
        if Path(name).name != name or not name.endswith('.pkg.tar.zst'):
            raise RuntimeError("Invalid Baker package name")
        with (MEDIA / name).open('rb') as src:
            if hashlib.file_digest(src, 'sha256').hexdigest() != digest:
                raise RuntimeError(f"Damaged Baker installation media ({name})")
        packages[name] = digest
    if not any(name.startswith('baker-desktop-') for name in packages):
        raise RuntimeError("Missing Baker desktop")
    ctx.state['baker_packages'] = packages


def install(ctx):
    _join_target_keyring_init(ctx)
    with tempfile.TemporaryDirectory(dir=ctx.target / 'var/lib', prefix='baker-') as work:
        args = []
        for name, digest in ctx.state['baker_packages'].items():
            dest = Path(work) / name
            shutil.copyfile(MEDIA / name, dest)
            with dest.open('rb') as src:
                if hashlib.file_digest(src, 'sha256').hexdigest() != digest:
                    raise RuntimeError(f"Damaged package copy ({name})")
            args.append('/' + str(dest.relative_to(ctx.target)))
        _run_target_setup_command(ctx, ['pacman', '-U', '--needed', '--noconfirm', *args])
    _run_target_setup_command(ctx, [
        'env', 'PATH=/usr/share/omarchy/bin:/usr/bin', 'XDG_CURRENT_DESKTOP=Hyprland',
        'OMARCHY_THEME_HEADLESS=1', 'OMARCHY_THEME_OFFLINE=1',
        '/usr/bin/python', '/usr/share/baker/apply-profile.py', '--offline',
    ], user=ctx.username)
