#ifndef BLREDIRECT_ENGINE_H
#define BLREDIRECT_ENGINE_H

#include "blcore/blcore.h"
#include "blcore/ue3/uobject/uobject.h"
#include "blredirect/types.h"

#include <optional>
#include <string>

namespace blredirect {

[[nodiscard]] bool find_engine();

[[nodiscard]] blcore::ue3::UObject* index_to_object(blcore::ue3::UObject* linker, int32_t index);

[[nodiscard]] std::wstring get_export_path_name(
    blcore::ue3::UObject* linker,
    int32_t index,
    const wchar_t* fake_root = nullptr,
    bool resolve_forced_exports = false
);

[[nodiscard]] std::wstring find_package_file(const wchar_t* package);

[[nodiscard]] blcore::ue3::UObject* linker_root(blcore::ue3::UObject* linker);

[[nodiscard]] TChunkedArray<FObjectExport>& export_map(blcore::ue3::UObject* linker);

[[nodiscard]] blcore::ue3::UObject* outermost(blcore::ue3::UObject* obj);

[[nodiscard]] std::optional<uint32_t> read_package_flags(const std::wstring& file);

}  // namespace blredirect

#endif  // BLREDIRECT_ENGINE_H
