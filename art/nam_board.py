"""The built-in amp's pedals in the rooms, and the picture-only pedals shown for any other amp plugin (docs/amp-looks-plan.md
section 6, step 1d): catalogue items nam_board_1 to nam_board_4, one to four pedals.

    import nam_board
    chain = nam_board.board(RS, n)       # at the current group, footswitches toward -Y; pedals.board() hands "nam:<n>" here
    nam_board.size()                     # (width, depth, width of what stands there), as pedals.board_size()
    nam_board.patch_via(k)               # floor points (board frame) of the patch lead from pedal k to pedal k + 1
    nam_board.amp_route(n, toward)       # floor points from pedal n's output to the amp lead's fixed meeting point
    nam_board.in_approach()              # floor points the instrument's lead comes in by, to pedal 1's input

No board (the owner, 2026-12-15: "I want them strewn about the floor since we can add and remove pedals"): the pedals lie
loose on the floor in front of the player, as a player leaves them, a little apart and each turned a few degrees its own
way, patched in a chain by short leads lying on the floor: the instrument's lead -> pedal 1 -> ... -> pedal n -> the amp's
lead. Pedal k lies in the same place whatever the count (n pedals are the first n of the four), so adding a pedal moves
none of the others. The instrument's lead always ends at pedal 1, which never moves; the amp's lead leaves pedal n and
always passes the same two floor points (amp_route's last two), so from there to the amp it is the same lead whatever
the count: one lead picture per amp (stage.json "leads"), and each count's picture holds its own stretch up to there
(pedals.split_lead cuts at the lead's "cut").

The pedals are the Amp page's own (art/amp_page.py): the Boost first (the built-in amp's default is just the Boost),
then players' pedals of three, four and one knobs, all in the Boost's slate finish (one neutral finish, the plan's
section 6), their lights dark. Lit by the room on a dark floor, plain slate and black knobs read as dark lumps at the
live room's size, so the slate is drawn a little lighter (FACE) and the knobs carry the Amp page's turned aluminium caps
(its board_metal). No maker's name or logo: the only word printed is the Boost's own "Boost".
Imports bpy: a build tool in art/, never part of the app.
"""
import os, re
from math import radians, cos, sin

HERE = os.path.dirname(os.path.abspath(__file__))
SET = ["boost", 3, 4, 1]                 # signal order; n pedals are the first n
VALUES = [[6.0, 5.0], [4.5, 6.5, 5.0], [5.5, 4.0, 6.0, 5.0], [7.0]]      # the knobs' settings (as they are left)
PEDAL_W, PEDAL_D, PEDAL_H = .066, .118, .046
# where each pedal lies, board frame (x along the row, y away from the player, metres) and its turn (degrees): spread a
# little, not in line, each turned its own way
LIE = [(-.190, .032, -10.0), (-.078, -.036, 6.0), (.046, .010, -13.0), (.176, -.040, 12.0)]
SLATE = "#3E4A57"                        # the Boost's paint (art/amp_page.py boost())
FACE = float(os.environ.get("NAM_PEDAL_FACE", "2.0"))    # the slate's albedo x this (linear): a little lighter, its hue kept
CAP = os.environ.get("NAM_PEDAL_CAP", "board_metal")      # the Amp page's knob caps: board (black), board_cream, board_metal
JACK_X, JACK_Z = PEDAL_W / 2 - .016, PEDAL_H * .5         # a pedal's jacks: in its back, input at -x, output at +x
BACK = .17                               # the line behind the pedals the leads keep to


def size():
    """(width, depth, width of the pedals): the room's checks keep this much floor clear for them (as the board had)."""
    return .518, .2, .458


def at(k, x, y):
    """A point in pedal k's own frame -> the board frame."""
    px, py, a = LIE[k]
    a = radians(a)
    return (px + cos(a) * x - sin(a) * y, py + sin(a) * x + cos(a) * y)


def patch_via(k):
    """The patch lead from pedal k's output to pedal k + 1's input: down behind the one, a loose loop, up to the other."""
    a, b = at(k, JACK_X + .002, PEDAL_D / 2 + .052), at(k + 1, -JACK_X - .002, PEDAL_D / 2 + .052)
    mid = ((a[0] + b[0]) / 2, max(a[1], b[1]) + .024)
    return [a, mid, b]


def amp_route(n, toward=None):
    """Floor points from pedal n's output to the amp's lead's meeting point, the last two of them the same for every n.
    toward: the board-frame floor point the lead then heads for (a place's ampVia), or None (it goes round the right
    end, past the stand, to an amp behind the player)."""
    pts = [at(n - 1, JACK_X + .004, PEDAL_D / 2 + .056)]
    if toward is None:
        q1, q2 = (.238, BACK - .004), (.292, BACK - .022)
    else:
        q1 = (min(max(toward[0], -.12), .238), BACK + .006)
        if q1[0] < .2:                                  # it heads back past the pedals: behind their patch leads
            q1 = (q1[0], BACK + .04)
        dx, dy = toward[0] - q1[0], toward[1] - q1[1]
        d = max((dx * dx + dy * dy) ** .5, 1e-6)
        s = min(.06, d * .4) / d
        q2 = (q1[0] + dx * s, q1[1] + dy * s)
    x0 = pts[0][0]
    if toward is not None and q1[1] > BACK + .02 and abs(q1[0] - x0) > .05:
        pts.append((x0 + (.015 if q1[0] > x0 else -.015), BACK + .03))
    for k in range(n, 4):                               # behind the places of the pedals not there, easing to the line
        px = LIE[k][0]
        if min(x0, q1[0]) + .04 < px < max(x0, q1[0]) - .04:
            pts.append((px, BACK - .03 + .008 * (k % 2)))
    if abs(q1[0] - x0) > .05 and len(pts) == 1:
        pts.append(((x0 + q1[0]) / 2, (pts[0][1] + q1[1]) / 2 + .01))
    return pts + [q1, q2]


