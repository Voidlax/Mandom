#include <windows.h>
#include <compressapi.h>

#include "assets.h"

namespace assets {

std::vector<uint8_t> raw(int id) {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&raw), &self);
    const HRSRC found = FindResourceW(self, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // 10: RCDATA
    if (!found) return {};
    const auto* data = static_cast<const uint8_t*>(LockResource(LoadResource(self, found)));
    return data ? std::vector<uint8_t>(data, data + SizeofResource(self, found)) : std::vector<uint8_t>();
}

std::vector<uint8_t> unpacked(int id) {
    const std::vector<uint8_t> in = raw(id);
    DECOMPRESSOR_HANDLE h = nullptr;
    if (in.empty() || !CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return {};
    SIZE_T size = 0;
    Decompress(h, in.data(), in.size(), nullptr, 0, &size);
    std::vector<uint8_t> out(size);
    if (!size || !Decompress(h, in.data(), in.size(), out.data(), size, &size)) out.clear();
    CloseDecompressor(h);
    return out;
}

}  // namespace assets
