# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
from hashlib import sha256
root=Path(__file__).resolve().parent.parent
lines=(root/"SHA256SUMS.txt").read_text("utf8").splitlines()
for line in lines:
    expected,name=line.split("  ",1)
    file=(root/name).resolve()
    if not file.is_relative_to(root) or sha256(file.read_bytes()).hexdigest()!=expected:
        raise SystemExit("校验失败 "+name)
print("校验通过",len(lines))
