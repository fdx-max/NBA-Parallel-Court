#include "score.h"

int CalculatePoints(int two_p, int three_p, int ft)
{
    // 两分球每球 2 分，三分球每球 3 分，罚球每球 1 分。单场和赛季统计都复用这个规则。
    return two_p * 2 + three_p * 3 + ft;
}

