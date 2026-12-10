/**
 * @file   diff.c
 * @author Zhu Dengda (zhudengda@mail.iggcas.ac.cn)
 * @date   2023-03
 * 
*/


#include "fmm/diff.h"

void get_diff_odr1(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff)
{
    get_diff_odr_inline(1, pt, h, acoef, bcoef, diff);
}

void get_diff_odr2(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff)
{
    get_diff_odr_inline(2, pt, h, acoef, bcoef, diff);
}

void get_diff_odr3(const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff)
{
    get_diff_odr_inline(3, pt, h, acoef, bcoef, diff);
}

void get_diff_odr123(size_t odr, const real_t *pt, real_t h, real_t *acoef, real_t *bcoef, real_t *diff)
{
    get_diff_odr_inline(odr, pt, h, acoef, bcoef, diff);
}