def in_approach():
    """Floor points (board frame) the instrument's lead comes in by, from behind and left of pedal 1, to its input."""
    return [at(0, -JACK_X - .07, PEDAL_D / 2 + .12), at(0, -JACK_X - .022, PEDAL_D / 2 + .088)]


def layouts():
    """art/amp_page.py's LAYOUTS (the players' pedals' knob places), read from its source so there is one table."""
    src = open(os.path.join(HERE, "amp_page.py")).read()
    m = re.search(r"^LAYOUTS = (\{.*?^\})", src, re.S | re.M)
    return eval(m.group(1))


def board(RS, n):
    import nam_amp, pedals
    assert 1 <= n <= 4, n
    P = nam_amp.page(RS)
    S = P["Shapes"](RS)
    group, cyl = RS["group"], RS["cyl"]
    lin = P["lin"](SLATE)
    face = P["powder"]("nam_floor_pedal_paint", tuple(min(1.0, c * FACE) for c in lin))
    led = P["pbr"]("page_led", (.10, .30, .14), rough=.35, spec=.6)
    L = layouts()
    chain = []

    def jack(x, y, z, kind):
        cyl(0.0074, 0.0022, (x, y + 0.0011, z), (radians(-90), 0, 0), S.chrome, seg=6)
        cyl(0.0056, 0.005, (x, y + 0.0030, z), (radians(-90), 0, 0), S.chrome, seg=16)
        return pedals.marker(RS, "pedal_" + kind, (x, y + 0.006, z), (radians(-90), 0, 0))

    def body(k, layout):
        """A player's pedal of layout knobs, or the Boost: as the Amp page draws them, in the (lighter) slate paint."""
        if layout == "boost":
            p = P["boost"](S)
            knobs = p["knobs"]                          # (its paint is swapped for the lighter slate below)
        else:
            w, d, h = PEDAL_W, PEDAL_D, PEDAL_H
            lay = L[layout]
            S.slab("pedal_base", w, d, .0045, S.edge(.0004, .002, h - .011, 1, .0012), face)
            S.slab("pedal_body", w, d, .0045, S.edge(.0024, h - .0106, h, 5), face, seg=8, bottom=False)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    cyl(.005, .002, (sx * (w / 2 - .010), sy * (d / 2 - .010), .001), m=S.black, seg=12)
            S.begin_print(dict(id="nam_pedal%d" % k, size=(w, d)))
            S.of = "scale"
            ang = lambda t: radians(240 - 300 * t)
            for x, y in lay["knobs"]:
                for j in range(11):
                    a = ang(j / 10)
                    S.stroke([(x + .0112 * cos(a), y + .0112 * sin(a)), (x + .0122 * cos(a), y + .0122 * sin(a))], .00028)
            S.of = "pedal"
            S.end_print("#E9E6DE", h)
            S.footswitch(lay["foot"][0], lay["foot"][1], h)
            with group("led_at", (lay["led"][0], lay["led"][1], h)):
                S.lathe("bezel", [(2.6 * .001, 0.0), (2.6 * .001, 0.0007), (2.2 * .001, 0.0011), (1.9 * .001, 0.0007)], S.chrome, seg=24, top=False)
                S.lathe("led", [(1.95 * .001, 0.0003), (1.9 * .001, 0.0011), (1.4 * .001, 0.0019), (.6 * .001, 0.0022)], led, seg=20)
            p = dict(w=w, d=d, h=h)
            knobs = lay["knobs"]
        for i, (x, y) in enumerate(knobs):
            P["knob"](S, "boardknob%d_%d" % (k, i), (x, y, p["h"]), (0, 0, 0), CAP, VALUES[k][i])
        return (jack(-JACK_X, p["d"] / 2, JACK_Z, "in"), jack(JACK_X, p["d"] / 2, JACK_Z, "out"))

    with group("pedals_nam_%d" % n, (0, 0, 0)) as top:
        for k in range(n):
            x, y, a = LIE[k]
            with group("pedal", (x, y, 0.0), (0, 0, radians(a))):
                chain.append(body(k, SET[k]))
    for o in top.children_recursive:                    # the Boost's own paint -> the same lighter slate as the others
        if o.type == "MESH":
            for i, m in enumerate(o.data.materials):
                if m is not None and m.name.startswith("boost_paint"):
                    o.data.materials[i] = face
    return chain
