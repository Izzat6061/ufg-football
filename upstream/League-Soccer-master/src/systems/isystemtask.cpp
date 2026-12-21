#include "isystemtask.hpp"

#include "blunted.hpp"
#include "framework/scheduler.hpp"

namespace blunted {

bool SystemTaskMessage_GetPhase::Execute(void*) {
  task->GetPhase();
  return true;
}

bool SystemTaskMessage_ProcessPhase::Execute(void*) {
  task->ProcessPhase();
  return true;
}

bool SystemTaskMessage_PutPhase::Execute(void*) {
  task->PutPhase();
  return true;
}

}  // namespace blunted
