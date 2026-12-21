#include "taskmanager.hpp"
#include <algorithm>
#include <thread>

#include "base/log.hpp"
#include "framework/workerthread.hpp"

namespace blunted {

template <>
TaskManager* Singleton<TaskManager>::singleton = 0;

TaskManager::TaskManager() {}

TaskManager::~TaskManager() {}

void TaskManager::Initialize() {
  int numthreads = std::thread::hardware_concurrency();
#ifdef __ANDROID__
  // Two workers on small phones, up to four for larger SoCs: leave cores for
  // GLES driver, 100-Hz simulation, audio callback and Android UI compositor.
  numthreads = std::max(2, std::min(4, numthreads > 4 ? numthreads - 2 : numthreads));
#else
  if (numthreads < 3) numthreads = 3;
#endif
  for (int i = 0; i < numthreads; i++) {
    WorkerThread* worker = new WorkerThread(i);
    pool.push_back(worker);
    worker->Run();
  }
}

void TaskManager::EmptyQueue() {
  // wait till workqueue empty
  while (workQueue.GetPending() > 0) {
    // Don't spin a big CPU core at 100% while worker threads drain the queue.
    std::this_thread::yield();
  }
}

void TaskManager::Exit() {
  EmptyQueue();

  // gracefully shutdown threads
  const int poolSize = static_cast<int>(pool.size());
  for (int i = 0; i < poolSize; i++) {
    boost::intrusive_ptr<Message_Shutdown> shutdown(new Message_Shutdown());
    workQueue.PushMessage(shutdown);
    // printf("waiting for wait\n");
    shutdown->Wait();
    // printf("ready waiting\n");
  }

  // then STRIKE THEM DOWN WITH FURIOUS ANGER
  for (int i = 0; i < poolSize; i++) {
    pool.at(i)->Join();
    // raAAAH!!
    delete pool.at(i);
  }

  pool.clear();

  if (workQueue.GetPending() > 0)
    Log(e_FatalError, "TaskManager", "Exit",
        std::to_string(workQueue.GetPending()) + " messages left on quit!");
}

int TaskManager::GetWorkerThreadCount() {
  return static_cast<int>(pool.size());
}

e_ThreadState TaskManager::GetWorkerThreadState(int workerThreadIndex) {
  return pool.at(workerThreadIndex)->GetState();
}

void TaskManager::GetFullWorkerThreadState(int workerThreadIndex, e_ThreadState& state,
                                           std::string& commandName) {
  pool.at(workerThreadIndex)->GetWorkerState(state, commandName);
}

void TaskManager::EnqueueWork(boost::intrusive_ptr<Command> message, bool notify) {  // ATOMIC
  if (pool.size() > 0) {
    if (workQueue.GetPending() > 50) {
      Log(e_Warning, "TaskManager", "EnqueueWork", "Too much work to do! Blocking for 1 ms!");
      while (workQueue.GetPending() > 0) {
        EnvironmentManager::GetInstance().Pause_ms(1);
      }
    }
    workQueue.PushMessage(message, notify);
  } else {
    message->Handle(this);
    message.reset();
  }
}

// todo: won't work optimally with multiple threads notifying
void TaskManager::NotifyWorkers(e_NotificationSubject notificationSubject) {
  workQueue.NotifyWaiting(notificationSubject);
}

boost::intrusive_ptr<Command> TaskManager::WaitForWork() {  // ATOMIC
  return workQueue.WaitForMessage();
}

}  // namespace blunted
