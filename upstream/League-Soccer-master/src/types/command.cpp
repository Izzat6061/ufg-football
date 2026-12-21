#include "command.hpp"
#include "blunted.hpp"
#include "framework/scheduler.hpp"

namespace blunted {

Command::Command(const std::string& name) : handled(false) {
  this->name.SetData(name);
}

Command::~Command() {}

bool Command::IsReady() {
  std::unique_lock<std::mutex> lock(mutex);
  return handled;
}

void Command::Reset() {
  std::unique_lock<std::mutex> lock(mutex);
  handled = false;
}

bool Command::Handle(void* caller) {
  bool result = Execute(caller);

  {
    std::unique_lock<std::mutex> lock(mutex);
    handled = true;
    processed.notify_all();
  }
  // Sequenced phase Execute() used to notify before handled became true. A
  // scheduler woken in that interval saw "not ready" and could sleep again
  // until an unrelated frame finished. Publish completion first. Do not hold
  // the command mutex while taking the scheduler mutex (IsReady takes it in
  // the reverse direction). All sequenced commands share this name prefix.
  if(GetName().compare(0,9,"sequence:")==0){
    if(auto* scheduler=GetScheduler()){
      std::unique_lock<std::mutex> lock(scheduler->somethingIsDoneMutex);
      scheduler->somethingIsDone.notify_one();
    }
  }

  return result;
}

void Command::Wait() {
  std::unique_lock<std::mutex> lock(mutex);
  processed.wait(lock, [this] { return handled; });
}

}  // namespace blunted
