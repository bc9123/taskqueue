#pragma once
#include <cstdint>

#pragma pack(push, 1)
struct Footer {
  char     min_key[128];
  char     max_key[128];
  uint64_t index_offset;
  uint32_t entry_count;
  uint64_t bloom_offset;
  uint64_t bloom_size;
  // 128 + 128 + 8 + 4 + 8 + 8 = 284, padding = 228
  char     padding[228];
};
#pragma pack(pop)
static_assert(sizeof(Footer) == 512, "Footer must be exactly 512 bytes");