#ifndef BLREDIRECT_HELPERS_H
#define BLREDIRECT_HELPERS_H

#include "blcore/blcore.h"
#include "blcore/ue3/uobject/uobject.h"
#include "blredirect/types.h"

namespace blredirect {

[[nodiscard]] bool find_helpers();

[[nodiscard]] bool is_mod_package(ULinker* linker, const FObjectExport& exp);

[[nodiscard]] bool is_cooked_copy(ULinker* linker, const FObjectExport& exp);

[[nodiscard]] blcore::ue3::UObject* load_from_package(
    ULinker* linker,
    int32_t index,
    const FObjectExport& exp
);

}  // namespace blredirect

#endif  // BLREDIRECT_HELPERS_H
