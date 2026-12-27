#pragma once
#include <mutex>

#include "gpu/state.h"

namespace d3d {

gpu::State& State();
std::recursive_mutex& Lock();
void SetPresentCrop(uint32_t top, uint32_t rows);

}  // namespace d3d
