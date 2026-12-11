"""Publication checks must not copy secrets or overwrite a working directory."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('public_audit', Path(__file__).resolve().parents[1] / 'tools/audit_public_repository.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class PublicRepositoryTests(unittest.TestCase):
    def fixture(self, root):
        (root / '.public-repository.json').write_text(json.dumps({
            'files': ['README.md'], 'trees': ['firmware'], 'excluded_files': ['firmware/assets/setup-wifi.png']
        }), encoding='utf-8')
        (root / 'README.md').write_text('Public', encoding='utf-8')
        for name in ['firmware/secrets.yaml', 'firmware/one-local.yaml', 'firmware/.esphome/generated.cpp',
                     'firmware/assets/weather-icons.local/sunny.svg', 'firmware/assets/setup-wifi.png', 'firmware/components/demo.cpp']:
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('fixture', encoding='utf-8')

    def test_only_allowed_source_and_readme_are_selected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fixture(root)
            selected, issues = module.selected_files(root)
            self.assertEqual(issues, [])
            self.assertEqual(set(selected), {'README.md', 'firmware/components/demo.cpp'})

    def test_missing_required_file_fails(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fixture(root)
            (root / 'README.md').unlink()
            _, issues = module.selected_files(root)
            self.assertEqual(issues, [{'file': 'README.md', 'rule': 'required_file_missing'}])

    def test_secret_values_are_redacted_from_findings(self):
        value = 'fixture-sensitive-value'
        issues = module.scan_text('demo.py', 'line one\ncredential = ' + value, [value])
        self.assertEqual(issues, [{'file': 'demo.py', 'line': 2, 'rule': 'matches_local_secret'}])
        self.assertNotIn(value, json.dumps(issues))
        token = 'ghp' + '_' + 'a' * 24
        self.assertEqual(module.scan_text('demo.py', token)[0]['rule'], 'github_token')

    def test_policy_parent_escape_is_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / '.public-repository.json').write_text(json.dumps({'files': ['../outside'], 'trees': [], 'excluded_files': []}))
            with self.assertRaises(ValueError):
                module.selected_files(root)

    def test_export_is_new_and_confined_to_build(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fixture(root)
            selected, _ = module.selected_files(root)
            destination = root / 'build/candidate'
            module.export_snapshot(root, destination, selected)
            self.assertEqual((destination / 'README.md').read_text(encoding='utf-8'), 'Public')
            self.assertFalse((destination / 'firmware/secrets.yaml').exists())
            with self.assertRaises(ValueError):
                module.export_snapshot(root, destination, selected)
            with self.assertRaises(ValueError):
                module.export_snapshot(root, root / 'source', selected)

    def test_symlink_is_never_exported(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fixture(root)
            try:
                (root / 'firmware/link.cpp').symlink_to(root / 'README.md')
            except OSError:
                self.skipTest('Creating symlinks requires platform permission')
            selected, issues = module.selected_files(root)
            self.assertNotIn('firmware/link.cpp', selected)
            self.assertIn({'file': 'firmware/link.cpp', 'rule': 'symlink_not_exported'}, issues)

    def test_reference_to_an_excluded_file_is_reported(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            self.fixture(root)
            (root / 'README.md').write_text('[Do not copy](firmware/secrets.yaml)', encoding='utf-8')
            selected, _ = module.selected_files(root)
            self.assertIn({'file': 'README.md', 'rule': 'reference_not_exported', 'target': 'firmware/secrets.yaml'},
                          module.reference_issues(root, selected))

    def test_js_import_must_exist_in_export(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            source = root / 'demo.js'
            source.write_text('import {value} from "./missing.js?v=1";', encoding='utf-8')
            self.assertEqual(module.reference_issues(root, {'demo.js': source}),
                             [{'file': 'demo.js', 'rule': 'reference_not_exported', 'target': 'missing.js'}])


if __name__ == '__main__':
    unittest.main()
