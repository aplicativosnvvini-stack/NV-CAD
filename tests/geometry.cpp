#include <algorithm>
#include "geometry.h"
int main(){using namespace nv; Point a{750000,7100000};std::vector<Point> p{a,a+Point{15,0},a+Point{15,30},a+Point{0,30}};if(std::abs(area(p)-450)>1e-8)return 1;if(std::abs(distance(p[0],p[2])-std::hypot(15.,30.))>1e-8)return 2;if(distance(rotate({1,0},{0,0},std::acos(-1.)/2),{0,1})>1e-9)return 3;return 0;}
