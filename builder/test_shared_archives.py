from pathlib import Path
import struct
import tempfile
import unittest

from shared_archives import ESSENTIAL_ARCHIVES, import_archives


class SharedArchivesTest(unittest.TestCase):
    def test_reuse_and_publish_new_set(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source, store = root / 'source', root / 'store'
            source.mkdir()
            for title_id in ESSENTIAL_ARCHIVES:
                (source / f'{title_id}.romfs').write_bytes(struct.pack('<I', 0x28) + title_id.encode() * 4)
            first = import_archives(source, store)
            self.assertEqual(import_archives(source, store), first)
            self.assertEqual(len(list((store / 'blobs').glob('*.romfs'))), 2)
            extra = source / '000400db00010302.romfs'
            extra.write_bytes(struct.pack('<I', 0x28) + b'extra' * 12)
            second = import_archives(source, store)
            self.assertNotEqual(first, second)
            self.assertTrue(first.is_file())
            self.assertEqual(len(list((store / 'blobs').glob('*.romfs'))), 3)

    def test_required_and_corrupt_input(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with self.assertRaisesRegex(ValueError, 'Missing essential'):
                import_archives(root, root / 'store')
            (root / f'{ESSENTIAL_ARCHIVES[0]}.romfs').write_bytes(b'wrong format' * 10)
            with self.assertRaisesRegex(ValueError, 'not an extracted RomFS'):
                import_archives(root, root / 'store')
            self.assertFalse((root / 'store').exists())


if __name__ == '__main__':
    unittest.main()
