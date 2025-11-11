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

⚠️ The implementation has pointer tracking bugs that cause segmentation faults and double frees even with deferred freeing.

### Latest Changes (Deferred Freeing)
- Modified `ExpandUnits` and `ShrinkUnits` to NOT immediately free old contexts
- Instead, they return the old context pointer via output parameters
- Caller updates all pointers FIRST, then frees all old contexts at once
- This prevents use-after-free when checking pointer ranges with dangling `oldStats` pointer

### Remaining Issues
Despite deferred freeing, crashes still occur in malloc/new, suggesting:
1. Memory corruption before/during reallocation
2. Possible incorrect size calculations
3. Potential double-free from another code path
4. Buffer overflow corrupting malloc metadata

### Debugging Observations
- GDB shows crash in `tcache_get_n` (malloc internals)
- Called from `AllocContext(N=5)` within `ExpandUnits`
- Suggests malloc's internal structures are corrupted before this allocation
- No "size mismatch" errors from sanity checks, so sizes appear correct

## Next Steps

To complete this refactoring:

1. Use AddressSanitizer (ASAN) to detect memory corruption: `g++ -fsanitize=address`
2. Add guard bytes around allocations to detect buffer overruns
3. Check if MinContext/MaxContext pointers are being properly updated
4. Verify that FreeContext is only called once per allocation
5. Consider tracking ALL allocations in a registry to detect double-frees
6. Add memory poisoning to detect use-after-free earlier
7. Review ORDER0 special case - it's allocated differently and may need special handling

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
