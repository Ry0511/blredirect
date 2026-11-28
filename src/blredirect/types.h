#ifndef BLREDIRECT_TYPES_H
#define BLREDIRECT_TYPES_H

#include "blcore/blcore.h"
#include "blcore/ue3/fname.h"
#include "blcore/ue3/fstring.h"
#include "blcore/ue3/mapping/field.h"
#include "blcore/ue3/mapping/layout.h"
#include "blcore/ue3/mapping/vfunc.h"
#include "blcore/ue3/tarray.h"
#include "blcore/ue3/uobject/uobject.h"

namespace blredirect {

#pragma pack(push, 4)

struct FGuid {
    uint32_t A{0};
    uint32_t B{0};
    uint32_t C{0};
    uint32_t D{0};
};

struct FObjectExport {
    blcore::ue3::FName ObjectName{};
    int32_t OuterIndex{0};
    int32_t ClassIndex{0};
    int32_t SuperIndex{0};
    int32_t ArchetypeIndex{0};
    uint64_t ObjectFlags{0};
    int32_t SerialSize{0};
    int32_t SerialOffset{0};
    int32_t ScriptSerializationStartOffset{0};
    int32_t ScriptSerializationEndOffset{0};
    blcore::ue3::UObject* Object{nullptr};
    int32_t iHashNext{0};
    uint32_t ExportFlags{0};
    blcore::ue3::TArray<int32_t> GenerationNetObjectCount{};
    FGuid PackageGuid{};
    uint32_t PackageFlags{0};
};

template <typename T>
struct TChunkedArray {
    static constexpr int32_t NumElementsPerChunk = 65520 / sizeof(T);
    static constexpr int32_t NumInlineChunks = 128;

    struct FChunk {
        T* Data;
        int32_t NumElements;
    };

    FChunk InlineChunks[NumInlineChunks];
    FChunk* SecondaryChunks;
    int32_t ChunkNum;
    int32_t ChunkMax;
    int32_t NumElements;
    int32_t MaxElements;

    [[nodiscard]] T& at(int32_t index) {
        FChunk* chunks = (SecondaryChunks != nullptr) ? SecondaryChunks : InlineChunks;
        return chunks[index / NumElementsPerChunk].Data[index % NumElementsPerChunk];
    }
};

#pragma pack(pop)

}  // namespace blredirect

namespace blcore::bl1 {

struct ULinker {
    using LinkerRoot = ue3::Field<ue3::UObject*, 0x3C>;
    using ExportMap = ue3::Field<blredirect::TChunkedArray<blredirect::FObjectExport>, 0xD8>;
};

struct FPackageFileCache {
    using FindPackageFile = ue3::VFunc<
        uint32_t(
            const wchar_t* name,
            const blredirect::FGuid* guid,
            ue3::FString* out_filename,
            const wchar_t* language
        ),
        2>;
};

}  // namespace blcore::bl1

namespace blredirect {

struct ULinker : blcore::ue3::UObject {
    BLCORE_MAPPED_CLASS(ULinker)

    BLCORE_UE3_FIELD(LinkerRoot)
    BLCORE_UE3_FIELD(ExportMap)
};

struct FPackageFileCache {
    BLCORE_MAPPED_CLASS(FPackageFileCache)

    BLCORE_UE3_VFUNC(FindPackageFile)
};

}  // namespace blredirect

#endif  // BLREDIRECT_TYPES_H
