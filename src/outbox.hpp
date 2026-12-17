#pragma once
#include "core.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <random>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <sys/stat.h>

// Linux filesystem spool. A completed .json file is visible only after its
// contents have been synced and atomically renamed. Worker threads serialize
// alert writes; ordinary telemetry does not acquire this lock.
class Outbox {
 std::mutex mutex_;
 std::filesystem::path directory_;
 uint64_t sequence_=0;
 std::string prefix_;
 bool enabled_=false;
 bool sync_dir() const {
  int fd=::open(directory_.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);
  if(fd<0)return false;
  bool ok=::fsync(fd)==0; ::close(fd); return ok;
 }
 public:
 Outbox(){
  if(auto p=std::getenv("ALERT_OUTBOX_DIR");p&&*p){
   directory_=p; std::filesystem::create_directories(directory_);
   std::random_device random; prefix_=std::to_string(::getpid())+"-"+std::to_string(random())+"-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
   enabled_=true;
  }
 }
 bool append(const Event& e) noexcept {
  if(!enabled_)return true;
  try{
   std::lock_guard lock(mutex_);
   auto id=prefix_+"-"+std::to_string(++sequence_);
   auto final=directory_/(id+".json"), temp=directory_/(id+".tmp");
   std::ostringstream o; o.imbue(std::locale::classic());
   o<<"{\"event_id\":\""<<id<<"\",\"device_id\":"<<e.device<<",\"cpu\":"<<e.cpu<<",\"link_errors\":"<<e.errors<<",\"latency_ms\":"<<e.latency<<"}\n";
   auto data=o.str();
   int fd=::open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
   if(fd<0)return false;
   size_t done=0;
   while(done<data.size()){
    auto n=::write(fd,data.data()+done,data.size()-done);
    if(n<0&&errno==EINTR)continue;
    if(n<=0)break;
    done+=static_cast<size_t>(n);
   }
   bool ok=done==data.size() && ::fsync(fd)==0;
   if(::close(fd)!=0)ok=false;
   if(!ok){::unlink(temp.c_str());return false;}
   if(::rename(temp.c_str(),final.c_str())!=0){::unlink(temp.c_str());return false;}
   return sync_dir();
  }catch(...){return false;}
 }
};
