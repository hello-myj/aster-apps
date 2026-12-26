# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic single-launch logs only. No devices or private fixtures required."""
import struct
import unittest

from analyze import analyze

RUN = """aster:~$  AOT code: PSRAM bytes=64 address=0x0
runtime: AOT ready: /SD/aster/apps/lab.p4.nes/.v1/app.aot
hil nes start mode=verify target=2 pcm=1
aster:~$  hil nes check frames=2 hash=1234abcd expected=1234abcd rc=0
hil nes done frames=2 core_ms=10 present_ms=2 wall_ms=25 presents=2 checks=2 check_ms=1 rc=0
PERF frames=14 submits=4 rc=0
PERF heap sampled=1 ext_before=100 ext_live=90 ext_low=60 ext_after=99
PERF pcm accepted=800 consumed=720 underruns=0 queued_at_close=80 error=0
I (10) aster_apps: APP lab.p4.nes finished, result=0
"""


class AnalysisTest(unittest.TestCase):
    def test_measurement(self):
        header = bytearray(80)
        struct.pack_into('<4sIII', header, 0, b'\0aot', 6, 0, 48)
        struct.pack_into('<H', header, 22, 243)
        header[48:56] = b'riscv32\0'
        r = analyze(RUN, strict=True, aot=header)
        self.assertTrue(r['ok'] and r['riscv32'])
        self.assertEqual(r['wall_fps'], 80)
        self.assertEqual(r['psram_bytes'], dict(sampled_delta=40, free_after=99, delta_after=1))
        header[22] = 0
        self.assertFalse(analyze(RUN, aot=header)['ok'])

    def test_no_profile(self):
        stock = '\n'.join(s for s in RUN.splitlines() if not s.startswith('PERF'))
        r = analyze(stock)
        self.assertTrue(r['ok'])
        self.assertIsNone(r['pcm'])
        self.assertIsNone(r['psram_bytes'])
        self.assertFalse(analyze(stock, strict=True)['ok'])

    def test_legacy_audio(self):
        old = RUN.replace('underruns=0 queued_at_close=80 error=0', 'underruns=6')
        r = analyze(old)
        self.assertFalse(r['ok'])
        self.assertEqual(r['pcm']['underruns'], 6)
        self.assertIsNone(r['pcm']['error'])

    def test_sample_order(self):
        prefix = RUN.split('hil nes start')[0] + 'hil nes start mode=verify target=121 pcm=1\n'
        sample = 'hil nes sample frames={0} presents={0} checks={0} rc=0\n'
        check = 'hil nes check frames={} hash=1234abcd expected=1234abcd rc=0\n'
        end = ('hil nes done frames=121 core_ms=600 present_ms=150 wall_ms=2000 '
               'presents=121 checks=121 check_ms=360 rc=0\nAPP lab.p4.nes finished, result=0\n')
        first, second = sample.format(60), sample.format(120)
        for a, b in [(first, second), (second, first), ('', second), (first, ''), (first * 2, second)]:
            text = prefix + a + check.format(120) + b + check.format(121) + end
            self.assertEqual(analyze(text)['ok'], (a, b) == (first, second))
        huge = prefix.replace('verify target=121', 'timing target=2147483647') + end
        self.assertIn('sample_order', analyze(huge)['errors'])

    def test_soak(self):
        rows = [RUN.split('hil nes start')[0], 'hil nes start mode=soak target=216000 pcm=1']
        for minute in range(1, 61):
            n = minute * 3600
            kind = 'done' if minute == 60 else 'sample'
            checks = minute + 1 + (6 if minute >= 41 else 0)
            rows.append(f'hil nes {kind} frames={n} core_ms={n*7} present_ms={n} wall_ms={minute*60000} '
                        f'presents={n} checks={checks} check_ms={checks*3} rc=0')
        rows.extend(['PERF frames=216016 submits=216002 rc=0',
                     'PERF heap sampled=1 ext_before=100 ext_low=60 ext_after=100',
                     'PERF pcm accepted=86400000 consumed=86400000 underruns=0 queued_at_close=0 error=0',
                     'APP lab.p4.nes finished, result=0'])
        run = '\n'.join(rows)
        self.assertTrue(analyze(run, strict=True)['ok'])
        for before, after in [('checks=48 ', 'checks=42 '), ('checks=67 ', 'checks=66 '),
                              ('frames=3600 ', 'frames=60 '), ('target=216000', 'target=216001')]:
            self.assertFalse(analyze(run.replace(before, after), strict=True)['ok'])
        backlog = run.replace('consumed=86400000', 'consumed=86399999').replace('queued_at_close=0', 'queued_at_close=1')
        self.assertIn('pcm_drain', analyze(backlog, strict=True)['errors'])

    def test_rejections(self):
        for before, after in [('AOT ready', 'WASM ready'), ('result=0', 'result=1'),
                              ('presents=2', 'presents=3'), ('checks=2', 'checks=1'),
                              ('target=2', 'target=3'), ('expected=1234abcd', 'expected=00000000'),
                              ('pcm=1', 'pcm=0'), ('accepted=800', 'accepted=799'),
                              ('error=0', 'error=-3'), ('consumed=720', 'consumed=740')]:
            with self.subTest(before=before):
                self.assertFalse(analyze(RUN.replace(before, after))['ok'])
        for extra in [RUN, 'Rebooting...', 'Guru Meditation Error', 'nes audio stopped rc=-15']:
            self.assertFalse(analyze(RUN + extra)['ok'])
        self.assertFalse(analyze(RUN.split('finished')[0])['ok'])


if __name__ == '__main__':
    unittest.main()
