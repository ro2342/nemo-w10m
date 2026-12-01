// gecko_abi.h -- nemo-w10m: the slice of Gecko's ABI the bootstrap uses,
// declared without the engine's headers.
//
// gecko_bootstrap.cpp normally includes mozilla/Bootstrap.h and
// mozilla/TimeStamp.h from the engine objdir's dist/include, which only exists
// after a full Gecko build. nemo-w10m builds the shell in CI against the
// engine already compiled inside the upstream release appx, so there is no
// objdir. These declarations mirror Firefox 155.0.1 on the w10m-port branch
// (toolkit/xre/Bootstrap.h, mozglue/misc/TimeStamp.h,
// toolkit/components/startup/StartupTimeline.h) for a build with
// --disable-sandbox and no MOZ_WIDGET_ANDROID / LIBFUZZER / forkserver:
//
// - Bootstrap's virtual functions in declaration order (MSVC puts the virtual
//   destructor's slot where it is declared, first);
// - BootstrapConfig without the sandbox field;
// - TimeStamp as a class holding one uint64_t, with the same constructors and
//   the same private static Now(bool) exported by mozglue.dll, so the mangled
//   name and the return convention are the engine's own;
// - Bootstrap::UniquePtr as what mozilla::UniquePtr<T, EmptyDeleter> is in
//   memory: one pointer.
//
// If the engine moves past 155.0.1, re-check these against the new headers.

#pragma once

#include <cstdint>

#define NS_FROZENCALL __cdecl

struct XREShellData;
struct XREChildData;

namespace mozilla {

using TimeStampValue = uint64_t;

class TimeStamp {
 public:
  constexpr TimeStamp() : mValue(0) {}
  static TimeStamp Now() { return Now(true); }

 private:
  constexpr TimeStamp(TimeStampValue aValue) : mValue(aValue) {}
  static __declspec(dllimport) TimeStamp Now(bool aHighResolution);
  TimeStampValue mValue;
};

struct StaticXREAppData;

struct BootstrapConfig {
  const StaticXREAppData* appData;
  const char* appDataPath;
};

class Bootstrap {
 protected:
  Bootstrap() = default;
  virtual ~Bootstrap() = default;
  virtual void Dispose() = 0;

 public:
  // mozilla::UniquePtr<Bootstrap, BootstrapDelete>: the deleter is empty, so
  // the object is the pointer alone. XRE_GetBootstrap fills it by reference.
  class UniquePtr {
   public:
    UniquePtr() = default;
    UniquePtr(const UniquePtr&) = delete;
    UniquePtr& operator=(const UniquePtr&) = delete;
    ~UniquePtr() {
      if (mPtr) mPtr->Dispose();
    }
    Bootstrap* operator->() const { return mPtr; }
    explicit operator bool() const { return mPtr != nullptr; }

   private:
    Bootstrap* mPtr = nullptr;
  };
  static_assert(sizeof(void*) == 4 || sizeof(void*) == 8, "pointer-sized");

  virtual void NS_LogInit() = 0;
  virtual void NS_LogTerm() = 0;
  virtual void XRE_StartupTimelineRecord(int aEvent, TimeStamp aWhen) = 0;
  virtual int XRE_main(int argc, char* argv[],
                       const BootstrapConfig& aConfig) = 0;
  virtual void XRE_StopLateWriteChecks() = 0;
  virtual int XRE_XPCShellMain(int argc, char** argv, char** envp,
                               const XREShellData* aShellData) = 0;
  virtual uint32_t XRE_InitChildProcess(int argc, char* argv[],
                                        const XREChildData* aChildData) = 0;
  virtual void XRE_EnableSameExecutableForContentProc() = 0;
};

static_assert(sizeof(Bootstrap::UniquePtr) == sizeof(void*),
              "UniquePtr must be exactly one pointer");
static_assert(sizeof(TimeStamp) == 8, "TimeStamp is one uint64_t");

}  // namespace mozilla

// toolkit/components/startup/StartupTimeline.h, in order.
enum GeckoW10mStartupEvent { PROCESS_CREATION = 0, START = 1, MAIN = 2 };
