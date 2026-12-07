"""A rejected recipe must not damage the previously usable bank archive."""
import copy
import importlib.util
import json
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('factory_bank_build', ROOT / 'scripts/anthem-bank/build.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class FactoryBankBuild(unittest.TestCase):
    def setUp(self):
        self.recipe = json.loads((ROOT / 'native-vst3/Presets/Factory400/Recipes.json').read_text())[0]

    def test_invalid_recipe_preserves_previous_archive(self):
        with tempfile.TemporaryDirectory() as path:
            out = Path(path) / 'factory.zip'
            out.write_bytes(b'previous usable archive')
            invalid = copy.deepcopy(self.recipe)
            invalid['name'] = 'Invalid envelope fixture'
            invalid['settings']['release'] = 2
            with self.assertRaisesRegex(AssertionError, 'release'):
                builder.build([self.recipe, invalid], out, True)
            self.assertEqual(out.read_bytes(), b'previous usable archive')
            self.assertEqual(list(Path(path).iterdir()), [out])

    def test_valid_update_contains_released_fingerprint(self):
        with tempfile.TemporaryDirectory() as path:
            out = Path(path) / 'factory.zip'
            previous = ROOT / 'native-vst3/Tests/fixtures/Factory400_099.zip'
            builder.build([self.recipe], out, True, previous)
            with zipfile.ZipFile(previous) as old, zipfile.ZipFile(out) as current:
                old_manifest = json.loads(old.read('Bank.json'))
                manifest = json.loads(current.read('Bank.json'))
                old_hash = next(r['sha256'] for r in old_manifest['presets'] if r['id'] == 'A001')
                self.assertEqual(manifest['minimum_version'], '0.9.10')
                self.assertIn(old_hash, manifest['presets'][0]['previous_sha256s'])


if __name__ == '__main__':
    unittest.main()
