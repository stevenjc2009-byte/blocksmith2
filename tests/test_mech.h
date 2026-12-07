#ifndef TEST_MECH_H
#define TEST_MECH_H

/* The v0.4.0 mechanics picks (MECH-n): test_mech() calls each group. */
void test_mech(void);
void test_mech_grace(void); /* MECH-30 (test_mech_grace.c) */
void test_mech_exert(void); /* MECH-2, MECH-4 (test_mech_exert.c) */
void test_mech_food(void); /* MECH-13, MECH-14 (test_mech_food.c) */

#endif
