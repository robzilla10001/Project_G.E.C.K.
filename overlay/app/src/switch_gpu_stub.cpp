// Switch: there is no runtime-loaded GPU plugin (no dlopen); the SDK's loader links against these two symbols.
// Placeholder until the deko3d renderer (reNut on plume) provides the real graphics system.
#include <cstdint>
namespace rex::system { class IGraphicsSystem; struct GpuCreateInfo; }
extern "C" uint32_t rex_gpu_abi_version(void) { return 1; }
extern "C" rex::system::IGraphicsSystem* rex_gpu_create(uint32_t, const rex::system::GpuCreateInfo*) { return nullptr; }
