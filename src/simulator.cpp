#include <utility>
#include <boost/asio.hpp>
#include <chrono>
#include <iostream>
#include <thread>
#include <random>
using namespace boost::asio; using ip::udp; using Clock=std::chrono::steady_clock;
int main(int argc,char** argv){try{std::string host=argc>1?argv[1]:"127.0.0.1";unsigned port=argc>2?std::stoul(argv[2]):9000;uint64_t devices=argc>3?std::stoull(argv[3]):10000,rate=argc>4?std::stoull(argv[4]):20000,seconds=argc>5?std::stoull(argv[5]):10;if(!devices||!rate||!seconds||port>65535||!port||devices>1000000000||rate>10000000||seconds>86400)return 2;io_context io;udp::socket s(io,udp::v4());udp::resolver resolver(io);auto dest=*resolver.resolve(udp::v4(),host,std::to_string(port)).begin();std::mt19937 rng(42);auto start=Clock::now();uint64_t sent=0,failed=0;for(uint64_t i=0;i<rate*seconds;++i){auto id=i%devices+1;bool bad=i%997==0;auto msg=std::to_string(id)+" "+std::to_string(bad?98:20+rng()%45)+" "+std::to_string(bad?15:0)+" "+std::to_string(bad?250:5+rng()%20);boost::system::error_code ec;s.send_to(buffer(msg),dest,0,ec);if(ec)++failed;else ++sent;if(i%32==31)std::this_thread::sleep_until(start+std::chrono::nanoseconds((i+1)*1000000000ULL/rate));}std::cout<<"sent="<<sent<<" failed="<<failed<<" elapsed_seconds="<<std::chrono::duration<double>(Clock::now()-start).count()<<'\n';}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
