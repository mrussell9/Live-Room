"""The built-in amp's pedals in the rooms, and the picture-only pedals shown for any other amp plugin (docs/amp-looks-plan.md
section 6, step 1d; docs/room-pedals-plan.md): six spots in a loose line, one to six pedals.

    import nam_board
    chain = nam_board.board(RS, n)       # at the current group, footswitches toward -Y; pedals.board() hands "nam:<n>" here
    p = nam_board.pedal(RS, k, layout, paint)   # one pedal at spot k (0-5) of the current group (the board frame):
                                         # {"paint": [objects in the paint], "parts": [the rest], "jacks": (in, out)}
    nam_board.paint_material(P, rgb)     # the room pedals' powder coat: rgb None is the white reference (no metal fleck)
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
import bpy
from math import radians, cos, sin

HERE = os.path.dirname(os.path.abspath(__file__))
SET = ["boost", 3, 4, 1, 2, 3]           # signal order; n pedals are the first n (the picture-only set's knobs: the first four)
PEDAL_W, PEDAL_D, PEDAL_H = .066, .118, .046
# where each pedal lies, board frame (x along the row, y away from the player, metres) and its turn (degrees): a loose
# line, each turned a little its own way. Six spots (docs/room-pedals-plan.md section 4, 2026-12-15): spot 1 where it was
# (so the instrument's lead stands), the six within the floor the room's checks keep clear (size()), at least 10.8 mm
# apart at their nearest corners. Was four: (-.190, .032, -10) (-.078, -.036, 6) (.046, .010, -13) (.176, -.040, 12).
LIE = [(-.190, .032, -10.0), (-.108, -.022, 4.0), (-.025, .018, -4.0), (.057, -.026, 3.0), (.140, .016, -4.0), (.222, -.020, 3.0)]
SLATE = "#3E4A57"                        # the Boost's paint (art/amp_page.py boost())
FACE = float(os.environ.get("NAM_PEDAL_FACE", "2.0"))    # the slate's albedo x this (linear): a little lighter, its hue kept
CAP = os.environ.get("NAM_PEDAL_CAP", "board_metal")      # the Amp page's knob caps: board (black), board_cream, board_metal
JACK_X, JACK_Z = PEDAL_W / 2 - .016, PEDAL_H * .5         # a pedal's jacks: in its back, input at -x, output at +x
BACK = .17                               # the line behind the pedals the leads keep to


def size():
    """(width, depth, width of the pedals): the room's checks keep this much floor clear for them (as the board had)."""
    return .518, .2, .492


def values(k, n):
    """Where pedal k's n knobs are left: fixed per spot and layout (the room does not follow the player's knobs)."""
    return [3.5 + ((k * 7 + i * 3 + n) % 5) * .9 for i in range(n)]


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
    for k in range(n, len(LIE)):                        # behind the places of the pedals not there, easing to the line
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


PAINTS = {}


def paint_material(P, rgb=None, name=None):
    """The room pedals' powder coat (art/amp_page.py powder()): rgb (linear albedo) None is the white reference the paint
    layers are rendered in, with no metal in it and its worn edges white too, as the Amp page's player_paint, so a paint of
    albedo c is exactly c x the reference's light, plus its sheen (docs/room-pedals-plan.md section 6). One per colour."""
    key = name or ("nam_room_paint_ref" if rgb is None else "nam_room_paint_%02x%02x%02x" % tuple(round(min(1, c) ** (1 / 2.2) * 255) for c in rgb))
    if key in bpy.data.materials:
        return bpy.data.materials[key]
    c = (1.0, 1.0, 1.0) if rgb is None else tuple(min(1.0, v) for v in rgb)
    m = P["powder"](key, c, bare=c)
    for nd in m.node_tree.nodes:                        # no metal: its gloss is then not tinted by the paint
        if nd.type == "MAP_RANGE" and abs(nd.inputs["To Min"].default_value - .15) < 1e-6:
            nd.inputs["To Min"].default_value = 0.0
    m.use_fake_user = True
    return m


def set_paint(m, rgb):
    """Changes a paint_material's colour in place (the white and black renders of the paint layer)."""
    for nd in m.node_tree.nodes:
        if nd.type == "MIX_RGB" and nd.inputs[0].is_linked:
            nd.inputs[1].default_value = nd.inputs[2].default_value = (*rgb, 1.0)


