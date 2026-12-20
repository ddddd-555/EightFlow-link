import tempfile
import unittest
from pathlib import Path
from queue import Queue
from unittest.mock import patch
import shutil
import sys

import convert
from gui import run_batch


class OutputTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        folder = Path(temp.name)
        self.output = folder/"下落谱 输出"/"A"
        self.files = []
        for name in ("甲", "乙"):
            parent = folder/name
            parent.mkdir()
            path = parent/"同名.adofai"
            shutil.copyfile(convert.ROOT/"examples/Chords.adofai",path)
            self.files.append(path)

    def test_no_silent_default(self):
        with patch.object(sys,"argv",["convert.py",str(self.files[0])]), patch("gui.launch",return_value=0) as window:
            self.assertEqual(convert.main(),0)
            self.assertIsNone(window.call_args.args[1])
            self.assertFalse(self.files[0].with_name("同名-EightFlow").exists())

    def test_preview_batch_and_error(self):
        preview = convert.destination(self.output,self.files[0])
        self.assertFalse(self.output.exists())
        preview.mkdir(parents=True)
        marker=preview/"layout.efsave"
        marker.write_bytes(b"keep me")
        q=Queue()
        run_batch([self.files[0], self.output/"缺失.adofai", self.files[1]], self.output,30,100,convert.LIMITS,q)
        a,b,c,end=[q.get_nowait() for _ in range(4)]
        self.assertIsNone(end)
        self.assertTrue(b[2])
        self.assertEqual(marker.read_bytes(),b"keep me")
        for index,item in enumerate([a,c],2):
            self.assertEqual(item[1],self.output/f"同名-EightFlow-{index}")
            self.assertEqual({p.name for p in item[1].iterdir()},{"chart.ef","chart.json","EightFlow.exe"})
            self.assertEqual((item[1]/"chart.ef").read_bytes(),(convert.ROOT/"examples/Chords-EightFlow/chart.ef").read_bytes())

    def test_failure_cleanup(self):
        with patch.object(convert.shutil,"copyfile",side_effect=OSError("test")):
            with self.assertRaises(OSError):
                convert.convert(self.files[0],self.output)
        self.assertFalse(list(self.output.iterdir()))


if __name__ == "__main__":
    unittest.main()
