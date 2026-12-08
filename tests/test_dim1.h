#ifndef TEST_DIM1_H
#define TEST_DIM1_H

/* The opt/dim1 picks' tests (DIM-1 ..), each in its own file; test_dim1()
 * (test_dim1.c) runs them all. */
void test_dim1(void);
void test_dim_table(void); /* DIM-1: test_dim1.c */
void test_dim_gates(void); /* DIM-2: test_dim2.c */
void test_dim_banner(void); /* DIM-18: test_dim18.c */
void test_dim_spawn(void); /* DIM-14: test_dim14.c */
void test_dim_weather(void); /* DIM-9: test_dim9.c */
void test_dim_story(void); /* DIM-12: test_dim12.c */
void test_dim_crop(void); /* DIM-17: test_dim17.c */
void test_dim_glass(void); /* DIM-5: test_dim5.c */
void test_dim_glass_cross(void); /* DIM-5: test_dim5_cross.c */
#include <stdint.h>
void test_dim_parts(const uint8_t *v1, long n1); /* DIM-1: test_dim1_new.c, given a v1 under.dat */

#endif
