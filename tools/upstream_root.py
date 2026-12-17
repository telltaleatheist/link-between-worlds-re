"""Where upstream's tree is (docs/upstream.md).

albw-decomp-ai is a pinned git submodule at extern/albw-decomp-ai; ALBW_UPSTREAM in the environment points the tools somewhere else. Every path in our
data files that names one of upstream's files (src/work8/..., functions.json's "path") is relative to this folder. Tools import this module; nothing
else says where upstream is.
"""
import os

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPSTREAM = os.path.abspath(os.environ.get("ALBW_UPSTREAM") or os.path.join(REPO, "extern", "albw-decomp-ai"))


def up(*parts):
    """A path inside upstream's tree."""
    return os.path.join(UPSTREAM, *parts)


def rel_to_repo(*parts):
    """The same path relative to our repository's root (what the tests list as a source)."""
    return os.path.relpath(up(*parts), REPO).replace(os.sep, "/")


def check():
    """Stops with the fix when the submodule is not fetched."""
    if not os.path.isfile(up("functions.json")):
        raise SystemExit("upstream's tree is not at %s: run `git submodule update --init extern/albw-decomp-ai` (or set ALBW_UPSTREAM)" % UPSTREAM)
