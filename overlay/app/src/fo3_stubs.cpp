// Symbols of katamari-nx files that are not part of this project (the hot-function natives).
#include <cstdint>
#if !defined(FO3_HOT_COPIES)  // with the copies, cpu/banjo_hot_guest.cpp defines these
namespace banjo::hot {
void ForEachKey(void (*)(void*, const char*, bool), void*) {}
void Report() {}
}  // namespace banjo::hot
#endif
// Whether the generated code marks the store cards (katamari-nx tools/store_cards.py, a post-codegen pass): not run here, so the renderer
// proves nothing by them (banjo_renut_store_cards falls back to its other checks).
#if !defined(FO3_HOT_COPIES)
extern "C" const bool g_banjo_store_cards = false;
#endif
