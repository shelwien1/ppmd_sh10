# PPM Context Allocation Refactoring

## Summary

This refactoring merges PPM_CONTEXT and its STATE array into a single contiguous allocation, as requested in the task requirements.

## Changes Implemented

### 1. New Allocation Methods (memmgr.hpp)
- `AllocContext(uint N)`: Allocates PPM_CONTEXT + STATE[N] contiguously
- `FreeContext(void* p, uint N)`: Frees the merged structure
- `ExpandUnits(PPM_CONTEXT*, uint)`: Returns PPM_CONTEXT* after reallocating merged structure
- `ShrinkUnits(PPM_CONTEXT*, uint, uint)`: Returns PPM_CONTEXT* after shrinking merged structure

### 2. getStats/setStats Modifications (context.hpp)
- `getStats()`: Now returns `(STATE*)((byte*)this + sizeof(PPM_CONTEXT))`
- `setStats()`: Does nothing (STATE array is part of merged structure)

### 3. StateCacheCopy Tracking (model.hpp)
- Added `STATE* StateCacheCopy[MAX_O+1]` array
- Added `STATE Order0State` dummy field for Order0 address tracking
- StateCacheCopy is populated at the start of ProcessByte before any reallocation
- Proper shifting: StateCacheCopy[i] corresponds to StateCache[i-1] and SuffCache[i]

### 4. Pointer Update Logic
- When ExpandUnits/ShrinkUnits reallocate a context, the code updates:
  - StateCacheCopy[i]->iSuccessor (parent STATE pointer)
  - All StateCache entries that point into the reallocated context's STATE array
  - All StateCacheCopy entries that point into the reallocated STATE array
  - SuffCache[i] with the new context address

### 5. Updated Call Sites
- `StartModelRare`: Uses `AllocContext(256)` for Order0
- `CreateSuccessors`: Uses `AllocContext(1)` for binary contexts
- `UpdateModel`: Uses new `ExpandUnits` returning PPM_CONTEXT*
- `FinishRescale`: Uses new `ShrinkUnits` returning PPM_CONTEXT*

## Known Issues

⚠️ The implementation has pointer tracking bugs that cause segmentation faults and double frees. The issue is that when contexts are reallocated, not all pointers are being updated correctly. Specifically:

1. CacheSuccessors may access stale StateCache pointers
2. MinContext may reference freed memory after reallocation
3. Some edge cases in pointer range checking may not be covered

## Next Steps

To complete this refactoring:

1. Add comprehensive pointer validity checks before dereferencing
2. Consider tracking parent STATE pointers more persistently (e.g., in PPM_CONTEXT structure)
3. Add extensive logging to trace all pointer updates and accesses
4. Consider using address sanitizer (ASAN) for more detailed memory error detection
5. Review all code paths that access contexts/states to ensure they use updated pointers

## Architecture Notes

The fundamental challenge is that PPM maintains a complex web of pointers:
- SuffCache[i] → PPM_CONTEXT at order i
- StateCache[i] → STATE within SuffCache[i]
- STATE.iSuccessor → PPM_CONTEXT at next order
- MaxContext, MinContext → Various PPM_CONTEXTs

When a context is reallocated, all references to it must be updated atomically. The StateCacheCopy approach tracks parent STATEs, but may not cover all pointer paths through the data structure.

A more robust solution might involve:
- Reference counting or smart pointers
- Indirection table for all context allocations
- Deferred garbage collection instead of immediate freeing
