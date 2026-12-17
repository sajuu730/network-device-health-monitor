#include <utility>
#include <boost/asio.hpp>
#include "core.hpp"
#include "outbox.hpp"
#include <iostream>
#include <memory>
#include <vector>
using namespace boost::asio; using ip::udp; using ip::tcp;
using Clock=std::chrono::steady_clock;
class Collector {
 io_context io; udp::socket sock; tcp::acceptor http; signal_set signals;
 std::array<char,2048> buf{}; udp::endpoint peer;
 struct Shard { std::unique_ptr<thread_pool> pool; std::unordered_map<uint64_t,Window> state; };
 std::vector<Shard> shards; Stats stats; Outbox outbox; static constexpr uint64_t limit=65536, device_limit=1000000;
 void receive(){ sock.async_receive_from(buffer(buf),peer,[this](boost::system::error_code ec,size_t n){
  if(ec){ if(ec==error::operation_aborted || !sock.is_open())return; ++stats.received; ++stats.invalid; receive(); return; }
  auto start=Clock::now(); ++stats.received;
  auto e=parse(std::string_view(buf.data(),n));
  if(!e) ++stats.invalid;
  else if(stats.pending.load()>=limit) ++stats.dropped;
  else { ++stats.pending; auto& shard=shards[e->device%shards.size()]; post(*shard.pool,[this,&shard,e=*e,start]{
   auto it=shard.state.find(e.device); if(it==shard.state.end()) {
    auto old=stats.devices.fetch_add(1); if(old>=device_limit){--stats.devices;++stats.dropped;--stats.pending;return;}
    it=shard.state.try_emplace(e.device).first;
   }
   if(it->second.update(e)) { ++stats.alerts; if(!outbox.append(e)) ++stats.outbox_errors; }
   stats.observe(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()); ++stats.processed; --stats.pending;
  }); }
  receive();
 }); }
 struct Session:std::enable_shared_from_this<Session>{ tcp::socket s; steady_timer timer; std::string header; std::string response; Stats& stats;
  Session(tcp::socket x,Stats& st):s(std::move(x)),timer(s.get_executor()),stats(st){}
  void run(){auto self=shared_from_this();timer.expires_after(std::chrono::seconds(3));timer.async_wait([self](auto ec){if(!ec){boost::system::error_code ignored;self->s.close(ignored);}}); async_read_until(s,dynamic_buffer(header,4096),"\r\n\r\n",[self](auto ec,size_t n){if(ec){self->timer.cancel();return;}std::string req=self->header.substr(0,n);bool ok=req.starts_with("GET /metrics ")||req.starts_with("GET /health ");std::string body=req.starts_with("GET /metrics ")?self->stats.metrics():ok?"ok\n":"not found\n";self->response=std::string("HTTP/1.1 ")+(ok?"200 OK":"404 Not Found")+"\r\nContent-Type: text/plain\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;async_write(self->s,buffer(self->response),[self](auto,size_t){self->timer.cancel();boost::system::error_code ignored;self->s.close(ignored);});});}
 };
 void accept(){http.async_accept([this](auto ec,tcp::socket s){if(!ec)std::make_shared<Session>(std::move(s),stats)->run();if(http.is_open())accept();});}
 public: Collector(unsigned port,unsigned metrics,unsigned workers):sock(io,udp::endpoint(udp::v4(),port)),http(io,tcp::endpoint(tcp::v4(),metrics)),signals(io,SIGINT,SIGTERM),shards(workers){sock.set_option(socket_base::receive_buffer_size(4*1024*1024));for(auto& s:shards)s.pool=std::make_unique<thread_pool>(1);}
 void run(){signals.async_wait([this](auto,int){sock.close();http.close();io.stop();});receive();accept();io.run();for(auto& s:shards)s.pool->join();std::cout<<stats.metrics();}
};
int main(int argc,char** argv){try{unsigned p=argc>1?std::stoul(argv[1]):9000,m=argc>2?std::stoul(argv[2]):9100,w=argc>3?std::stoul(argv[3]):4;if(!p||p>65535||!m||m>65535||!w||w>128) return 2;Collector(p,m,w).run();}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
