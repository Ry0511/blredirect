#ifndef BLREDIRECT_TYPES_H
#define BLREDIRECT_TYPES_H

#include "blcore/blcore.h"
#include "blcore/ue3/fname.h"
#include "blcore/ue3/tarray.h"
#include "blcore/ue3/uobject/uobject.h"

namespace blredirect {

#pragma pack(push, 4)

using FString = blcore::ue3::TArray<wchar_t>;

struct FGuid {
    uint32_t A{0};
    uint32_t B{0};
    uint32_t C{0};
    uint32_t D{0};

    bool operator==(const FGuid&) const = default;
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

    FChunk* data() {
        return SecondaryChunks != nullptr ? SecondaryChunks : InlineChunks;
    }

    T* at(int32_t flat_index) {
        if (flat_index < 0 || flat_index >= NumElements) {
            return nullptr;
        }

        const int32_t chunk_index = flat_index / NumElementsPerChunk;
        const int32_t index = flat_index % NumElementsPerChunk;

        if (chunk_index >= ChunkNum) {
            return nullptr;
        }

        FChunk& chunk = data()[chunk_index];
        return chunk.Data == nullptr ? nullptr : chunk.Data + index;
    }
};

#pragma pack(pop)

class FPackageFileCache;

}  // namespace blredirect

#endif  // BLREDIRECT_TYPES_H
