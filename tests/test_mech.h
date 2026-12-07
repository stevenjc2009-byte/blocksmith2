#ifndef TEST_MECH_H
#define TEST_MECH_H

/* The v0.4.0 mechanics picks (MECH-n): test_mech() calls each group. */
void test_mech(void);
void test_mech_grace(void); /* MECH-30 (test_mech_grace.c) */
void test_mech_exert(void); /* MECH-2, MECH-4 (test_mech_exert.c) */
void test_mech_rules(void); /* MECH-1, MECH-27 (test_mech_rules.c) */
void test_mech_srv(void); /* MECH-1/27 on the server (test_mech_srv.c) */
void test_mech_safe(void); /* MECH-8 (test_mech_safe.c) */
void test_mech_save(void); /* MECH-1/27 in world.dat, the screen, server.cfg (test_mech_save.c) */
void test_mech_cook(void); /* MECH-12 (test_mech_cook.c) */
void test_mech_flash(void); /* MECH-3 (test_mech_flash.c) */
void test_mech_noise(void); /* MECH-7 (test_mech_noise.c) */
void test_mech_crop(void); /* MECH-15 (test_mech_crop.c) */
void test_mech_fish(void); /* MECH-16 (test_mech_fish.c) */
void test_mech_pets(void); /* MECH-29 (test_mech_pets.c) */
void test_mech_death(void); /* MECH-10 (test_mech_death.c) */
void test_mech_stats(void); /* MECH-24, MECH-26 (test_mech_stats.c) */
void test_mech_sell(void); /* MECH-19 (test_mech_sell.c) */
void test_mech_food(void); /* MECH-13, MECH-14 (test_mech_food.c) */

#endif
