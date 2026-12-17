#pragma once
#include <array>
#include <charconv>
#include <string_view>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <optional>
#include <algorithm>
struct Event { uint64_t device; double cpu; uint64_t errors; double latency; };
inline std::optional<Event> parse(std::string_view s) {
 Event e{};
 auto field=[&](auto& value) {
  auto begin=s.find_first_not_of(" \t\r\n");
  if(begin==std::string_view::npos)return false;
  s.remove_prefix(begin);
  auto end=s.find_first_of(" \t\r\n");
  auto token=s.substr(0,end);
  auto result=std::from_chars(token.data(),token.data()+token.size(),value);
  s.remove_prefix(token.size());
  return result.ec==std::errc{} && result.ptr==token.data()+token.size();
 };
 if(!field(e.device)||!field(e.cpu)||!field(e.errors)||!field(e.latency)||
 s.find_first_not_of(" \t\r\n")!=std::string_view::npos||
 e.device==0||e.device>1000000000||e.errors>1000000000||
 !std::isfinite(e.cpu)||!std::isfinite(e.latency)||e.cpu<0||e.cpu>100||e.latency<0||e.latency>600000)return {};
 return e;
}
struct Window {
 std::array<double,16> samples{}; size_t count=0,pos=0; double sum=0; bool active=false;
 bool update(const Event& e) {
  bool abnormal=e.cpu>=90 || e.errors>=10 || e.latency>=200 || (count>=8 && e.latency>2.5*(sum/count) && e.latency>30);
  if(count==samples.size()) sum-=samples[pos]; else ++count;
  samples[pos]=e.latency; sum+=e.latency; pos=(pos+1)%samples.size();
  bool raised=abnormal&&!active; active=abnormal; return raised;
 }
};
struct Stats {
 std::atomic<uint64_t> received{0},processed{0},invalid{0},dropped{0},alerts{0},devices{0},pending{0};
 std::atomic<uint64_t> outbox_errors{0};
 static constexpr std::array<uint64_t,12> bounds{10,25,50,100,250,500,1000,2500,5000,10000,50000,250000};
 std::array<std::atomic<uint64_t>,13> hist{}; std::atomic<uint64_t> sum_us{0};
 void observe(uint64_t us){ ++hist[std::lower_bound(bounds.begin(),bounds.end(),us)-bounds.begin()]; sum_us+=us; }
 std::string metrics() const {
  std::ostringstream o;
  o<<"# TYPE telemetry_processed_total counter\ntelemetry_processed_total "<<processed<<"\ntelemetry_received_total "<<received<<"\ntelemetry_invalid_total "<<invalid<<"\ntelemetry_dropped_total "<<dropped<<"\ntelemetry_alerts_total "<<alerts<<"\ntelemetry_devices "<<devices<<"\ntelemetry_outbox_errors_total "<<outbox_errors<<"\ntelemetry_pending "<<pending<<"\n# TYPE telemetry_processing_seconds histogram\n";
  uint64_t n=0; for(size_t i=0;i<bounds.size();++i){ n+=hist[i]; o<<"telemetry_processing_seconds_bucket{le=\""<<bounds[i]/1e6<<"\"} "<<n<<'\n'; }
  n+=hist.back(); o<<"telemetry_processing_seconds_bucket{le=\"+Inf\"} "<<n<<"\ntelemetry_processing_seconds_count "<<n<<"\ntelemetry_processing_seconds_sum "<<sum_us.load()/1e6<<'\n'; return o.str();
 }
};
