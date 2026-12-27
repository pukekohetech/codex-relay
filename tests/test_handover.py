import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

source = (Path(__file__).resolve().parents[1]/'src/handover.py').read_text()
wrapper = source.replace('grace=8)', 'grace=0.15)')

class Handover(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for state in ('ready','doing','done','blocked'):
            (self.root/state).mkdir()
        self.ticket = self.root/'doing/task.md'
        self.ticket.write_text('test')

    def run_agent(self, body):
        code = 'import time,os,subprocess; '+body
        return subprocess.run([sys.executable,'-I','-c',wrapper,str(self.ticket),
                               sys.executable,'-I','-c',code],cwd=self.root,timeout=4).returncode

    def test_auto_close(self):
        self.assertEqual(self.run_agent("os.rename('doing/task.md','done/task.md'); time.sleep(15)"),0)

    def test_blocked(self):
        self.assertEqual(self.run_agent("os.rename('doing/task.md','blocked/task.md'); time.sleep(.4); exit(7)"),7)

    def test_incomplete_copy(self):
        self.assertEqual(self.run_agent("open('done/task.md','w').close(); time.sleep(.4); exit(8)"),8)

    def test_tool_finishes_first(self):
        self.assertEqual(self.run_agent("""p=subprocess.Popen(['sh','-c','sleep .4; touch finished']); os.rename('doing/task.md','done/task.md'); p.wait(); time.sleep(15)"""),0)
        self.assertTrue((self.root/'finished').exists())

    def test_error_not_hidden(self):
        self.assertEqual(self.run_agent("os.rename('doing/task.md','done/task.md'); exit(9)"),9)

if __name__=='__main__':
    unittest.main()
