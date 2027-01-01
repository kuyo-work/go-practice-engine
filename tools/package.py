"""Build a reproducible local source archive from an explicit allowlist."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

root = Path(__file__).resolve().parent.parent
name = "go-practice-0.2.0-rc.1"
files = """
CMakeLists.txt Package.swift LICENSE.proposed README.md VERIFICATION.md CHANGELOG.md
Sources/Practice/core.cpp Sources/Practice/core.hpp Sources/Practice/policy.hpp
Sources/Practice/search.cpp Sources/Practice/include/practice.h
Sources/Practice/include/module.modulemap Sources/gtp/main.cpp
tests/abi.c tests/check.h tests/rules.cpp tests/search.cpp tests/gtp.py
tests/positions.cpp tests/policy.cpp tests/candidates.cpp tests/Swift/Smoke.swift
bench/bench.cpp bench/presets.py bench/stress.cpp .github/ISSUE_TEMPLATE/practice.md
tools/package.py
""".split()
out = root / "dist"
out.mkdir(exist_ok=True)
archive = out / (name + ".zip")
with ZipFile(archive, "w") as z:
    for path in sorted(files):
        src = root / path
        if src.resolve() != src:
            raise ValueError(path)
        info = ZipInfo(name + "/" + path)
        info.create_system = 3
        info.external_attr = 0o100644 << 16
        z.writestr(info, src.read_bytes(), compress_type=ZIP_DEFLATED)
digest = sha256(archive.read_bytes()).hexdigest()
(out / "SHA256SUMS").write_text(f"{digest}  {archive.name}\n", encoding="ascii")
print(digest, archive.name)
