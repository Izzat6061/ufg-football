#include "types/iusertask.hpp"
#include "framework/scheduler.hpp"
#include <atomic>
#include <thread>
#include <cstdio>
namespace blunted {
// A scheduler signal sink; the command and phase implementations are production.
Scheduler::Scheduler(TaskManager* manager) : taskManager(manager) {}
Scheduler::~Scheduler() {}
Scheduler* GetScheduler() {
  static Scheduler scheduler(nullptr);
  return &scheduler;
}
}
using namespace blunted;
struct Task : public IUserTask {
  void GetPhase() override {}
  void ProcessPhase() override {}
  void PutPhase() override {}
  std::string GetName() const override { return "completion-test"; }
};
struct Delayed : public UserTaskMessage_GetPhase {
  std::atomic<bool>& release;
  Delayed(std::atomic<bool>& release)
      : UserTaskMessage_GetPhase("sequence:test/usertask:get", std::make_shared<Task>()),
        release(release) {}
  bool Execute(void* caller) override {
    UserTaskMessage_GetPhase::Execute(caller);
    while (!release.load())
      std::this_thread::yield();
    return true;
  }
};
int main(int argc, char**) {
  auto* scheduler = GetScheduler();
  std::atomic<bool> release{false};
  Delayed command(release);
  std::unique_lock<std::mutex> lock(scheduler->somethingIsDoneMutex);
  std::thread worker([&] { command.Handle(); });
  const auto status = scheduler->somethingIsDone.wait_for(lock, std::chrono::milliseconds(70));
  const bool early = status == std::cv_status::no_timeout && !command.IsReady();
  release = true;
  const auto completed = scheduler->somethingIsDone.wait_for(lock, std::chrono::milliseconds(200));
  const bool ready = command.IsReady();
  lock.unlock();
  worker.join();
  if (argc > 1) {
    std::printf(
        "%s: scheduler woke before completion was published (deterministic race reproduction)\n",
        early ? "REPRODUCED" : "NOT REPRODUCED");
    return early ? 0 : 1;
  }
  if (early || completed == std::cv_status::timeout || !ready) {
    std::puts("FAIL: sequenced command signalled before ready / completion notification missing");
    return 1;
  }
  std::puts("PASS: no premature signal; scheduler wakes after sequenced phase is complete");
}
