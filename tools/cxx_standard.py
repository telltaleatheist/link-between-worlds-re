"""The one C++ standard every build uses: CMakeLists.txt's `set(CMAKE_CXX_STANDARD N)`.

The CMake targets take it from there; the test builds take it through tests/differential/native.py (`std_flag`), and
tools/test_ledger.py puts it in every test's fingerprint, so a change of standard sends every test back to "not run".
"""
import re
from pathlib import Path

_SET = re.compile(rb'^\s*set\(\s*CMAKE_CXX_STANDARD\s+(\d+)\s*\)', re.M)


def of_text(cmakelists):
    """The number CMakeLists.txt's text sets (bytes or str); raises when it sets none."""
    data = cmakelists.encode() if isinstance(cmakelists, str) else cmakelists
    m = _SET.search(data or b'')
    if not m:
        raise ValueError('CMakeLists.txt sets no CMAKE_CXX_STANDARD')
    return int(m.group(1))


def of_repo(root):
    return of_text((Path(root) / 'CMakeLists.txt').read_bytes())
