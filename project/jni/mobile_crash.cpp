// UFG_MODIFIED_NOTICE: UFG Football 2027 native crash report, 2026-12-12.
// 2027.27: on SIGSEGV/SIGABRT/SIGBUS/SIGFPE/SIGILL the handler writes the signal, the fault
// address, the thread, the game's last breadcrumb (onthepitch/crashnote.hpp) and the native
// stack - library + offset and the symbol where dladdr knows it - to
// <files dir>/ufg_crash_native.txt, then hands the signal back to the previous handler
// (Android's debuggerd), so the system still sees the crash. UFGActivity offers to send the
// file on the next start. Only async-signal-tolerant calls: open/write/close, the unwinder and
// dladdr (not formally async-safe, but the standard way crash reporters on Android work).
#include <jni.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <unistd.h>
#include <unwind.h>
#include <cstdint>
#include <cstring>
#include "onthepitch/crashnote.hpp"

namespace {

char crashPath[512];
struct sigaction previous[NSIG];
volatile sig_atomic_t handling = 0;
constexpr int kSignals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL};

void Put(int fd, const char* text) {
  if (text)
    (void)!write(fd, text, std::strlen(text));
}

void PutHex(int fd, uintptr_t value) {
  char buffer[2 + sizeof(uintptr_t) * 2 + 1];
  buffer[0] = '0';
  buffer[1] = 'x';
  int n = 0;
  char digits[sizeof(uintptr_t) * 2];
  do {
    digits[n++] = "0123456789abcdef"[value & 15];
    value >>= 4;
  } while (value && n < int(sizeof(digits)));
  for (int i = 0; i < n; i++)
    buffer[2 + i] = digits[n - 1 - i];
  buffer[2 + n] = 0;
  Put(fd, buffer);
}

void PutInt(int fd, long value) {
  char buffer[24];
  int n = 0;
  bool negative = value < 0;
  unsigned long v = negative ? -value : value;
  do {
    buffer[sizeof(buffer) - 2 - n++] = char('0' + v % 10);
    v /= 10;
  } while (v && n < 20);
  if (negative)
    buffer[sizeof(buffer) - 2 - n++] = '-';
  buffer[sizeof(buffer) - 1] = 0;
  Put(fd, buffer + sizeof(buffer) - 1 - n);
}

struct Walk {
  int fd;
  int depth;
};

_Unwind_Reason_Code Frame(_Unwind_Context* context, void* argument) {
  auto* walk = static_cast<Walk*>(argument);
  const uintptr_t pc = _Unwind_GetIP(context);
  if (!pc || walk->depth >= 64)
    return _URC_END_OF_STACK;
  Put(walk->fd, "  #");
  PutInt(walk->fd, walk->depth++);
  Put(walk->fd, " ");
  Dl_info info;
  if (dladdr(reinterpret_cast<void*>(pc), &info) && info.dli_fname) {
    const char* name = std::strrchr(info.dli_fname, '/');
    Put(walk->fd, name ? name + 1 : info.dli_fname);
    Put(walk->fd, "+");
    PutHex(walk->fd, pc - reinterpret_cast<uintptr_t>(info.dli_fbase));
    if (info.dli_sname) {
      Put(walk->fd, " ");
      Put(walk->fd, info.dli_sname);
    }
  } else {
    PutHex(walk->fd, pc);
  }
  Put(walk->fd, "\n");
  return _URC_NO_REASON;
}

void Handler(int signal, siginfo_t* info, void* context) {
  if (!handling) {
    handling = 1;
    const int fd = crashPath[0] ? open(crashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1;
    if (fd >= 0) {
      Put(fd, "UFG native crash\nsignal ");
      PutInt(fd, signal);
      Put(fd, " code ");
      PutInt(fd, info ? info->si_code : 0);
      Put(fd, " address ");
      PutHex(fd, info ? reinterpret_cast<uintptr_t>(info->si_addr) : 0);
      char thread[17] = {};
      prctl(PR_GET_NAME, thread, 0, 0, 0);
      Put(fd, "\nthread ");
      Put(fd, thread);
      Put(fd, "\nlast step: ");
      Put(fd, ufg::crash::note);
      Put(fd, "\nstack:\n");
      Walk walk{fd, 0};
      _Unwind_Backtrace(Frame, &walk);
      close(fd);
    }
  }
  // Back to the previous handler (debuggerd), or the default action.
  struct sigaction& old = previous[signal];
  if (old.sa_flags & SA_SIGINFO) {
    if (old.sa_sigaction) {
      old.sa_sigaction(signal, info, context);
      return;
    }
  } else if (old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN && old.sa_handler) {
    old.sa_handler(signal);
    return;
  }
  ::signal(signal, SIG_DFL);
  raise(signal);
}

void Install() {
  static bool installed = false;
  if (installed)
    return;
  installed = true;
  // The handler runs on its own stack, so a stack overflow is reported as well.
  static char altStack[64 * 1024];
  stack_t stack{};
  stack.ss_sp = altStack;
  stack.ss_size = sizeof(altStack);
  sigaltstack(&stack, nullptr);
  for (int s : kSignals) {
    struct sigaction action {};
    action.sa_sigaction = Handler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    sigaction(s, &action, &previous[s]);
  }
}

}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_UFGActivity_nativeCrashFile(JNIEnv* env,
                                                                                  jclass,
                                                                                  jstring path) {
  const char* text = path ? env->GetStringUTFChars(path, nullptr) : nullptr;
  if (text) {
    std::strncpy(crashPath, text, sizeof(crashPath) - 1);
    env->ReleaseStringUTFChars(path, text);
  }
  Install();
}
