"""What our renderer is told of the lists of commands the game makes once and calls later (docs/draw-record.md, "Lists"): the start-up's own, the
interface's, the ones in the player's model and texture files, and the two places that hand a screen or a state to the GPU themselves. Ours alone: each
list is called by itself and what it tells is compared with its own words (tests/objects/told_ops.h), which other tests compare with the original's."""
import re

import arm_original
import test_layout_anim   # noqa: F401  (it adds the helpers' folder)
import startup_run  # noqa: E402
import test_bch_file
import test_ctpk
import test_frame_draw
import test_layout_told
import test_lights
import test_model_instance_two as instances
import test_scene_steps as scene_steps
import test_startup
from check import test

ME = ['tests/differential/test_lists_told.py', 'tests/differential/test_frame_draw.py', 'tests/differential/test_startup.py',
      'tests/differential/test_bch_file.py', 'tests/differential/test_ctpk.py', 'tests/differential/test_layout_anim.py',
      'tests/differential/test_game_ui_setup.py', 'tests/differential/test_lights.py', 'tests/differential/test_resource_load.py',
      'tests/differential/test_layout_told.py', 'tests/differential/test_scene_steps.py'] + instances.ME + scene_steps.ME
NORMAL = test_frame_draw.NORMAL
# The interface and the drawing around it, made without a scene.
UI = test_frame_draw.RENDER_TASK + ['fset 1', 'rgx 1', 'rcfg 40', 'rsing 0'] + test_frame_draw.DRAW + [
    'fdclean', test_frame_draw.view(test_frame_draw.TOP), 'fdtask 1bc 1']
# The first scene, as the game makes it.
FIRST = test_startup.WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill', 'rzframe', 'ftake 0']
ONCE = ('render-fixed render-state render-depth render-mask shaders-fixed shader shader shader views-fixed viewport viewport screen screen '
        'interface interface interface')


NOTHING = '- - - - calls 0.0 settings 0'


def answers(ops, what):
    """The answers of our own ops ('rltold...') among these, in order; what went wrong instead."""
    ops = ([] if 'main' in ops else ['main']) + list(ops)
    r = startup_run.ours(str(startup_run.build_cli()), startup_run.header(NORMAL), ops, what)
    lines = r.stdout.splitlines()
    if len(lines) != len(ops):
        return ['exit %d after %d ops: %s' % (r.returncode, len(lines), r.stderr[-300:])]
    return [l.split(' | ')[0].strip()[:600] for o, l in zip(ops, lines) if o.startswith('rltold')]


