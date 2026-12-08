"""Create and verify the user-facing EFF runtime ZIP from local build outputs."""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import zipfile


ROOT = Path(__file__).resolve().parents[2]
RUNTIME_FILES = {
    'plugin/eff.dll': ROOT / 'bin/resource-directory-entry-format3/eff.dll',
    'plugin/eff.ini': ROOT / 'bin/resource-directory-entry-format3/eff.ini',
    'plugin/package-protocol.json': ROOT / 'bin/resource-directory-entry-format3/package-protocol.json',
    'plugin/LICENSE': ROOT / 'LICENSE',
    'plugin/THIRD_PARTY_NOTICES': ROOT / 'THIRD_PARTY_NOTICES',
    'd3dcompiler_47.dll': ROOT / 'bin/resource-directory-entry-format3/d3dcompiler_47.dll',
    'vulkan-1.dll': ROOT / 'bin/resource-directory-entry-format3/vulkan-1.dll',
}
EMPTY_DIRECTORY = 'plugin/mods/'
DEPLOYED_FILES = ('eff.dll', 'package-protocol.json')
PREPARATION_FORMAT = 'EFF_LOCAL_RELEASE_PREPARATION/2'


def source_version():
    header = (ROOT / 'src/eiem_version.h').read_text(encoding='utf-8')
    parts = []
    for name in ('MAJOR', 'MINOR', 'PATCH'):
        match = re.search(rf'^#define EIEM_VERSION_{name}\s+(\d+)\s*$', header, re.MULTILINE)
        if not match:
            raise ValueError('Missing EIEM_VERSION_' + name)
        parts.append(match.group(1))
    return 'v' + '.'.join(parts)


def verify(archive_path, tag):
    expected = set(RUNTIME_FILES) | {EMPTY_DIRECTORY}
    with zipfile.ZipFile(archive_path) as archive:
        names = [entry.filename for entry in archive.infolist()]
        if len(names) != len(set(names)) or set(names) != expected:
            raise ValueError('runtime ZIP contains unexpected or missing files: '
                             + ', '.join(sorted(set(names) ^ expected)))
        damaged = archive.testzip()
        if damaged:
            raise ValueError('runtime ZIP has a damaged member: ' + damaged)
        for name, source in RUNTIME_FILES.items():
            if archive.read(name) != source.read_bytes():
                raise ValueError('runtime ZIP differs from local file: ' + name)
    if tag != source_version():
        raise ValueError(f'tag {tag} does not match local source {source_version()}')
    return {
        'name': Path(archive_path).name,
        'bytes': Path(archive_path).stat().st_size,
        'sha256': hashlib.sha256(Path(archive_path).read_bytes()).hexdigest(),
    }


def package(tag, output):
    if tag != source_version():
        raise ValueError(f'tag {tag} does not match local source {source_version()}')
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    archive_path = output / f'EFF_{tag}_dll.zip'
    if archive_path.exists():
        raise FileExistsError('Refusing to overwrite a prepared runtime ZIP: ' + str(archive_path))
    with zipfile.ZipFile(archive_path, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name, source in RUNTIME_FILES.items():
            if not source.is_file():
                raise FileNotFoundError('Missing local runtime output: ' + str(source))
            archive.write(source, name)
        archive.writestr(EMPTY_DIRECTORY, b'')
    receipt = verify(archive_path, tag)
    print('PASS runtime package:', archive_path, 'bytes:', receipt['bytes'],
          'sha256:', receipt['sha256'])
    return receipt


def verify_installed(archive_path, plugin, preparation=None):
    plugin = Path(plugin).resolve()
    if preparation is not None:
        recorded = preparation.get('deployment') if isinstance(preparation, dict) else None
        if (not isinstance(recorded, dict) or preparation.get('format') != PREPARATION_FORMAT
                or preparation.get('deploymentSkipped') is not False
                or recorded.get('target') != str(plugin)):
            raise ValueError('release has no verified deployment for: ' + str(plugin))

    files = {}
    with zipfile.ZipFile(archive_path) as archive:
        for name in DEPLOYED_FILES:
            member = archive.getinfo('plugin/' + name)
            with archive.open(member) as packaged:
                expected = {'bytes': member.file_size,
                            'sha256': hashlib.file_digest(packaged, 'sha256').hexdigest()}
            installed_path = plugin / name
            if not installed_path.is_file():
                raise ValueError('deployment is missing installed file: ' + str(installed_path))
            with installed_path.open('rb') as installed:
                actual = {'bytes': os.fstat(installed.fileno()).st_size,
                          'sha256': hashlib.file_digest(installed, 'sha256').hexdigest()}
            if actual != expected:
                raise ValueError('deployment differs from packaged bytes: ' + name)
            files[name] = actual

    deployment = {'target': str(plugin), 'files': files}
    if preparation is not None and deployment != recorded:
        raise ValueError('installed files differ from the recorded deployment evidence')
    return deployment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tag')
    parser.add_argument('--output', type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--verify', action='store_true')
    mode.add_argument('--verify-installed', type=Path, metavar='PLUGIN_DIRECTORY')
    parser.add_argument('--archive', type=Path)
    parser.add_argument('--preparation', type=Path)
    args = parser.parse_args()
    if args.preparation and not args.verify_installed:
        parser.error('--preparation requires --verify-installed')
    if args.verify_installed:
        if not args.archive:
            parser.error('--archive is required with --verify-installed')
        try:
            preparation = None
            if args.preparation:
                preparation = json.loads(args.preparation.read_text(encoding='utf-8-sig'))
                if not isinstance(preparation, dict):
                    raise ValueError('release preparation must contain deployment evidence')
            print(json.dumps(verify_installed(args.archive, args.verify_installed, preparation)))
        except (OSError, ValueError, KeyError, zipfile.BadZipFile) as error:
            parser.exit(1, f'Runtime deployment verification failed: {error}\n')
        return
    if not args.tag:
        parser.error('--tag is required to build or verify a runtime ZIP')
    if args.verify:
        if not args.archive:
            parser.error('--archive is required with --verify')
        print(verify(args.archive, args.tag))
    else:
        if not args.output:
            parser.error('--output is required to build a runtime ZIP')
        package(args.tag, args.output)


if __name__ == '__main__':
    main()
