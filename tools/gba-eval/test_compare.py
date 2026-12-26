"""Regression tests for serial framing, run boundaries and verification."""
from contextlib import redirect_stdout
from io import StringIO
import unittest

from compare import compare


TESTS = ("cpu", "copy", "pixel", "tiled", "mix")
REF = "".join(f"GBAE ref light={light} test={name} hash={i:08x}\n"
              for light in range(2) for i, name in enumerate(TESTS)) + "GBAE ref PASS\n"
START = "GBAE synthetic light=0 steps=131072 copies=16 bytes=76800 warm=1 rounds=31"


def run_log(light=0, sep=""):
    n = 9 if light else 31
    header = ("GBAE synthetic light=1 steps=32768 copies=4 bytes=76800 warm=1 rounds=9"
              if light else START)
    lines = [header]
    for i, name in enumerate(TESTS):
        lines.append(f"GBAE test={name} n={n} total_ms={2*n} min_ms=1 p50_ms=2 "
                     f"max_ms=3 hash={i:08x}")
    lines.append(f"GBAE end status=PASS light={light} rounds={n} wall_ms=8012 cb_max_ms=38")
    return sep.join(lines)


class CompareTest(unittest.TestCase):
    def verify(self, text):
        output = StringIO()
        with redirect_stdout(output):
            compare(REF, text)
        return output.getvalue()

    def test_joined_lines_and_firmware_suffix(self):
        text = "serial " + run_log() + "I (410000) aster_apps: finished, result=0\n"
        self.assertEqual(self.verify(text * 3).count("PASS light=0 rounds=31"), 3)

    def test_separate_lines_and_reduction(self):
        text = START + "GBAE reduce test=cpu duration_ms=110\n" + run_log(1, "\r\n")
        self.assertIn("PASS light=1 rounds=9", self.verify(text))

    def test_corrupt_first_run_is_not_hidden_by_later_success(self):
        with self.assertRaisesRegex(ValueError, "cpu hash mismatch"):
            self.verify(run_log().replace("hash=00000000", "hash=ffffffff") + run_log())

    def test_truncated_last_run_is_not_ignored(self):
        with self.assertRaisesRegex(ValueError, "incomplete run"):
            self.verify(run_log() + START)

    def test_invalid_counts_status_and_time(self):
        for before, after in (("n=31", "n=30"), ("PASS", "LIMIT"),
                              ("cb_max_ms=38", "cb_max_ms=500"), ("min_ms=1", "min_ms=4")):
            with self.subTest(after=after), self.assertRaises(ValueError):
                self.verify(run_log().replace(before, after))


if __name__ == "__main__":
    unittest.main()
