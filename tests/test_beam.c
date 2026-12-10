/* Test suite for the Amer Karim Beam Calculator.
 *
 * Each case compares the program against a closed-form answer from mechanics of
 * materials, so a sign error or a wrong reaction formula fails the build.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "beam.h"

static int g_failures = 0;
static int g_checks = 0;

static void check(int ok, const char *what, int line) {
    g_checks++;
    if (!ok) {
        g_failures++;
        printf("  FAIL line %d: %s\n", line, what);
    }
}

static void check_near(double got, double want, double tol, const char *what, int line) {
    g_checks++;
    if (!(fabs(got - want) <= tol)) {
        g_failures++;
        printf("  FAIL line %d: %s (got %.10g, want %.10g, tol %g)\n", line, what, got, want, tol);
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)
#define NEAR(got, want, tol) check_near((got), (want), (tol), #got, __LINE__)

#define SAMPLES 2001

static void test_central_point_load(void) {
    const double L = 6.0, P = 12.0, EI = 2000.0;
    Beam b;
    beam_init(&b, L, EI);
    CHECK(beam_add_point_load(&b, P, L / 2) == BEAM_OK);

    BeamSample *rows = malloc(SAMPLES * sizeof(BeamSample));
    BeamSummary s;
    CHECK(beam_sample(&b, rows, SAMPLES, &s) == BEAM_OK);

    NEAR(s.R_left, P / 2, 1e-9);
    NEAR(s.R_right, P / 2, 1e-9);
    NEAR(s.totalLoad, P, 1e-9);
    NEAR(s.M_max, P * L / 4.0, 1e-9);
    NEAR(s.M_max_x, L / 2, 0.01);
    NEAR(s.y_max, -P * L * L * L / (48.0 * EI), 1e-6);
    NEAR(s.y_max_x, L / 2, 0.02);

    NEAR(rows[0].M, 0.0, 1e-12);
    NEAR(rows[SAMPLES - 1].M, 0.0, 1e-9);
    NEAR(rows[0].V, s.R_left, 1e-9);
    NEAR(rows[0].y, 0.0, 1e-12);
    NEAR(rows[SAMPLES - 1].y, 0.0, 1e-9);
    free(rows);
}

static void test_udl_over_full_span(void) {
    const double L = 6.0, w = 4.0, EI = 2000.0;
    Beam b;
    beam_init(&b, L, EI);
    CHECK(beam_add_udl(&b, w, 0.0, L) == BEAM_OK);

    BeamSample *rows = malloc(SAMPLES * sizeof(BeamSample));
    BeamSummary s;
    CHECK(beam_sample(&b, rows, SAMPLES, &s) == BEAM_OK);

    NEAR(s.R_left, w * L / 2, 1e-9);
    NEAR(s.R_right, w * L / 2, 1e-9);
    NEAR(s.totalLoad, w * L, 1e-9);
    NEAR(s.M_max, w * L * L / 8.0, 1e-8);
    NEAR(s.y_max, -5.0 * w * pow(L, 4) / (384.0 * EI), 1e-6);
    free(rows);
}

static void test_eccentric_point_load(void) {
    const double L = 6.0, P = 10.0, a = 2.0, bLen = 4.0, EI = 5000.0;
    Beam b;
    beam_init(&b, L, EI);
    CHECK(beam_add_point_load(&b, P, a) == BEAM_OK);

    BeamSummary s;
    CHECK(beam_reactions(&b, &s) == BEAM_OK);
    NEAR(s.R_left, P * bLen / L, 1e-9);
    NEAR(s.R_right, P * a / L, 1e-9);
    NEAR(s.R_left + s.R_right, P, 1e-9);

    /* 3001 samples put a grid point exactly at the load (h = 0.002 m), so the
     * comparison is against the deflection under the load, not next to it. */
    const size_t n = 3001;
    BeamSample *rows = malloc(n * sizeof(BeamSample));
    CHECK(beam_sample(&b, rows, n, &s) == BEAM_OK);
    const double want = -P * a * a * bLen * bLen / (3.0 * EI * L);
    const size_t idx = 1000;
    NEAR(rows[idx].x, a, 1e-12);
    NEAR(rows[idx].y, want, 1e-9);
    free(rows);
}

