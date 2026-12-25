# PlatformIO script: gives the uploader OTA_PASS from include/secrets.h, so it is set in one place.
import re
from pathlib import Path

Import("env")  # noqa: F821
text = Path(env.subst("$PROJECT_DIR"), "include", "secrets.h").read_text()  # noqa: F821
match = re.search(r'^\s*#define\s+OTA_PASS\s+"(.*?)"', text, re.M)
if match:  # if it is missing, the firmware build stops with a clear error
    if not re.fullmatch(r"[\w.-]+", match[1], re.A):  # it passes through a shell
        raise SystemExit("OTA_PASS may only contain letters, digits, and . _ -")
    flags = [f for f in env["UPLOADERFLAGS"] if f != "--debug"]  # --debug prints the password  # noqa: F821
    env.Replace(UPLOADERFLAGS=flags + ["--auth=" + match[1]])  # noqa: F821
