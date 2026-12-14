"""Offline contract tests for Windows candidate staging."""
import io
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import package_candidate as pkg

REPO = 'test/project'
SHA = 'a'*40


def fixture():
    stream = io.BytesIO()
    with ZipFile(stream, 'w') as z:
        root = 'build/' + pkg.BUNDLE
        for name in pkg.LICENSES:
            z.writestr(root + pkg.RES + name, 'license')
        z.writestr(root + pkg.RES + 'moduleinfo.json', json.dumps({
            'Name': 'P6 Core', 'Version': '0.20.0', 'Classes': [{
                'Category': 'Audio Module Class', 'CID': 'ABCDEF019182FAEB5036436F50366372',
                'Sub Categories': ['Instrument', 'Synth']}]}))
        z.writestr(root + pkg.BIN, b'MZ' + bytes(58) + bytes([64,0,0,0]) +
                   b'PE\0\0\x64\x86 prophecy-native-bridge prophecy-glass-panel prophecyHostState')
    return stream.getvalue()


class Candidate(unittest.TestCase):
    def setUp(self):
        self.tmp = TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.out = Path(self.tmp.name)
        self.raw = fixture()
        self.head = SHA
        self.run = dict(id=42, head_sha=SHA, head_branch='main', event='push', status='completed',
                        conclusion='success', repository=dict(full_name=REPO))
        self.web = dict(self.run, id=43)
        self.items = [dict(name=pkg.ARTIFACT, id=99, expired=False,
                           digest='sha256:' + pkg.digest(self.raw))]

    def api(self, path):
        if path.startswith('actions/workflows/'):
            return json.dumps(dict(workflow_runs=[self.web if 'webview' in path else self.run]))
        if path == 'actions/runs/43/artifacts?per_page=100':
            return json.dumps(dict(artifacts=self.items))
        if path == 'actions/artifacts/99/zip':
            return self.raw
        if path == 'git/ref/heads/main':
            return json.dumps(dict(object=dict(sha=self.head)))
        self.fail(path)

    def check(self):
        pkg.stage(REPO, SHA, self.api, self.out)
        target = next(self.out.glob('*.zip'))
        self.assertEqual(pkg.bundle(target.read_bytes()), pkg.bundle(self.raw))
        with ZipFile(target) as z:
            self.assertTrue(all(n.startswith(pkg.BUNDLE) for n in z.namelist()))
        for line in (self.out/'SHA256SUMS').read_text().splitlines():
            checksum, name = line.split('  ')
            self.assertEqual(pkg.digest((self.out/name).read_bytes()), checksum)

    def test_bundle(self):
        self.check()

    def test_block(self):
        for obj, key, bad in [(self.web,'head_sha','b'*40), (self.run,'conclusion','failure'),
                              (self.web,'status','in_progress'), (self.run,'head_branch','alpha'),
                              (self.items[0],'expired',True), (self.items[0],'digest','wrong')]:
            with self.subTest(key=key):
                old = obj[key]
                obj[key] = bad
                with self.assertRaises(ValueError):
                    self.check()
                obj[key] = old
        self.head = 'b'*40
        with self.assertRaises(ValueError):
            self.check()
        self.assertFalse(list(self.out.iterdir()))


if __name__ == '__main__':
    unittest.main()
