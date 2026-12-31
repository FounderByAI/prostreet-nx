import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from tools import russian_text as ru


class RussianTextTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.output = self.root / "output"
        self.data = b"".join(ru.RECORD.pack(key, 0, i, i, 50, 42) for i, key in
                             enumerate([*ru.TEXT, 1, *ru.TEXT.values()]))
        for name in [*ru.INDEXES, "game_root/NFS/00GLOBAL.BIN"]:
            file = self.root / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(self.data)
        digest = hashlib.sha256(self.data).hexdigest()
        indexes = dict.fromkeys(ru.INDEXES, digest)
        overrides = patch.multiple(ru, GLOBAL=digest, INDEXES=indexes)
        overrides.start()
        self.addCleanup(overrides.stop)

    def test_only_three_references_change_in_each_index(self):
        ru.stage(self.root, self.output)
        before = list(ru.RECORD.iter_unpack(self.data))
        for name in ru.INDEXES:
            self.assertEqual((self.root / name).read_bytes(), self.data)
            after = list(ru.RECORD.iter_unpack((self.output / name).read_bytes()))
            self.assertEqual([x[0] for x in before], [x[0] for x in after])
            self.assertEqual(after[3:], before[3:])
            for i in range(3):
                self.assertEqual(after[i][1:], before[i + 4][1:])

    def test_wrong_update_writes_nothing(self):
        (self.root / "tu/ZDIR.BIN").write_bytes(b"other")
        with self.assertRaises(ValueError):
            ru.stage(self.root, self.output)
        self.assertFalse(self.output.exists())

    def test_never_overwrite_an_install(self):
        with self.assertRaises(FileExistsError):
            ru.stage(self.root, self.root)
