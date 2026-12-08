import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import zipfile

import package_runtime


class RuntimePackageTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.sources = {}
        for index, name in enumerate(package_runtime.RUNTIME_FILES):
            source = self.root / ('source-' + str(index))
            source.write_bytes(('payload-' + str(index)).encode())
            self.sources[name] = source

    def tearDown(self):
        self.temporary.cleanup()

    def test_package_contains_only_runtime_install_files_and_matches_local_outputs(self):
        output = self.root / 'assets'
        with patch.object(package_runtime, 'RUNTIME_FILES', self.sources), \
                patch.object(package_runtime, 'source_version', return_value='v2.0.6'):
            receipt = package_runtime.package('v2.0.6', output)
            archive_path = output / 'EFF_v2.0.6_dll.zip'
            verified = package_runtime.verify(archive_path, 'v2.0.6')

        self.assertEqual(receipt, verified)
        with zipfile.ZipFile(archive_path) as archive:
            self.assertEqual(set(archive.namelist()),
                             set(self.sources) | {package_runtime.EMPTY_DIRECTORY})
            for name, source in self.sources.items():
                self.assertEqual(archive.read(name), source.read_bytes())

    def test_verifier_rejects_runtime_binary_that_differs_from_local_build(self):
        archive_path = self.root / 'altered.zip'
        expected = set(self.sources) | {package_runtime.EMPTY_DIRECTORY}
        with zipfile.ZipFile(archive_path, 'w', zipfile.ZIP_DEFLATED) as archive:
            for name, source in self.sources.items():
                payload = source.read_bytes()
                if name == 'plugin/eff.dll':
                    payload += b'-stale'
                archive.writestr(name, payload)
            archive.writestr(package_runtime.EMPTY_DIRECTORY, b'')

        with patch.object(package_runtime, 'RUNTIME_FILES', self.sources), \
                patch.object(package_runtime, 'source_version', return_value='v2.0.6'):
            with self.assertRaisesRegex(ValueError, 'differs from local file: plugin/eff.dll'):
                package_runtime.verify(archive_path, 'v2.0.6')

    def deployment_fixture(self):
        archive_path = self.root / 'deployed.zip'
        plugin = self.root / 'plugin'
        plugin.mkdir()
        with zipfile.ZipFile(archive_path, 'w') as archive:
            for name in ('eff.dll', 'package-protocol.json'):
                payload = self.sources['plugin/' + name].read_bytes()
                archive.writestr('plugin/' + name, payload)
                (plugin / name).write_bytes(payload)
        return archive_path, plugin

    def test_verified_deployment_requires_preparation_evidence(self):
        archive_path, plugin = self.deployment_fixture()
        deployment = package_runtime.verify_installed(archive_path, plugin)
        preparation = {'format': 'EFF_LOCAL_RELEASE_PREPARATION/2',
                       'deploymentSkipped': False, 'deployment': deployment}
        self.assertEqual(deployment, package_runtime.verify_installed(archive_path, plugin, preparation))
        for invalid in ({}, dict(preparation, format='EFF_LOCAL_RELEASE_PREPARATION/1'),
                        dict(preparation, deploymentSkipped=True), dict(preparation, deployment=None),
                        dict(preparation, deployment=dict(deployment, target='different install')),
                        dict(preparation, deployment=dict(deployment, files={}))):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, 'deployment'):
                package_runtime.verify_installed(archive_path, plugin, invalid)

    def test_rejects_installed_dll_or_protocol_changed_after_preparation(self):
        archive_path, plugin = self.deployment_fixture()
        preparation = {'format': 'EFF_LOCAL_RELEASE_PREPARATION/2', 'deploymentSkipped': False,
                       'deployment': package_runtime.verify_installed(archive_path, plugin)}
        for name in ('eff.dll', 'package-protocol.json'):
            path = plugin / name
            payload = path.read_bytes()
            with self.subTest(name=name):
                path.write_bytes(bytes([payload[0] ^ 0xff]) + payload[1:])
                with self.assertRaisesRegex(ValueError, f'packaged bytes: {name}'):
                    package_runtime.verify_installed(archive_path, plugin, preparation)
                path.write_bytes(payload)

    def test_deployment_cli_accepts_valid_utf8_bom_receipt_and_rejects_skipped_or_null(self):
        archive_path, plugin = self.deployment_fixture()
        command = [sys.executable, '-B', package_runtime.__file__, '--verify-installed',
                   str(plugin), '--archive', str(archive_path)]
        receipt = self.root / 'preparation.json'
        capture = subprocess.run(command, capture_output=True, text=True, check=True)
        deployment = json.loads(capture.stdout)
        preparation = {'format': 'EFF_LOCAL_RELEASE_PREPARATION/2', 'deploymentSkipped': False,
                       'deployment': deployment}
        command += ['--preparation', str(receipt)]
        receipt.write_text(json.dumps(preparation), encoding='utf-8-sig')
        subprocess.run(command, capture_output=True, text=True, check=True)
        for invalid in (None, dict(preparation, deploymentSkipped=True)):
            with self.subTest(invalid=invalid):
                receipt.write_text(json.dumps(invalid), encoding='utf-8-sig')
                result = subprocess.run(command, capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('deployment', result.stderr)


if __name__ == '__main__':
    unittest.main()