static void test_equilibrium_and_signs(void) {
    const double L = 5.0, EI = 1000.0;
    Beam b;
    beam_init(&b, L, EI);
    CHECK(beam_add_point_load(&b, 8.0, 1.5) == BEAM_OK);
    CHECK(beam_add_udl(&b, 3.0, 2.0, 4.5) == BEAM_OK);

    BeamSummary s;
    CHECK(beam_reactions(&b, &s) == BEAM_OK);
    const double total = 8.0 + 3.0 * 2.5;
    NEAR(s.totalLoad, total, 1e-9);
    NEAR(s.R_left + s.R_right, total, 1e-9);
    NEAR(beam_shear(&b, 0.0) - beam_shear(&b, L), total, 1e-9);
    NEAR(beam_moment(&b, 0.0), 0.0, 1e-12);
    NEAR(beam_moment(&b, L), 0.0, 1e-9);
    CHECK(beam_moment(&b, 2.5) > 0.0);
}

static void test_errors(void) {
    Beam b;
    BeamSummary s;
    beam_init(&b, 0.0, 1000.0);
    CHECK(beam_reactions(&b, &s) == BEAM_ERR_SPAN);

    beam_init(&b, 4.0, 0.0);
    CHECK(beam_reactions(&b, &s) == BEAM_ERR_EI);

    beam_init(&b, 4.0, 1000.0);
    CHECK(beam_add_point_load(&b, 5.0, 5.0) == BEAM_ERR_LOAD);
    CHECK(beam_add_udl(&b, 5.0, 3.0, 2.0) == BEAM_ERR_LOAD);
    CHECK(beam_add_udl(&b, 5.0, 0.0, 6.0) == BEAM_ERR_LOAD);

    BeamSample row[1];
    CHECK(beam_sample(&b, row, 1, &s) == BEAM_ERR_SAMPLES);
    CHECK(beam_status_name(BEAM_ERR_SPAN) != NULL);
}

static void test_no_nan(void) {
    const double L = 7.5, EI = 3000.0;
    Beam b;
    beam_init(&b, L, EI);
    CHECK(beam_add_point_load(&b, 4.0, 0.0) == BEAM_OK);
    CHECK(beam_add_point_load(&b, 6.0, L) == BEAM_OK);
    CHECK(beam_add_udl(&b, 2.0, 1.0, 6.5) == BEAM_OK);

    BeamSample *rows = malloc(SAMPLES * sizeof(BeamSample));
    BeamSummary s;
    CHECK(beam_sample(&b, rows, SAMPLES, &s) == BEAM_OK);
    for (size_t i = 0; i < SAMPLES; i++) {
        CHECK(isfinite(rows[i].V));
        CHECK(isfinite(rows[i].M));
        CHECK(isfinite(rows[i].y));
    }
    NEAR(s.R_left + s.R_right, s.totalLoad, 1e-9);
    free(rows);
}

static void test_legacy_interface(void) {
    /* The first version of this repository exposed beam(L, P, a, &RA, &RB, &Mmax);
     * keep it working and keep its own test: a 10 m beam, 100 at midspan. */
    double A = 0.0, B = 0.0, M = 0.0;
    beam(10.0, 100.0, 5.0, &A, &B, &M);
    NEAR(A, 50.0, 1e-9);
    NEAR(B, 50.0, 1e-9);
    NEAR(M, 250.0, 1e-9);

    /* Randomised equilibrium, the same check the old test.c made. */
    srand(3);
    for (int i = 0; i < 1000; i++) {
        const double L = 1.0 + rand() % 50;
        const double P = 1.0 + rand() % 500;
        const double a = L * (rand() % 101) / 100.0;
        beam(L, P, a, &A, &B, &M);
        NEAR(A + B, P, 1e-9);
        NEAR(B * L, P * a, 1e-6);
        CHECK(M <= P * L / 4.0 + 1e-9);
    }
}

int main(void) {
    struct {
        const char *name;
        void (*fn)(void);
    } tests[] = {
        {"central point load", test_central_point_load},
        {"udl over full span", test_udl_over_full_span},
        {"eccentric point load", test_eccentric_point_load},
        {"equilibrium and signs", test_equilibrium_and_signs},
        {"error paths", test_errors},
        {"no NaN", test_no_nan},
        {"legacy one-line interface", test_legacy_interface},
    };
    const size_t n = sizeof(tests) / sizeof(tests[0]);
    for (size_t i = 0; i < n; i++) {
        const int before = g_failures;
        tests[i].fn();
        printf("%s %s\n", (g_failures == before) ? "ok  " : "FAIL", tests[i].name);
    }
    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
