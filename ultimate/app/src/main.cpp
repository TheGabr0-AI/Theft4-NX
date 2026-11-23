
// renut - ReXGlue Recompiled Project
//
// This file is yours to edit. 'rexglue migrate' will NOT overwrite it.

#include "generated/renut_init.h"

#include "renut_app.h"

REX_DEFINE_APP(renut, RenutApp::Create)

// U28: the build's stamp for the bench's CSV (main.cpp alone gets THEFT4_BUILD_COMMIT: one file recompiles a commit).
namespace theft4 {
const char* BuildStamp() {
#if defined(THEFT4_BUILD_COMMIT)
  return THEFT4_BUILD_COMMIT;
#else
  return "";
#endif
}
}  // namespace theft4
