/* Amer Karim Beam Calculator - simply supported beam analysis in C.
 *
 * Loads: point loads (P at x = a) and uniformly distributed loads (w over [a, b]).
 * Output: reactions, shear V(x), bending moment M(x) and deflection y(x) for a
 * constant EI, sampled on a grid the caller chooses.
 *
 * Sign convention: upward forces positive, sagging moment positive, downward
 * deflection negative. Units are whatever the caller uses consistently
 * (N and m, or kN and m - the results carry the same units through).
 */
#ifndef BEAM_H
#define BEAM_H

#include <stddef.h>

typedef enum {
    BEAM_OK = 0,
    BEAM_ERR_SPAN,        /* span must be positive */
    BEAM_ERR_EI,          /* EI must be positive */
    BEAM_ERR_LOAD,        /* load outside the span, or a negative length */
    BEAM_ERR_CAPACITY,    /* more loads than the fixed capacity allows */
    BEAM_ERR_SAMPLES,     /* sample count too small */
    BEAM_ERR_NOMEM        /* allocation failed */
} BeamStatus;

const char *beam_status_name(BeamStatus st);

#define BEAM_MAX_LOADS 64

typedef struct {
    double P;  /* magnitude, positive downward (N) */
    double a;  /* position from the left support (m) */
} BeamPointLoad;

typedef struct {
    double w;  /* intensity, positive downward (N/m) */
    double a;  /* start of the loaded length (m) */
    double b;  /* end of the loaded length (m), b > a */
} BeamUDL;

typedef struct {
    double span;   /* L, m */
    double EI;     /* flexural rigidity, N m^2 */

    BeamPointLoad points[BEAM_MAX_LOADS];
    size_t nPoints;

    BeamUDL udls[BEAM_MAX_LOADS];
    size_t nUDLs;
} Beam;

/* A sampled result row. */
typedef struct {
    double x;  /* position along the span */
    double V;  /* shear force */
    double M;  /* bending moment */
    double y;  /* deflection, negative downwards */
} BeamSample;

typedef struct {
    double R_left;   /* reaction at x = 0 */
    double R_right;  /* reaction at x = L */
    double totalLoad;
    double M_max;    /* largest |M| on the grid */
    double M_max_x;  /* where it occurs */
    double y_max;    /* most negative deflection (largest sag) */
    double y_max_x;
} BeamSummary;

void beam_init(Beam *b, double span, double EI);
BeamStatus beam_add_point_load(Beam *b, double P, double a);
BeamStatus beam_add_udl(Beam *b, double w, double a, double bEnd);

/* Reactions from statics alone: sum F = 0 and moment about the left support = 0. */
BeamStatus beam_reactions(const Beam *b, BeamSummary *out);

/* Shear and moment at one station, from the load definition (no integration). */
double beam_shear(const Beam *b, double x);
double beam_moment(const Beam *b, double x);

/* Sample shear, moment and deflection on `count` equally spaced stations.
 * Deflection comes from integrating M/EI twice with y(0) = y(L) = 0, which is
 * exact in the limit of small steps and is checked against closed-form answers
 * in the test suite. `out` must hold `count` rows. */
BeamStatus beam_sample(const Beam *b, BeamSample *out, size_t count, BeamSummary *summary);

/* The original one-line interface, kept so callers written against the first
 * version of this repository still compile: a single point load P at a on a
 * simply supported beam. Writes the reactions and the maximum bending moment
 * (which for a single point load is R_left * a). Prefer the Beam API above. */
void beam(double L, double P, double a, double *RA, double *RB, double *Mmax);

#endif /* BEAM_H */
