/* Amer Karim Beam Calculator - implementation. */
#include "beam.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const char *beam_status_name(BeamStatus st) {
    switch (st) {
        case BEAM_OK: return "ok";
        case BEAM_ERR_SPAN: return "span must be positive";
        case BEAM_ERR_EI: return "EI must be positive";
        case BEAM_ERR_LOAD: return "load outside the span or bad length";
        case BEAM_ERR_CAPACITY: return "too many loads";
        case BEAM_ERR_SAMPLES: return "need at least 2 samples";
        case BEAM_ERR_NOMEM: return "out of memory";
    }
    return "unknown";
}

void beam_init(Beam *b, double span, double EI) {
    memset(b, 0, sizeof(*b));
    b->span = span;
    b->EI = EI;
}

BeamStatus beam_add_point_load(Beam *b, double P, double a) {
    if (b->nPoints >= BEAM_MAX_LOADS) return BEAM_ERR_CAPACITY;
    if (!(a >= 0.0 && a <= b->span)) return BEAM_ERR_LOAD;
    if (!isfinite(P)) return BEAM_ERR_LOAD;
    b->points[b->nPoints].P = P;
    b->points[b->nPoints].a = a;
    b->nPoints++;
    return BEAM_OK;
}

BeamStatus beam_add_udl(Beam *b, double w, double a, double bEnd) {
    if (b->nUDLs >= BEAM_MAX_LOADS) return BEAM_ERR_CAPACITY;
    if (!(a >= 0.0 && bEnd <= b->span && bEnd > a)) return BEAM_ERR_LOAD;
    if (!isfinite(w)) return BEAM_ERR_LOAD;
    b->udls[b->nUDLs].w = w;
    b->udls[b->nUDLs].a = a;
    b->udls[b->nUDLs].b = bEnd;
    b->nUDLs++;
    return BEAM_OK;
}

BeamStatus beam_reactions(const Beam *b, BeamSummary *out) {
    if (!(b->span > 0.0)) return BEAM_ERR_SPAN;
    if (!(b->EI > 0.0)) return BEAM_ERR_EI;

    double total = 0.0;
    double momentAboutLeft = 0.0;  /* of the downward loads */
    for (size_t i = 0; i < b->nPoints; i++) {
        total += b->points[i].P;
        momentAboutLeft += b->points[i].P * b->points[i].a;
    }
    for (size_t i = 0; i < b->nUDLs; i++) {
        const BeamUDL *u = &b->udls[i];
        const double len = u->b - u->a;
        const double force = u->w * len;
        total += force;
        momentAboutLeft += force * (u->a + len / 2.0);
    }

    out->totalLoad = total;
    /* Moments about the left support: sum(P a) = R_right L, so the right reaction
     * is that sum over the span and the left one carries the remainder. */
    out->R_right = momentAboutLeft / b->span;
    out->R_left = total - out->R_right;
    out->M_max = 0.0;
    out->M_max_x = 0.0;
    out->y_max = 0.0;
    out->y_max_x = 0.0;
    return BEAM_OK;
}

double beam_shear(const Beam *b, double x) {
    BeamSummary s;
    if (beam_reactions(b, &s) != BEAM_OK) return 0.0;
    double V = s.R_left;  /* upward reaction at the left support */
    for (size_t i = 0; i < b->nPoints; i++) {
        if (x > b->points[i].a) V -= b->points[i].P;  /* downward load */
    }
    for (size_t i = 0; i < b->nUDLs; i++) {
        const BeamUDL *u = &b->udls[i];
        if (x <= u->a) continue;
        const double end = (x < u->b) ? x : u->b;
        V -= u->w * (end - u->a);
    }
    return V;
}

double beam_moment(const Beam *b, double x) {
    BeamSummary s;
    if (beam_reactions(b, &s) != BEAM_OK) return 0.0;
    double M = s.R_left * x;
    for (size_t i = 0; i < b->nPoints; i++) {
        if (x > b->points[i].a) M -= b->points[i].P * (x - b->points[i].a);
    }
    for (size_t i = 0; i < b->nUDLs; i++) {
        const BeamUDL *u = &b->udls[i];
        if (x <= u->a) continue;
        const double end = (x < u->b) ? x : u->b;
        const double len = end - u->a;
        M -= u->w * len * (x - (u->a + len / 2.0));
    }
    return M;
}

void beam(double L, double P, double a, double *RA, double *RB, double *Mmax) {
    Beam b;
    beam_init(&b, L, 1.0);  /* EI does not enter statics */
    BeamSummary s;
    if (beam_add_point_load(&b, P, a) != BEAM_OK || beam_reactions(&b, &s) != BEAM_OK) {
        if (RA) *RA = 0.0;
        if (RB) *RB = 0.0;
        if (Mmax) *Mmax = 0.0;
        return;
    }
    if (RA) *RA = s.R_left;
    if (RB) *RB = s.R_right;
    if (Mmax) *Mmax = s.R_left * a;
}

BeamStatus beam_sample(const Beam *b, BeamSample *out, size_t count, BeamSummary *summary) {
    if (count < 2) return BEAM_ERR_SAMPLES;
    BeamSummary s;
    BeamStatus st = beam_reactions(b, &s);
    if (st != BEAM_OK) return st;

    const double L = b->span;
    const double h = L / (double)(count - 1);

    double *kappa = malloc(count * sizeof(double));
    double *slope = malloc(count * sizeof(double));
    double *yRaw = malloc(count * sizeof(double));
    if (!kappa || !slope || !yRaw) {
        free(kappa);
        free(slope);
        free(yRaw);
        return BEAM_ERR_NOMEM;
    }

    /* Curvature kappa = M/EI. Between two samples the moment is linear (the loads
     * are point forces and uniform runs), so the trapezoid rule integrates it
     * exactly and the slope comes out exact up to rounding. */
    for (size_t i = 0; i < count; i++) {
        const double x = (double)i * h;
        kappa[i] = beam_moment(b, x) / b->EI;
    }
    slope[0] = 0.0;
    for (size_t i = 1; i < count; i++) {
        slope[i] = slope[i - 1] + 0.5 * (kappa[i - 1] + kappa[i]) * h;
    }

    /* The slope is piecewise quadratic, so Simpson's rule with the midpoint taken
     * from the same quadratic integrates it exactly as well. */
    yRaw[0] = 0.0;
    for (size_t i = 1; i < count; i++) {
        const double s0 = slope[i - 1];
        const double s1 = slope[i];
        const double sMid = s0 + h * (3.0 * kappa[i - 1] + kappa[i]) / 8.0;
        yRaw[i] = yRaw[i - 1] + h / 6.0 * (s0 + 4.0 * sMid + s1);
    }

    /* Rigid-body rotation chosen so the deflection is zero at the right support. */
    const double slope0 = -yRaw[count - 1] / L;

    for (size_t i = 0; i < count; i++) {
        const double x = (double)i * h;
        out[i].x = x;
        out[i].V = beam_shear(b, x);
        out[i].M = beam_moment(b, x);
        out[i].y = yRaw[i] + slope0 * x;
        if (fabs(out[i].M) > fabs(s.M_max)) {
            s.M_max = out[i].M;
            s.M_max_x = x;
        }
        if (out[i].y < s.y_max) {
            s.y_max = out[i].y;
            s.y_max_x = x;
        }
    }
    free(kappa);
    free(slope);
    free(yRaw);
    if (summary) *summary = s;
    return BEAM_OK;
}
