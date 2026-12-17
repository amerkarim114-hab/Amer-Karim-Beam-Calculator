<!-- ak-author -->
<p align="center">
  <a href="https://eng-amer-karim.vercel.app"><img src="author.png" width="88" height="88" alt="Eng. Amer Karim"></a><br>
  <a href="https://eng-amer-karim.vercel.app"><b>Eng. Amer Karim</b> — Senior 2027 · One Day or One Day</a>
</p>

---

# Amer Karim Beam Calculator

A simply supported beam under point loads and uniformly distributed loads, in C11: reactions from statics, then shear, bending moment and deflection along the span. Written for the mechanics side of the Thanawiya physics and for first-year structural work.

[![CI](https://github.com/amerkarim114-hab/Amer-Karim-Beam-Calculator/actions/workflows/ci.yml/badge.svg)](https://github.com/amerkarim114-hab/Amer-Karim-Beam-Calculator/actions/workflows/ci.yml)

**Live demo:** https://amerkarim114-hab.github.io/Amer-Karim-Beam-Calculator/ - the bending moment along a 6 m beam under three load cases, plotted from the compiled program's own JSON.

## What it computes

For a beam of span `L` with constant `EI`:

- **Reactions** from statics alone: moments about the left support give `R_right = sum(P a) / L`, and `R_left` carries the rest.
- **Shear** `V(x)`: the left reaction minus every load to the left of `x`.
- **Bending moment** `M(x)`: `R_left x` minus the moment of every load to the left of `x`.
- **Deflection** `y(x)`: `M/EI` integrated twice with `y(0) = y(L) = 0`. The moment is piecewise linear between stations (the loads are point forces and uniform runs), so the trapezoid rule integrates it exactly, and Simpson's rule with the midpoint taken from the same quadratic integrates the slope exactly as well. That is why the deflection matches the closed-form answers to 1e-9 in the tests instead of only approximately.

Sign convention: loads positive downwards, sagging moment positive, deflection negative downwards.

## Build and run

```bash
make
./build/beam --span 6 --EI 2000 --point 12:3
```

```
Simply supported beam, span 6, EI 2000
  reactions: R_left = 6, R_right = 6, total load = 12
  max |M| = 18 at x = 3
  max sag = -0.027 at x = 3

         x              V              M                y
    0.0000              6              0                0
    3.0000              6             18           -0.027
    6.0000             -6              0                0
```

`--point P:a` adds a point load, `--udl w:a:b` a uniform load over a length, both repeatable. `--samples N` sets the number of stations (default 41). `--json` prints the same result as one JSON object, which is what the demo page reads.

Units are whatever you keep consistent: N and m, or kN and m. `EI` must be in the matching force times length squared.

## API

`src/beam.h` is the whole interface:

| Function | Purpose |
|---|---|
| `beam_init(&b, span, EI)` | start a beam |
| `beam_add_point_load(&b, P, a)` | add a downward point load |
| `beam_add_udl(&b, w, a, b)` | add a uniform load over `[a, b]` |
| `beam_reactions(&b, &summary)` | reactions, total load, and space for the extremes |
| `beam_shear(&b, x)` / `beam_moment(&b, x)` | values at one station |
| `beam_sample(&b, rows, count, &summary)` | fill a table of stations and the summary (max moment, max sag and where they occur) |

Every function returns a `BeamStatus`: `BEAM_OK` or a specific reason (`BEAM_ERR_SPAN`, `BEAM_ERR_EI`, `BEAM_ERR_LOAD`, `BEAM_ERR_CAPACITY`, `BEAM_ERR_SAMPLES`, `BEAM_ERR_NOMEM`). `beam_status_name` turns one into a message.

## Tests

```bash
make test
```

9056 checks in 7 groups, all passing. Each group compares against a closed-form answer:

- central point load: `R = P/2`, `M_max = PL/4`, `delta = PL^3/(48EI)`, zero moment at both supports, zero deflection at both ends;
- uniform load over the full span: `R = wL/2`, `M_max = wL^2/8`, `delta = 5wL^4/(384EI)`;
- eccentric point load at `a = 2` m: `R_left = Pb/L`, `R_right = Pa/L`, and the deflection under the load `Pa^2b^2/(3EIL)` to 1e-9 (the grid is chosen so a station sits exactly under the load);
- equilibrium: the reactions add up to the total load, the shear drops by the total load across the span, and the moment is zero at both supports;
- every error path;
- no NaN anywhere with loads sitting exactly on the supports;
- the original `beam(L, P, a, &RA, &RB, &Mmax)` interface, including the randomised equilibrium check the first version shipped with.

Two real bugs were caught by these tests while building this: the two reactions were swapped, and the eccentric-load deflection was being compared at the nearest grid point rather than under the load.

## CI

`.github/workflows/ci.yml` builds with GCC and Clang with `-Werror`, runs `make test`, then runs the compiled CLI and checks its JSON against theory: a central point load (`M_max = 18`, `delta = 0.027`), a full-span UDL (`M_max = 18`, `delta = 0.03375`), and a load outside the span, which must be rejected.

## History

The first version of this repository was a single `beam.c` with one function for a single point load, plus a `test.c`. It has been replaced by `src/beam.h`, `src/beam.c`, `src/main.c` and `tests/test_beam.c`, with the original `beam()` function kept under the same name and its test kept in the suite, so the old interface still compiles.

## Regenerating the demo data

```bash
make
python3 tools/gen_demo.py --index index.html
```

The script runs the compiled program for the three cases, checks each result against theory before writing it, and rewrites both `demo_data.json` and the data block inside `index.html`.

## Licence

MIT. See [LICENSE](LICENSE).
