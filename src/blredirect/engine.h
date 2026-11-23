#ifndef BLREDIRECT_ENGINE_H
#define BLREDIRECT_ENGINE_H

#include "blcore/blcore.h"
#include "blcore/ue3/uobject/uobject.h"

#include <optional>
#include <string>

#include "blredirect/types.h"

namespace blredirect {

bool find_engine();

blcore::ue3::UObject* index_to_object(blcore::ue3::UObject* linker, int32_t index);

std::wstring get_export_path_name(
    blcore::ue3::UObject* linker,
    int32_t index,
    const wchar_t* fake_root = nullptr,
    bool resolve_forced_exports = false
);

std::wstring find_package_file(const wchar_t* package);

blcore::ue3::UObject* linker_root(blcore::ue3::UObject* linker);

TChunkedArray<FObjectExport>& export_map(blcore::ue3::UObject* linker);

blcore::ue3::UObject* outermost(blcore::ue3::UObject* obj);

std::optional<uint32_t> read_package_flags(const std::wstring& file);

}  // namespace blredirect

#endif  // BLREDIRECT_ENGINE_H
