#pragma once
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <vector>
namespace nv {
struct Point { double x=0,y=0; Point operator+(Point p) const{return {x+p.x,y+p.y};} Point operator-(Point p) const{return {x-p.x,y-p.y};} Point operator*(double s) const{return {x*s,y*s};} };
inline double distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
inline double area(const std::vector<Point>& p){if(p.size()<3)return 0;double s=0;for(size_t i=1;i+1<p.size();++i){auto a=p[i]-p[0],b=p[i+1]-p[0];s+=a.x*b.y-a.y*b.x;}return std::abs(s)*0.5;}
inline Point rotate(Point p,Point b,double radians){auto d=p-b;return b+Point{d.x*std::cos(radians)-d.y*std::sin(radians),d.x*std::sin(radians)+d.y*std::cos(radians)};}
inline double segmentDistance(Point p,Point a,Point b){auto d=b-a;double l=d.x*d.x+d.y*d.y;if(l==0)return distance(p,a);auto v=p-a;double t=(v.x*d.x+v.y*d.y)/l;t=std::max(0.0,std::min(1.0,t));return distance(p,a+d*t);}
}
