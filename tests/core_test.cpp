#include "core.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"failed: "<<#x<<'\n';return 1;}}while(0)
int main(){CHECK(parse("1 20 0 10"));CHECK(!parse("0 20 0 10"));CHECK(!parse("1 101 0 10"));CHECK(!parse("1 20 -1 10"));CHECK(!parse("1 20 0 10 trailing"));Window w;for(int i=0;i<8;++i)CHECK(!w.update({1,20,0,10}));CHECK(w.update({1,20,0,40}));CHECK(!w.update({1,99,0,250}));CHECK(!w.update({1,20,0,10}));CHECK(w.update({1,99,0,10}));Stats s;s.observe(20);s.observe(1000000);CHECK(s.metrics().find("telemetry_processing_seconds_count 2")!=std::string::npos);}
