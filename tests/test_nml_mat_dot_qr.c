#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "lib/nml.h"
#include "nml_test.h"

#define EDGE_TOLERANCE 1e-11

static int check_dot_case(unsigned int rows, unsigned int inner, unsigned int cols, unsigned int seed) {
  nml_mat *a = nml_mat_new(rows, inner);
  nml_mat *b = nml_mat_new(inner, cols);
  unsigned int i, j, k;

  for(i = 0; i < rows; i++) {
    for(k = 0; k < inner; k++) {
      int v = (int)((i * 29u + k * 43u + seed * 11u) % 31u) - 15;
      a->data[i][k] = (double)v * 0.125;
    }
  }
  for(k = 0; k < inner; k++) {
    for(j = 0; j < cols; j++) {
      int v = (int)((k * 17u + j * 37u + seed * 7u) % 23u) - 11;
      b->data[k][j] = (double)v * 0.25;
    }
  }

  nml_mat *got = nml_mat_dot(a, b);
  if (got == NULL || got->num_rows != rows || got->num_cols != cols) {
    fprintf(stderr, "dot dimension failure %ux%ux%u\n", rows, inner, cols);
    return 1;
  }

  for(i = 0; i < rows; i++) {
    for(j = 0; j < cols; j++) {
      double expected = 0.0;
      for(k = 0; k < inner; k++) {
        expected += a->data[i][k] * b->data[k][j];
      }
      if (fabs(got->data[i][j] - expected) > EDGE_TOLERANCE) {
        fprintf(stderr, "dot mismatch %ux%ux%u [%u,%u]: expected=%.17g got=%.17g\n",
                rows, inner, cols, i, j, expected, got->data[i][j]);
        nml_mat_free(got);
        nml_mat_free(a);
        nml_mat_free(b);
        return 1;
      }
    }
  }

  nml_mat_free(got);
  nml_mat_free(a);
  nml_mat_free(b);
  return 0;
}

static int check_qr_case(unsigned int nrows, unsigned int ncols, unsigned int seed) {
  nml_mat *a = nml_mat_new(nrows, ncols);
  unsigned int i, j, k;

  for(i = 0; i < nrows; i++) {
    for(j = 0; j < ncols; j++) {
      int v = (int)((i * 37u + j * 17u + seed * 13u) % 19u) - 9;
      double val = (double)v * 0.125;
      if (i == j) {
        val += 20.0 + (double)(i % 7u) * 0.5;
      }
      a->data[i][j] = val;
    }
  }

  nml_mat_qr *qr = nml_mat_qr_solve(a);
  if (qr == NULL) {
    fprintf(stderr, "qr returned NULL for %ux%u\n", nrows, ncols);
    nml_mat_free(a);
    return 1;
  }

  /* Verify R is upper triangular (strictly below diagonal is 0) */
  for(i = 1; i < nrows; i++) {
    unsigned int lim = (i < ncols) ? i : ncols;
    for(j = 0; j < lim; j++) {
      if (fabs(qr->R->data[i][j]) > EDGE_TOLERANCE) {
        fprintf(stderr, "qr R not upper triangular %ux%u [%u,%u]=%.17g\n",
                nrows, ncols, i, j, qr->R->data[i][j]);
        nml_mat_qr_free(qr);
        nml_mat_free(a);
        return 1;
      }
    }
  }

  /* Verify Q * R == A (using upper ncols x ncols block of R) */
  for(i = 0; i < nrows; i++) {
    for(j = 0; j < ncols; j++) {
      double acc = 0.0;
      for(k = 0; k < ncols; k++) {
        acc += qr->Q->data[i][k] * qr->R->data[k][j];
      }
      if (fabs(acc - a->data[i][j]) > EDGE_TOLERANCE) {
        fprintf(stderr, "qr Q*R mismatch %ux%u [%u,%u]: expected=%.17g got=%.17g\n",
                nrows, ncols, i, j, a->data[i][j], acc);
        nml_mat_qr_free(qr);
        nml_mat_free(a);
        return 1;
      }
    }
  }

  /* Verify Q^T * Q == I_ncols */
  for(i = 0; i < ncols; i++) {
    for(j = 0; j < ncols; j++) {
      double dot = 0.0;
      for(k = 0; k < nrows; k++) {
        dot += qr->Q->data[k][i] * qr->Q->data[k][j];
      }
      double expected = (i == j) ? 1.0 : 0.0;
      if (fabs(dot - expected) > EDGE_TOLERANCE) {
        fprintf(stderr, "qr Q^T*Q mismatch %ux%u [%u,%u]: expected=%.17g got=%.17g\n",
                nrows, ncols, i, j, expected, dot);
        nml_mat_qr_free(qr);
        nml_mat_free(a);
        return 1;
      }
    }
  }

  nml_mat_qr_free(qr);
  nml_mat_free(a);
  return 0;
}

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;

  /* Dimension mismatch guard in nml_mat_dot */
  nml_mat *bad_a = nml_mat_new(2, 3);
  nml_mat *bad_b = nml_mat_new(4, 2);
  if (nml_mat_dot(bad_a, bad_b) != NULL) {
    fprintf(stderr, "expected NULL on dimension mismatch\n");
    return -1;
  }
  nml_mat_free(bad_a);
  nml_mat_free(bad_b);

  /* nml_mat_dot shapes covering r_cols==1 fast path and general i-k-j path */
  const unsigned int dot_shapes[][3] = {
    {1, 1, 1}, {5, 7, 1}, {64, 64, 1},
    {1, 7, 5}, {4, 4, 4}, {5, 7, 3}, {15, 17, 13}, {33, 19, 29}
  };
  unsigned int c;
  for(c = 0; c < sizeof(dot_shapes) / sizeof(dot_shapes[0]); c++) {
    if (check_dot_case(dot_shapes[c][0], dot_shapes[c][1], dot_shapes[c][2], c + 1)) {
      return -1;
    }
  }

  /* nml_mat_qr_solve shapes: 1x1, small, odd, tall rectangular, medium */
  const unsigned int qr_shapes[][2] = {
    {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {7, 7}, {8, 8}, {16, 8}, {31, 13}, {33, 33}
  };
  for(c = 0; c < sizeof(qr_shapes) / sizeof(qr_shapes[0]); c++) {
    if (check_qr_case(qr_shapes[c][0], qr_shapes[c][1], c + 1)) {
      return -1;
    }
  }

  printf("test_nml_mat_dot_qr: PASS\n");
  return 0;
}
