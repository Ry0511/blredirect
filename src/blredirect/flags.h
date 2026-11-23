#ifndef BLREDIRECT_FLAGS_H
#define BLREDIRECT_FLAGS_H

#include "blcore/blcore.h"

namespace blredirect {

// clang-format off
constexpr uint32_t EF_ForcedExport = 0x1;
constexpr uint32_t LOAD_NoWarn     = 0x2;
constexpr uint32_t PKG_Cooked      = 0x8;
// clang-format on

}  // namespace blredirect

#endif  // BLREDIRECT_FLAGS_H