@test('startup_lists_told', sources=startup_run.SOURCES + ME)
def lists_told(c):
    startup_run.LITS[0] = startup_run.literals_line(arm_original.code_bin_path().read_bytes())

    got = answers(FIRST + ['rltoldlists'], 'the first scene')[-1]
    m = re.fullmatch(r'(\d+) lists, 0 with no words of ours, 0 empty (.*)', got)
    c.check(m and int(m[1]) > 180 and m[2] == ONCE, 'the first scene\'s lists: %s' % got)

    # files: every program of the shaders' file, a file's textures, and the materials' textures of models
    screens = 2   # the framework's
    for what, ops, count in (
            ('the shaders\' file, 60 programs with three lists each', test_bch_file._shader_cases()[0], 3 * 60),
            # a material's list is written again when a texture of its is found by name: four of the five here
            ('the same and three models', test_bch_file.MGR + test_bch_file.models(test_bch_file.HOOK), 3 * 60 + 4),
            ('two textures, loaded twice', test_ctpk.BASE + ['cfull'], 2 * 2)):
        got = answers(ops + ['rltoldlists'], what)[-1]
        c.check(got == '%d lists, 0 with no words of ours, 0 empty screen screen' % (count + screens), '%s: %s' % (what, got))

    # a block of lights with its fixed list, which nothing in the game asks for, with its blend and without
    for blend in (0, 1):
        got = answers(test_lights.BASE + [test_lights.buf(commands=1, blend=blend), 'rltoldlists'], 'the lights')[-1]
        c.check(re.fullmatch(r'\d+ lists, 0 with no words of ours, 0 empty render-fixed render-state render-depth render-mask screen screen lights', got),
                'the lights\' list: %s' % got)

    # the screen's buffers and the state every frame starts from, given to the GPU by the display itself; a target that is as it was says nothing
    got = answers(['rltoldfrom', 'main', 'rltoldstate'], 'the framework made')
    c.check(got[-1].startswith('color 180bb880.3 depth 183ce480.18.1 size f0.190 test 1.5.1 calls 0.0 '), 'the framework made: %r' % got)
    ops = ['run', 'mpause 0', 'fdblock 0', 'rltoldfrom', 'fdlayer 6', 'rltoldstate', 'fdset 1 40 100', 'fdset 1 4 2', 'rltoldfrom', 'fdlayer 6', 'rltoldstate']
    got = answers(ops, 'a target changed')
    c.check(got == ['-', NOTHING, '-', 'color 180bb880.2 depth 183ce480.18.1 size 100.190 - calls 0.0 settings 3'], 'a target changed: %r' % got)

    # what is told where it isn't all told: a mesh whose list is changed before every call and the effects' two leave nothing behind and no list
    fresco = instances.BASE + instances.fresco() + ['mbb18 3 5']
    for what, before, made in (('a changed list', fresco, instances.T2), ('the effects', ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0'], 'esys')):
        got = answers(before + ['rltoldlists', 'rltoldfrom', made, 'rltoldstate', 'rltoldlists'], what)
        c.check(len(got) == 4 and got[2] == NOTHING and got[3] == got[0], '%s: %r' % (what, got))

    # a viewport's list in the GPU's memory and in the heap
    got = [g.partition(' ')[::2] for g in answers(UI + ['rltoldlists', 'rvp 6 1', 'rltoldlists', 'rvp 9 0', 'rltoldlists'], 'viewports')]
    c.check(len(got) == 3 and len({rest for _, rest in got}) == 1 and got[0][1].startswith('lists, 0 with no words of ours, 0 empty ') and
            [int(n) for n, _ in got] == [int(got[0][0]) + i for i in range(3)], 'the viewports\' lists: %r' % got)

    # lists called ("open": how many of the calls the game hasn't closed): a recorded one whole, and one in pieces, which the GPU is given by a
    # record of its own; the views' with the framework's words and with their own list; the shape renderer's program and its quad's vertices
    keep = lambda *steps: UI + ['fdkeep 0 ' + s for s in steps] + ['rltoldfrom', 'fdkeep 0 6 0', 'rltoldstate']
    quad = 'fdquad 0 ' + ' '.join(['3f800000'] * 13)
    views = scene_steps.START + ['lywords 0 5', 'lywords 1 20', 'lyviews 0 0']
    screen = 'color 180bb880.3 depth 183ce480.18.1 size f0.190 -'
    for what, ops, want in (
            ('a list played', keep('1 0', '2 4', '4 0'), '- - - - calls 1.0 settings 0'),
            ('a list played in pieces', keep('1 0', '3 8', '2 1', '4 0'), '- - - - calls 1.0 settings 0'),
            ('the views', views + ['rltoldfrom', 'lydraw 0', 'rltoldstate'], screen + ' calls 2.0 settings 1c'),
            ('the views without their list', views + ['lyput commands 0', 'rltoldfrom', 'lydraw 0', 'rltoldstate'], screen + ' calls 1.0 settings 3'),
            ('two quads', test_frame_draw.FADERS + ['rltoldfrom', 'fdbegin', quad, quad, 'rltoldstate'], '- - - - open 2 calls 2.0 settings 4f')):
        got = answers(ops, what)
        c.check(got[-1] == want, '%s: %s, not %s' % (what, got[-1], want))

    # what is told waits until the game closes its commands
    drawn = test_frame_draw.FADERS + ['fdset 1 40 100', 'rltoldfrom', 'fdlayer 6', 'fdbegin', quad, 'fdend']
    for what, ops, want in (('still open', drawn, 'color 180bb880.3 depth 183ce480.18.1 size 100.190 -'), ('closed', drawn + ['fdends 0'], '- - - -')):
        got = answers(ops + ['rltolddone', 'rltoldstate'], what)
        c.check(got[-1].partition(' calls ')[0].partition(' open ')[0] == want, '%s: %s, not %s' % (what, got[-1], want))

    # memory let go: what was told of a list or of bytes there is forgotten, so a list made there and not told is missed and not taken for the old
    # one; the list beside it stays
    for how, want in (('kept', 'played played played played beside played, bytes'), ('free', 'missed missed missed missed beside played, no bytes, told so'),
                      ('emptied', 'missed missed missed missed beside missed, no bytes, told so'), ('frame', 'missed missed missed missed beside missed, no bytes, told so'),
                      ('destroyed', 'missed missed missed missed beside missed, no bytes, told so'), ('cut', 'played missed played played beside played, bytes'),
                      ('front', 'missed missed missed missed beside played, no bytes, told so'),
                      ('vram', 'missed missed beside played, no bytes, told so'), ('vramB', 'missed missed beside played, no bytes, told so'),
                      ('untold', 'missed missed missed missed beside played, bytes')):
        got = answers(UI + ['rltoldfreed ' + how], how)[-1]
        c.check(got == want, 'memory let go, %s: %s, not %s' % (how, got, want))

    got = answers(test_layout_told.GAME_BASE + ['rltoldagain %x' % test_layout_told.GAME], 'made again')
    c.check(got == ['kept new new'], 'a pane and a text made again in the same place: %r' % got)
