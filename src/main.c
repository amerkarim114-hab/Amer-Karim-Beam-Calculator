/* beam - command line front end for the Amer Karim Beam Calculator.
 *
 *   beam --span 6 --EI 2000 --point 12:3
 *   beam --span 6 --EI 2000 --udl 4:0:6 --samples 13
 *   beam --span 6 --EI 2000 --point 8:1.5 --udl 3:2:4.5 --json
 *
 * Loads: --point P:a (force P at x = a) and --udl w:a:b (intensity w from a to b),
 * both positive downwards. Units are the caller's: keep them consistent.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "beam.h"

typedef struct {
    double span;
    double EI;
    int samples;
    int json;
    const char *points[BEAM_MAX_LOADS];
    int nPoints;
    const char *udls[BEAM_MAX_LOADS];
    int nUDLs;
} Args;

static void usage(void) {
    puts(
        "usage: beam --span L --EI EI [--point P:a]... [--udl w:a:b]... [--samples N] [--json]\n"
        "\n"
        "Simply supported beam: reactions, shear, bending moment and deflection.\n"
        "Loads are positive downwards. --samples sets the number of stations (>= 2).");
}

/* Splits "12:3" or "4:0:6" in place into up to three doubles. */
static int parse_triple(char *text, double *out, int want) {
    int n = 0;
    char *p = text;
    while (n < want) {
        out[n++] = atof(p);
        char *colon = strchr(p, ':');
        if (!colon) break;
        *colon = '\0';
        p = colon + 1;
    }
    return n == want;
}

int main(int argc, char **argv) {
    Args a;
    memset(&a, 0, sizeof(a));
    a.span = 0.0;
    a.EI = 0.0;
    a.samples = 41;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--span") == 0 && i + 1 < argc) {
            a.span = atof(argv[++i]);
        } else if (strcmp(argv[i], "--EI") == 0 && i + 1 < argc) {
            a.EI = atof(argv[++i]);
        } else if (strcmp(argv[i], "--samples") == 0 && i + 1 < argc) {
            a.samples = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--point") == 0 && i + 1 < argc) {
            if (a.nPoints >= BEAM_MAX_LOADS) {
                fprintf(stderr, "error: too many point loads\n");
                return 2;
            }
            a.points[a.nPoints++] = argv[++i];
        } else if (strcmp(argv[i], "--udl") == 0 && i + 1 < argc) {
            if (a.nUDLs >= BEAM_MAX_LOADS) {
                fprintf(stderr, "error: too many distributed loads\n");
                return 2;
            }
            a.udls[a.nUDLs++] = argv[++i];
        } else if (strcmp(argv[i], "--json") == 0) {
            a.json = 1;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage();
            return 0;
        } else {
            fprintf(stderr, "error: unknown argument %s\n", argv[i]);
            usage();
            return 2;
        }
    }

    if (!(a.span > 0.0) || !(a.EI > 0.0)) {
        fprintf(stderr, "error: --span and --EI are required and must be positive\n");
        return 2;
    }
    if (a.samples < 2) {
        fprintf(stderr, "error: --samples must be at least 2\n");
        return 2;
    }

    Beam b;
    beam_init(&b, a.span, a.EI);

    /* Copy the argument text: parse_triple writes into it. */
    char buf[128];
    for (int i = 0; i < a.nPoints; i++) {
        double v[2];
        snprintf(buf, sizeof buf, "%s", a.points[i]);
        if (!parse_triple(buf, v, 2)) {
            fprintf(stderr, "error: --point needs P:a, got %s\n", a.points[i]);
            return 2;
        }
        BeamStatus st = beam_add_point_load(&b, v[0], v[1]);
        if (st != BEAM_OK) {
            fprintf(stderr, "error: point load %s: %s\n", a.points[i], beam_status_name(st));
            return 2;
        }
    }
    for (int i = 0; i < a.nUDLs; i++) {
        double v[3];
        snprintf(buf, sizeof buf, "%s", a.udls[i]);
        if (!parse_triple(buf, v, 3)) {
            fprintf(stderr, "error: --udl needs w:a:b, got %s\n", a.udls[i]);
            return 2;
        }
        BeamStatus st = beam_add_udl(&b, v[0], v[1], v[2]);
        if (st != BEAM_OK) {
            fprintf(stderr, "error: udl %s: %s\n", a.udls[i], beam_status_name(st));
            return 2;
        }
    }

    BeamSample *rows = malloc((size_t)a.samples * sizeof(BeamSample));
    if (!rows) {
        fprintf(stderr, "error: out of memory\n");
        return 1;
    }
    BeamSummary s;
    BeamStatus st = beam_sample(&b, rows, (size_t)a.samples, &s);
    if (st != BEAM_OK) {
        fprintf(stderr, "error: %s\n", beam_status_name(st));
        free(rows);
        return 1;
    }

    if (a.json) {
        printf("{\"span\":%.17g,\"EI\":%.17g,\"R_left\":%.17g,\"R_right\":%.17g,"
               "\"totalLoad\":%.17g,\"M_max\":%.17g,\"M_max_x\":%.17g,\"y_max\":%.17g,"
               "\"y_max_x\":%.17g,\"samples\":[",
               b.span, b.EI, s.R_left, s.R_right, s.totalLoad, s.M_max, s.M_max_x, s.y_max,
               s.y_max_x);
        for (int i = 0; i < a.samples; i++) {
            printf("%s{\"x\":%.10f,\"V\":%.10f,\"M\":%.10f,\"y\":%.12g}", (i ? "," : ""),
                   rows[i].x, rows[i].V, rows[i].M, rows[i].y);
        }
        printf("]}\n");
        free(rows);
        return 0;
    }

    printf("Simply supported beam, span %.4g, EI %.6g\n", b.span, b.EI);
    printf("  reactions: R_left = %.6g, R_right = %.6g, total load = %.6g\n", s.R_left, s.R_right,
           s.totalLoad);
    printf("  max |M| = %.6g at x = %.4g\n", s.M_max, s.M_max_x);
    printf("  max sag = %.6g at x = %.4g\n", s.y_max, s.y_max_x);
    printf("\n%10s %14s %14s %16s\n", "x", "V", "M", "y");
    for (int i = 0; i < a.samples; i++) {
        printf("%10.4f %14.6g %14.6g %16.6g\n", rows[i].x, rows[i].V, rows[i].M, rows[i].y);
    }
    free(rows);
    return 0;
}
