"""Animate SANJIVANI's expression presets using the firmware's own motion rules.

Taken from software/code/SANJIVANI ROBOT HEAD.c:
  - servo limits and per-step head limit       (servos[] table)
  - smoothing: current += (target - current) * 0.4 every 16 ms   (updateServoPositions)
  - head step clamped to 4 deg, or 4/3 deg once current > 2.0 A  (movementLimited)
  - the six expression presets                  (setExpression)
  - jaw: continuous-rotation servo driven for 300 ms, then stopped (controlJawServo)

Nothing here is measured. The second half replays the same presets with the
high-current flag forced on, to show what the stall protection does to the head.

Run:  python software/simulation/expression_sim.py          -> docs/media/expressions.gif
      python software/simulation/expression_sim.py --check  -> self-check only
"""
import argparse
import os

import numpy as np

SMOOTHING = 0.4
STEP_S = 0.016
LIMITS = {"eye_ud": (30, 150), "eye_lr": (20, 160), "jaw": (60, 120), "head": (15, 165)}
HEAD_MAX_DELTA = 4
JAW_MOVE_S = 0.3
PRESETS = {  # setExpression(); unlisted servos keep their target
    "neutral": {"head": 90, "eye_ud": 90, "eye_lr": 90, "jaw": 90},
    "happy": {"head": 80, "eye_ud": 70, "jaw": 100},
    "surprised": {"head": 90, "eye_ud": 35, "jaw": 120},
    "thinking": {"head": 75, "eye_ud": 55, "eye_lr": 65, "jaw": 100},
    "sad": {"head": 105, "eye_ud": 130, "jaw": 80},
    "angry": {"head": 70, "eye_ud": 45, "jaw": 70},
}
SEQUENCE = ["neutral", "happy", "surprised", "thinking", "sad", "angry", "neutral"]
HOLD_S = 0.9


def simulate(limited_from=None):
    cur = {k: 90.0 for k in LIMITS}
    tgt = dict(cur)
    jaw_until, jaw_dir = -1.0, 0
    rows = []
    plan = [(i * HOLD_S, name) for i, name in enumerate(SEQUENCE * 2)]
    t, k = 0.0, 0
    while t < len(plan) * HOLD_S:
        while k < len(plan) and plan[k][0] <= t + 1e-9:
            for servo, ang in PRESETS[plan[k][1]].items():
                lo, hi = LIMITS[servo]
                tgt[servo] = min(hi, max(lo, ang))
                if servo == "jaw" and tgt["jaw"] != 90:
                    jaw_until, jaw_dir = t + JAW_MOVE_S, np.sign(tgt["jaw"] - 90)
            k += 1
        limited = limited_from is not None and t >= limited_from
        for s in ("eye_ud", "eye_lr", "head"):
            d = tgt[s] - cur[s]
            if s == "head":
                m = HEAD_MAX_DELTA / 3.0 if limited else HEAD_MAX_DELTA
                d = max(-m, min(m, d))
            cur[s] += d * SMOOTHING
        jaw_open = jaw_dir if t < jaw_until else 0
        name = plan[min(k, len(plan)) - 1][1]
        rows.append((t, cur["head"], tgt["head"], cur["eye_ud"], cur["eye_lr"], jaw_open, name, limited))
        t += STEP_S
    return rows


def check(rows_free, rows_lim):
    head_free = max(abs(a[1] - b[1]) for a, b in zip(rows_free, rows_free[1:]))
    head_lim = max(abs(a[1] - b[1]) for a, b in zip(rows_lim, rows_lim[1:]) if a[7])
    assert head_free <= HEAD_MAX_DELTA * SMOOTHING + 1e-6, head_free
    assert head_lim <= HEAD_MAX_DELTA / 3 * SMOOTHING + 1e-6, head_lim
    return head_free / STEP_S, head_lim / STEP_S