def pedal(RS, k, layout, paint=None):
    """Pedal k (0-5) at its spot of the current group, a body of layout knobs (1 to 4, art/amp_page.py LAYOUTS) or the Boost
    ("boost"), in the material paint (None: the slate of the four-count pictures). Every body is one enclosure with its
    jacks in the same two places. Returns {"paint": [...], "parts": [...], "jacks": (in, out), "top": group}."""
    import nam_amp, pedals
    P = nam_amp.page(RS)
    S = P["Shapes"](RS)
    group, cyl = RS["group"], RS["cyl"]
    if paint is None:
        paint = PAINTS.get("slate") or P["powder"]("nam_floor_pedal_paint", tuple(min(1.0, c * FACE) for c in P["lin"](SLATE)))
        PAINTS["slate"] = paint
    led = P["pbr"]("page_led", (.10, .30, .14), rough=.35, spec=.6)
    L = layouts()
    w, d, h = PEDAL_W, PEDAL_D, PEDAL_H
    before = set(bpy.data.objects)

    def jack(x, y, z, kind):
        cyl(0.0074, 0.0022, (x, y + 0.0011, z), (radians(-90), 0, 0), S.chrome, seg=6)
        cyl(0.0056, 0.005, (x, y + 0.0030, z), (radians(-90), 0, 0), S.chrome, seg=16)
        return pedals.marker(RS, "pedal_" + kind, (x, y + 0.006, z), (radians(-90), 0, 0))

    x, y, a = LIE[k]
    with group("pedal", (x, y, 0.0), (0, 0, radians(a))) as top:
        if layout == "boost":
            p = P["boost"](S)
            knobs = p["knobs"]
        else:
            lay = L[layout]
            S.slab("pedal_base", w, d, .0045, S.edge(.0004, .002, h - .011, 1, .0012), paint)
            S.slab("pedal_body", w, d, .0045, S.edge(.0024, h - .0106, h, 5), paint, seg=8, bottom=False)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    cyl(.005, .002, (sx * (w / 2 - .010), sy * (d / 2 - .010), .001), m=S.black, seg=12)
            S.begin_print(dict(id="nam_pedal%d" % k, size=(w, d)))
            S.of = "scale"
            ang = lambda t: radians(240 - 300 * t)
            for kx, ky in lay["knobs"]:
                for j in range(11):
                    t = ang(j / 10)
                    S.stroke([(kx + .0112 * cos(t), ky + .0112 * sin(t)), (kx + .0122 * cos(t), ky + .0122 * sin(t))], .00028)
            S.of = "pedal"
            S.end_print("#E9E6DE", h)
            S.footswitch(lay["foot"][0], lay["foot"][1], h)
            with group("led_at", (lay["led"][0], lay["led"][1], h)):
                S.lathe("bezel", [(2.6 * .001, 0.0), (2.6 * .001, 0.0007), (2.2 * .001, 0.0011), (1.9 * .001, 0.0007)], S.chrome, seg=24, top=False)
                S.lathe("led", [(1.95 * .001, 0.0003), (1.9 * .001, 0.0011), (1.4 * .001, 0.0019), (.6 * .001, 0.0022)], led, seg=20)
            p = dict(w=w, d=d, h=h)
            knobs = lay["knobs"]
        vals = values(k, len(knobs))
        for i, (kx, ky) in enumerate(knobs):
            P["knob"](S, "boardknob%d_%d" % (k, i), (kx, ky, p["h"]), (0, 0, 0), CAP, vals[i])
        jacks = (jack(-JACK_X, p["d"] / 2, JACK_Z, "in"), jack(JACK_X, p["d"] / 2, JACK_Z, "out"))
    made = [o for o in bpy.data.objects if o not in before and o.type in ("MESH", "CURVE")]
    for o in made:                                      # the Boost's own paint -> the one given
        for i, m in enumerate(o.data.materials):
            if m is not None and m.name.startswith("boost_paint"):
                o.data.materials[i] = paint
    in_paint = [o for o in made if any(m is paint for m in o.data.materials)]
    return dict(paint=in_paint, parts=[o for o in made if o not in in_paint], jacks=jacks, top=top)


BODY_PAINT = [None]                                     # board()'s bodies: None (slate), or a material (the chains' cut-outs)


def board(RS, n):
    assert 1 <= n <= len(LIE), n
    chain = []
    with RS["group"]("pedals_nam_%d" % n, (0, 0, 0)):
        for k in range(n):
            chain.append(pedal(RS, k, SET[k], BODY_PAINT[0])["jacks"])
    return chain
