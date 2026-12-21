// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-12-19; see MODIFICATIONS.md and NOTICE-UFG.md.
#ifndef _HPP_TYPES_SINGLETON
#define _HPP_TYPES_SINGLETON

#include "defines.hpp"

namespace blunted {

template <typename T>
class Singleton {
public:
  // 2027.45: the derived object does not exist yet while this constructor runs, so the cast to T
  // happens on first use instead (a downcast here is undefined behaviour - UBSan stopped the
  // sanitizer build at start-up).
  Singleton() {
    assert(!singleton && !base);
    base = this;
  }

  virtual ~Singleton() {
    // assert(singleton);  // actually, if it's already deleted via Destroy(), this might be called again?
    // wait, if Destroy() calls delete singleton, it calls this destructor.
    // So this is correct.
    singleton = nullptr;
    base = nullptr;
  }

  static T& GetInstance() {
    assert(base);
    return *GetInstancePtr();
  }

  // No caching write: several engine threads call this (a lazy store would be a data race).
  static T* GetInstancePtr() { return base ? static_cast<T*>(base) : nullptr; }

  virtual void Destroy() {
    delete GetInstancePtr();
    singleton = nullptr;
    base = nullptr;
  }

protected:
  static T* singleton;  // kept for the existing out-of-line definitions; GetInstancePtr() decides
  inline static Singleton<T>* base = nullptr;
};

}  // namespace blunted

#endif
