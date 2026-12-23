"""Builds the renderer's shaders (src/platform/gfx/renderer/shaders/*.hlsl) ahead of time for every system, into
src/platform/gfx/renderer/built_shaders.cpp: SPIR-V for Vulkan, DXIL for Direct3D 12, and Metal's own language, which macOS
compiles when the program loads it. docs/renderer.md, "The shaders".

    python3 tools/build_shaders.py            build them all and write the file
    python3 tools/build_shaders.py --check    0 when the file was made from the sources as they are; needs no tools

ALBW_SHADER_TOOLS is the folder that holds bin/dxc, bin/spirv-cross and bin/spirv-val.
"""
import hashlib
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FOLDER = ROOT / 'src/platform/gfx/renderer'
OUT = FOLDER / 'built_shaders.cpp'
# (source, entry, stage: v or p); the entry's name is the shader's
SHADERS = [('plain.hlsl', 'plain_vertex', 'v'), ('plain.hlsl', 'plain_color', 'p'), ('plain.hlsl', 'plain_textured', 'p'),
           ('record.hlsl', 'layout_place', 'v'), ('record.hlsl', 'shape_place', 'v'), ('record.hlsl', 'combined', 'p')]
METAL = '20300'   # Metal 2.3: macOS 11


def fingerprint():
    h = hashlib.sha256()
    for name in sorted(p.name for p in (FOLDER / 'shaders').iterdir() if p.suffix in ('.hlsl', '.hlsli')):
        h.update(name.encode() + b'\0' + (FOLDER / 'shaders' / name).read_bytes().replace(b'\r\n', b'\n') + b'\0')
    h.update(repr((SHADERS, METAL)).encode())
    return h.hexdigest()


def run(*cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.returncode:
        sys.exit('%s failed:\n%s%s' % (pathlib.Path(str(cmd[0])).name, r.stdout, r.stderr))
    return r.stdout


def build(tools, source, entry, stage, tmp):
    """The three built forms of one shader, by the name of their field in BuiltShader."""
    src, base = FOLDER / 'shaders' / source, tmp / entry
    dxc = [tools / 'bin/dxc', '-nologo', '-E', entry, '-T', stage + 's_6_0', '-O3', '-WX', src]
    run(*dxc, '-Wno-ignored-attributes', '-Fo', base.with_suffix('.dxil'))
    run(*dxc, '-spirv', '-fspv-target-env=vulkan1.0', '-Fo', base.with_suffix('.spv'))
    run(tools / 'bin/spirv-val', '--target-env', 'vulkan1.0', base.with_suffix('.spv'))
    run(tools / 'bin/spirv-cross', base.with_suffix('.spv'), '--msl', '--msl-version', METAL, '--output', base.with_suffix('.metal'))
    return {'spirv': base.with_suffix('.spv').read_bytes(), 'dxil': base.with_suffix('.dxil').read_bytes(),
            'msl': base.with_suffix('.metal').read_bytes() + b'\0'}


def main():
    if sys.argv[1:] == ['--check']:
        made = re.search(r'^// from ([0-9a-f]{64})$', OUT.read_text(), re.M) if OUT.exists() else None
        if made and made[1] == fingerprint():
            return 0
        print('built_shaders.cpp was not made from the shaders as they are: run tools/build_shaders.py')
        return 1
    if sys.argv[1:]:
        sys.exit(__doc__)
    tools = os.environ.get('ALBW_SHADER_TOOLS')
    if not tools:
        sys.exit('ALBW_SHADER_TOOLS is not set (docs/renderer.md, "The shaders")')
    out = ['// The renderer\'s shaders, built by tools/build_shaders.py from shaders/*.hlsl. Not edited by hand.', '// from ' + fingerprint(),
           '#include "built_shaders.h"', '', 'namespace albw_gfx {', 'namespace {', '']
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        for source, entry, stage in SHADERS:
            forms = build(pathlib.Path(tools), source, entry, stage, pathlib.Path(tmp))
            for form, data in forms.items():
                out.append('alignas(4) const unsigned char %s_%s[] = {' % (entry, form))
                out += ['    ' + ','.join(str(b) for b in data[i:i + 40]) + ',' for i in range(0, len(data), 40)]
                out += ['};', '']
            rows.append('    {"%s", %s, ' % (entry, 'true' if stage == 'v' else 'false') +
                        ', '.join('{%s_%s, sizeof %s_%s}' % (entry, f, entry, f) for f in ('spirv', 'dxil', 'msl')) + '},')
            print(entry, {k: len(v) for k, v in forms.items()})
    out += ['}  // namespace', '', 'const BuiltShader kBuiltShaders[] = {'] + rows
    out += ['};', 'const unsigned kBuiltShaderCount = sizeof kBuiltShaders / sizeof kBuiltShaders[0];', '', '}  // namespace albw_gfx', '']
    OUT.write_text('\n'.join(out))
    return 0


if __name__ == '__main__':
    sys.exit(main())
