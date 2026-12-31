"""Short replay using exact rational arithmetic and Python's standard library."""

import json
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def dot(x, y):
    return sum(a * b for a, b in zip(x, y, strict=True))


def norm(x):
    return sum(map(abs, x))


def normalized(pair, n):
    d, v = pair
    if (
        len(v) != n
        or type(d) is not int
        or d <= 0
        or not all(type(z) is int for z in v)
    ):
        raise ValueError("corrupt certificate vector")
    return [Fraction(x, d) for x in v]


def test(bank, n):
    q = bank["q"]
    if q != 2**40:
        raise ValueError("scale")
    rows = bank["filters"]
    if len(rows) != 48 // n - 1 or not all(len(h) == n for h in rows):
        raise ValueError("filter dimensions")
    knots = [Fraction(*k) for k in bank["knots"]]
    waves = [normalized(pair, n) for pair in bank["primal"]]
    if knots[0] != 0 or knots[-1] != 4 or knots != sorted(set(knots)):
        raise ValueError("missing endpoint or interval")
    for t, v in zip(knots, waves, strict=True):
        if (
            max(map(abs, v)) > 1
            or max(
                abs(p - 2 * r + s)
                for p, r, s in zip(v[:-2], v[1:-1], v[2:], strict=True)
            )
            > t
        ):
            raise ValueError(("infeasible signal", t))
    if len(bank["dual"]) != len(knots) - 1:
        raise ValueError("missing line")
    lines = []
    for i, duals in enumerate(bank["dual"]):
        bounds = []
        for k, (h, pair) in enumerate(zip(rows, duals, strict=True)):
            v = normalized(pair, 2 * n - 2)
            a, b = v[:n], v[n:]
            out = a[:]
            for j, r in enumerate(b):
                out[j] += r
                out[j + 1] -= 2 * r
                out[j + 2] += r
            if out != h:
                raise ValueError(("dual mismatch", i, k))
            u, z = norm(a), norm(b)
            for j in [i, i + 1]:
                if dot(h, waves[j]) != u + z * knots[j]:
                    raise ValueError(("failure to attain", n, k, i, j))
            bounds.append((u / q, z / q))
        lead = bounds[len(rows) // 2]
        for j in [i, i + 1]:
            t = knots[j]
            limit = lead[0] + t * lead[1]
            if limit < 1 or any(a + t * b > limit for a, b in bounds):
                raise ValueError(("phase dominance", i, j))
        lines.append(lead)
    # Conservative constants in the fast path. 1e-5 A each for the
    # implemented filter and the measurement of second differences.
    c, e, m, r = (1865, 1001, 3020, 251) if n == 12 else (2308, 1000, 4170, 631)
    chord = Fraction(e, 1000) if n == 12 else Fraction(10002, 10000)
    margin = Fraction(1, 100000)
    if (
        lines[0][1] > Fraction(m, 10000)
        or lines[0][0] + margin * (1 + lines[0][1]) > chord
    ):
        raise ValueError("chord rounding budget")
    for h in rows:
        if Fraction(norm(h), q) + margin > Fraction(c, 1000):
            raise ValueError("amplitude rounding budget")
        tail = norm(h[: n // 2 - 2]) + norm(h[n // 2 + 2 :])
        if Fraction(tail, q) + 2 * margin > Fraction(r, 1000):
            raise ValueError("four-tap budget")
    return knots, lines


if __name__ == "__main__":
    for n in [12, 24]:
        bank = json.loads((ROOT / f"bank{n}.json").read_text())
        knots, lines = test(bank, n)
        for lo, hi, (a, b) in zip(knots[:-1], knots[1:], lines, strict=True):
            print(n, lo, hi, a, b, float(a), float(b))
