"""Insert Baker phases without replacing upstream disk checks or boot validation."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
for marker, addition in (
    ('from .context import InstallContext', 'from . import baker'),
    ('        ("Preparing live environment",', '        ("Checking Baker OS packages", baker.verify),'),
    ('        ("Validating boot setup",', '        ("Installing Baker desktop", baker.install),'),
):
    if source.count(marker) != 1:
        raise SystemExit(f'Unexpected upstream phase layout at {marker}')
    source = source.replace(marker, addition + '\n' + marker)
compile(source, sys.argv[2], 'exec')
Path(sys.argv[2]).write_text(source)
