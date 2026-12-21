import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "daemon"))
import c3d  # noqa: E402
from claude_statusline import extract  # noqa: E402


class Parsers(unittest.TestCase):
    def test_codex(self):
        u = c3d.parse_codex({"rateLimits": {
            "primary": {"usedPercent": 37, "windowDurationMins": 300, "resetsAt": 2000000000},
            "secondary": {"usedPercent": 18, "windowDurationMins": 10080, "resetsAt": 2000000000}}})
        self.assertEqual((u["h5"]["used"], u["wk"]["used"]), (37, 18))

    def test_agy(self):
        doc = {"command": {"data": {"groups": [{"buckets": [
            {"id": "gemini-5h", "remaining_fraction": 0.75, "reset_time": "2099-01-01T00:00:00Z"},
            {"id": "3p-5h", "remaining_fraction": 0.1}]}]}}}
        self.assertEqual(c3d.parse_agy(doc, "gemini")["h5"]["used"], 25)

    def test_claude(self):
        u = extract({"rate_limits": {"five_hour": {"used_percentage": 23.5, "resets_at": 9999999999}}})
        self.assertEqual(u["h5"]["used"], 23.5)
        self.assertEqual(extract({}), {})

    def test_render(self):
        now = time.time()
        self.assertEqual(c3d.render(None, now, 60)["h5"], -1)
        rolled = c3d.render({"at": now, "h5": {"used": 90, "reset": now - 1}}, now, 60)
        self.assertEqual((rolled["h5"], rolled["stale"]), (0, True))
        self.assertEqual(c3d.countdown(now + 7800, now), "2h10")


if __name__ == "__main__":
    unittest.main()
