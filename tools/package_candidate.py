"""Stage a Windows candidate from two green main runs. Never publish a release."""
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ARTIFACT = 'ProphecY-v3-WebView2-Windows-VST3'
BUNDLE = 'P6 Core.vst3/'
RES = 'Contents/Resources/'
BIN = 'Contents/x86_64-win/P6 Core.vst3'
LICENSES = {'GenerativeMIDI-LICENSE.txt', 'DSPark-LICENSE.txt', 'DaisySP-LICENSE.txt',
            'OFL-Michroma.txt', 'OFL-NotoSans.txt', 'setBfree-GPL.txt', 'THIRD_PARTY_NOTICES.md'}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def bundle(raw):
    files = {}
    with ZipFile(io.BytesIO(raw)) as archive:
        for item in archive.infolist():
            if item.is_dir():
                continue
            name = item.filename
            require(name.count(BUNDLE) == 1 and ('/' + BUNDLE) in '/' + name,
                    'Unexpected artifact path')
            path = name.split(BUNDLE)[1]
            require(path == BIN or re.fullmatch(r'Contents/Resources/[A-Za-z0-9_.-]+', path),
                    'Unexpected bundle member')
            require(path not in files and path not in (RES+'.', RES+'..'), 'Duplicate or unsafe path')
            files[path] = archive.read(item)
    for license_name in LICENSES:
        require(files.get(RES + license_name), 'Missing ' + license_name)
    info = json.loads(files[RES + 'moduleinfo.json'])
    require(info['Name'] == 'P6 Core' and info['Version'] == '0.20.0', 'Wrong product/version')
    require(any(c['Category'] == 'Audio Module Class' and
                c['CID'] == 'ABCDEF019182FAEB5036436F50366372' and
                {'Synth', 'Instrument'} <= set(c['Sub Categories']) for c in info['Classes']),
            'Unexpected instrument class')
    binary = files[BIN]
    pe = int.from_bytes(binary[60:64], 'little')
    require(binary.startswith(b'MZ') and binary[pe:pe+6] == b'PE\0\0\x64\x86', 'Not Windows x64')
    require(all(x in binary for x in (b'prophecy-native-bridge', b'prophecy-glass-panel',
                                      b'prophecyHostState')), 'Missing WebView editor')
    return files


def stage(repo, sha, api, out):
    require(re.fullmatch('[a-f0-9]{40}', sha), 'Expected full commit SHA')
    runs = {}
    for workflow in ('plugin-ci.yml', 'webview-v3-ci.yml'):
        path = f'actions/workflows/{workflow}/runs?branch=main&event=push&head_sha={sha}'
        choices = json.loads(api(path))['workflow_runs']
        require(choices, 'No run for ' + workflow)
        run = max(choices, key=lambda r: r['id'])
        require(run['head_sha'] == sha and run['head_branch'] == 'main' and run['event'] == 'push'
                and run['status'] == 'completed' and run['conclusion'] == 'success'
                and run['repository']['full_name'] == repo, 'Unverified run for ' + workflow)
        runs[workflow] = run['id']
    web = runs['webview-v3-ci.yml']
    artifacts = json.loads(api(f'actions/runs/{web}/artifacts?per_page=100'))['artifacts']
    matches = [a for a in artifacts if a['name'] == ARTIFACT and not a['expired']]
    require(len(matches) == 1, 'Expected exactly one active WebView artifact')
    item = matches[0]
    raw = api(f"actions/artifacts/{item['id']}/zip")
    require(item.get('digest') == 'sha256:' + digest(raw), 'Artifact SHA-256 mismatch')
    files = bundle(raw)
    require(json.loads(api('git/ref/heads/main'))['object']['sha'] == sha, 'main has advanced')
    out.mkdir(parents=True, exist_ok=True)
    target = out / f'Prophec-Y-0.20.0-{sha[:12]}-Windows-VST3.zip'
    with ZipFile(target, 'x') as archive:
        for name, data in sorted(files.items()):
            archive.writestr(ZipInfo(BUNDLE + name), data, compress_type=ZIP_DEFLATED)
    report = dict(repository=repo, commit=sha, runs=runs, artifact=item['id'],
                  source_sha256=digest(raw), binary_sha256=digest(files[BIN]),
                  package_sha256=digest(target.read_bytes()))
    (out/'manifest.json').write_text(json.dumps(report, indent=2)+'\n')
    (out/'SHA256SUMS').write_text(''.join(f'{digest(p.read_bytes())}  {p.name}\n'
                                          for p in (target, out/'manifest.json')))


if __name__ == '__main__':
    repo, sha = sys.argv[1:]
    stage(repo, sha, lambda path: subprocess.check_output(['gh', 'api', f'repos/{repo}/{path}']),
          Path('candidate'))
