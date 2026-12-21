#include "iusertask.hpp"

#include "blunted.hpp"
#include "framework/scheduler.hpp"

namespace blunted {

bool UserTaskMessage_GetPhase::Execute(void*) {
  task->GetPhase();
  return true;
}

bool UserTaskMessage_ProcessPhase::Execute(void*) {
  task->ProcessPhase();
  return true;
}

bool UserTaskMessage_PutPhase::Execute(void*) {
  task->PutPhase();
  return true;
}

}  // namespace blunted
