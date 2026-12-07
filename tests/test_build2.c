#include "test.h"
#include "test_build2.h"

void test_build2(void)
{
    test_build2_tiles();
    test_piston(); /* BUILD-5 */
    test_hopper(); /* BUILD-6 */
    test_deco();   /* BUILD-4 */
}
