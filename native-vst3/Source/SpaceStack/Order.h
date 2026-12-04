#pragma once
#include "Quality.h"
#include <array>
#include <algorithm>
struct Order{
 static constexpr int capacity=16;
 std::array<int,capacity> ids{},kind{};int count=0;int factor=2;bool locked=false;
 int index(int id)const{for(int i=0;i<count;i++)if(ids[i]==id)return i;return -1;}
 int freeId()const{for(int i=0;i<capacity;i++)if(index(i)<0)return i;return -1;}
 bool add(int id,int type){if(id<0||id>=capacity||type<0||type>14||index(id)>=0)return false;kind[id]=type;ids[count++]=id;return true;}
 void remove(int id){int i=index(id);if(i<0)return;for(;i<count-1;i++)ids[i]=ids[i+1];--count;}
 void move(int id,int to){int i=index(id);if(i<0||to<0||to>=count)return;while(i!=to){int j=i+(to>i?1:-1);std::swap(ids[i],ids[j]);i=j;}}
 int latency()const{int n=0;for(int i=0;i<count;i++){int k=kind[ids[i]];n+=k==0?31:k==2?128:k==3?quality::latency(factor):0;}return n;}
 template<class Fn>void each(Fn fn)const{for(int i=0;i<count;i++)fn(ids[i],kind[ids[i]]);}
};
