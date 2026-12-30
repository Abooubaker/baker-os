"""Exercise the installer callbacks without touching devices or running pacman."""
import hashlib
from pathlib import Path
import runpy
import sys
import tempfile
from types import ModuleType, SimpleNamespace
from unittest import TestCase, main
from unittest.mock import Mock

phases = ModuleType('testinstaller.phases_impl')
phases._join_target_keyring_init = Mock()
phases._run_target_setup_command = Mock()
sys.modules[phases.__name__] = phases
callbacks = runpy.run_path(str(Path(__file__).with_name('baker.py')), run_name='testinstaller.baker')
verify, install = callbacks['verify'], callbacks['install']


class Installer(TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.ctx = SimpleNamespace(target=root, username='owner', state={}, defer_provisioning=False)
        (root / 'var/lib').mkdir(parents=True)
        self.pkg = root / 'baker-desktop-test.pkg.tar.zst'
        self.pkg.write_bytes(b'package')
        manifest = root / 'list'
        manifest.write_text(hashlib.sha256(self.pkg.read_bytes()).hexdigest() + '  ' + self.pkg.name)
        verify.__globals__.update(MEDIA=root, MANIFEST=manifest)
        phases._run_target_setup_command.reset_mock()

    def test_install(self):
        verify(self.ctx)
        install(self.ctx)
        package, profile = phases._run_target_setup_command.call_args_list
        self.assertEqual(package.args[1][:2], ['pacman', '-U'])
        self.assertEqual(profile.kwargs, {'user': 'owner'})
        self.assertEqual(profile.args[1][-1], '--offline')
        self.assertFalse(list((self.ctx.target / 'var/lib').iterdir()))

    def test_bad_medium(self):
        self.pkg.write_bytes(b'corrupt')
        with self.assertRaises(RuntimeError):
            verify(self.ctx)
        self.assertEqual(self.ctx.state, {})

    def test_swapped_medium(self):
        verify(self.ctx)
        self.pkg.write_bytes(b'corrupt')
        with self.assertRaises(RuntimeError):
            install(self.ctx)
        phases._run_target_setup_command.assert_not_called()
        self.assertFalse(list((self.ctx.target / 'var/lib').iterdir()))

    def test_owner_required(self):
        self.ctx.defer_provisioning = True
        with self.assertRaises(RuntimeError):
            verify(self.ctx)


if __name__ == '__main__':
    main()