def make_gif(rows, out):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.animation import FuncAnimation, PillowWriter
    from matplotlib.patches import Circle, Ellipse, Rectangle

    t = np.array([r[0] for r in rows]); head = np.array([r[1] for r in rows]); htg = np.array([r[2] for r in rows])
    eud = np.array([r[3] for r in rows])
    plt.style.use("dark_background")
    fig = plt.figure(figsize=(9, 4.6), dpi=80)
    ax = fig.add_axes([0.01, 0.06, 0.42, 0.84]); ax.set_xlim(-1.6, 1.6); ax.set_ylim(-1.5, 1.6); ax.set_aspect("equal"); ax.axis("off")
    ax2 = fig.add_axes([0.52, 0.18, 0.45, 0.68])
    ax2.set_xlim(0, t[-1]); ax2.set_ylim(15, 170); ax2.set_xlabel("time (s)", fontsize=8); ax2.set_ylabel("angle (deg)", fontsize=8); ax2.tick_params(labelsize=7)
    half = len(SEQUENCE) * HOLD_S
    ax2.axvspan(half, t[-1], color="#ff3b3b", alpha=0.12)
    ax2.text(half + 0.1, 162, "current > 2.0 A: head slowed to 1/3", fontsize=7, color="#ff8080")
    tl, = ax2.plot([], [], "--", color="#888888", lw=1, label="head target")
    hl, = ax2.plot([], [], color="#ff9f1c", lw=2, label="head")
    el, = ax2.plot([], [], color="#00d4ff", lw=1.5, label="eyes up/down")
    ax2.legend(fontsize=7, loc="lower left", ncol=3)
    title = fig.text(0.22, 0.93, "", ha="center", fontsize=13, color="white")
    fig.text(0.01, 0.01, "Firmware motion rules and presets; animation, not footage.", fontsize=7, color="#aaaaaa")

    face = Ellipse((0, 0), 2.2, 2.6, fc="#2b2f3a", ec="#cfd8dc", lw=2); ax.add_patch(face)
    whites = [Circle((x, 0.35), 0.34, fc="white") for x in (-0.5, 0.5)]
    pupils = [Circle((x, 0.35), 0.14, fc="#111111") for x in (-0.5, 0.5)]
    mouth = Rectangle((-0.45, -0.75), 0.9, 0.08, fc="#ff6b6b")
    for p in whites + pupils + [mouth]:
        ax.add_patch(p)

    def frame(i):
        r = rows[i]
        _, h, _, ud, lr, jaw, name, lim = r
        yaw = (h - 90) / 75.0            # -1..1 across the head's range
        dx = -0.55 * yaw
        face.set_center((dx * 0.6, 0)); face.width = 2.2 * (1 - 0.25 * abs(yaw))
        ex = -(lr - 90) / 70.0 * 0.17; ey = -(ud - 90) / 60.0 * 0.17
        for w, p, x in zip(whites, pupils, (-0.5, 0.5)):
            w.set_center((x * (1 - 0.25 * abs(yaw)) + dx, 0.35)); p.set_center((x * (1 - 0.25 * abs(yaw)) + dx + ex, 0.35 + ey))
        mouth.set_xy((-0.45 + dx, -0.75 - (0.25 if jaw else 0))); mouth.set_height(0.08 + (0.3 if jaw else 0))
        title.set_text(name + ("  (current limit)" if lim else ""))
        tl.set_data(t[:i], htg[:i]); hl.set_data(t[:i], head[:i]); el.set_data(t[:i], eud[:i])
        return [face, mouth, tl, hl, el, title] + whites + pupils

    anim = FuncAnimation(fig, frame, frames=range(0, len(rows), 3), blit=False)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    anim.save(out, writer=PillowWriter(fps=20))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    free = simulate()
    lim = simulate(limited_from=len(SEQUENCE) * HOLD_S)
    v_free, v_lim = check(free, lim)
    print(f"head peak speed: {v_free:.0f} deg/s normal, {v_lim:.0f} deg/s under the current limit")
    if not a.check:
        out = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", "docs", "media", "expressions.gif"))
        make_gif(lim, out)
        print("wrote", out)
