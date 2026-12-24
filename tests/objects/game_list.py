"""The game's sources in the start-up tests' program (GAME in startup_run.py), for tests that build them into a program of their own.

Read from its text and not imported: a test counts whatever it imports, and startup_run.py brings every helper of the start-up tests.
A test that builds from GAME names those files among its sources, so a change of the list still counts for it. The list stays in
startup_run.py, where a file added to it sends no start-up test back (docs/testing.md, "A helper module's set-up"). There it must be
one plain list of texts, given once at the top level and then only added to others (`[...] + GAME`); anything else is an error here, never a shorter list."""
import ast
from pathlib import Path


def game_of(text):
    """The list GAME in a module's text."""
    tree = ast.parse(text)
    given = [n for n in tree.body if isinstance(n, ast.Assign) and len(n.targets) == 1 and isinstance(n.targets[0], ast.Name) and n.targets[0].id == 'GAME']
    named = [n for n in ast.walk(tree) if isinstance(n, ast.Name) and n.id == 'GAME']
    reads = [n for n in named if isinstance(n.ctx, ast.Load)]
    summed = [m for n in ast.walk(tree) if isinstance(n, ast.BinOp) and isinstance(n.op, ast.Add) for m in (n.left, n.right)]
    # `global GAME`, `import x as GAME`, `def GAME`
    other = [n for n in ast.walk(tree) if isinstance(n, (ast.Global, ast.Nonlocal)) and 'GAME' in n.names or
             isinstance(n, ast.alias) and 'GAME' in (n.name, n.asname) or isinstance(n, (ast.FunctionDef, ast.ClassDef)) and n.name == 'GAME']
    if len(given) != 1 or len(named) - len(reads) != 1 or other or any(n not in summed for n in reads):
        raise ValueError('startup_run.py must give GAME once, at the top level, and then only add it to other lists (`[...] + GAME`)')
    value = given[0].value
    if not isinstance(value, ast.List) or not value.elts or not all(isinstance(e, ast.Constant) and isinstance(e.value, str) for e in value.elts):
        raise ValueError('GAME in startup_run.py must be a plain list of texts')
    return [e.value for e in value.elts]


GAME = game_of(Path(__file__).with_name('startup_run.py').read_text(encoding='utf-8'))
