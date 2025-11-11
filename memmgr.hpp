
struct Ptr_Manager {
  byte* pText;
  byte* WinBeg;
  byte* WinEnd;
  uint WinSize;

  void UnitsCpy(void* Dest, void* Src, uint NU) {
    memcpy(Dest, Src, sizeof(STATE) * NU);
  }

  void Init(void) {}

  int StartSubAllocator(uint SASize, uint WSize) {
//WSize=1<<30;
    WinSize = WSize;
    WinBeg = new byte[WinSize]; 
    if( WinBeg==0 ) return 0;
    WinEnd = WinBeg+WinSize;
    return 1;
  }

  void StopSubAllocator() {
    if( WinBeg != 0 ) delete[] WinBeg, WinBeg=0;
  }

  void InitSubAllocator() {
    pText = WinBeg;
  }

  void* AllocContext() {
    void* p;
    p = new PPM_CONTEXT;
//    if( p!=0 ) memset(p,0,sizeof(PPM_CONTEXT) );
    return p;
  }

  // Allocate PPM_CONTEXT + STATE[N] array contiguously
  void* AllocContext(uint N) {
    void* p;
    size_t size = sizeof(PPM_CONTEXT) + sizeof(STATE) * N;
    p = new byte[size];
    return (PPM_CONTEXT*)p;
  }

  void FreeContext( void* p ) {
    if( p!=0 ) delete (PPM_CONTEXT*)p;
  }

  // Free PPM_CONTEXT + STATE[N] array allocated contiguously
  void FreeContext( void* p, uint N ) {
    if( p!=0 ) delete[] (byte*)p;
  }

  void* AllocUnits(uint NU) {
    void* p;
    p = new STATE[NU];
//    if( p!=0 ) memset(p,0,sizeof(STATE)*NU );
    return p;
  }

  void FreeUnits(void* ptr, uint NU) {
    delete[] (STATE*)ptr;
  }

  void* ExpandUnits(void* OldPtr, uint OldNU) {
    void* p = 0;
    if( OldPtr!=0 ) {
      p = AllocUnits(OldNU+1);
      if( p!=0 ) {
        UnitsCpy( p, OldPtr, OldNU );
        FreeUnits( OldPtr, OldNU );
      }
    }
    return p;
  }

  void* ShrinkUnits(void* OldPtr, uint OldNU, uint NewNU) {
    void* p = 0;
    if( OldPtr!=0 ) {
      p = AllocUnits(NewNU);
      if( p!=0 ) {
        UnitsCpy( p, OldPtr, NewNU );
        FreeUnits( OldPtr, OldNU );
      }
    }
    return p;
  }

  // Expand merged PPM_CONTEXT + STATE array by 1 unit
  // Returns new PPM_CONTEXT* with reallocated structure
  // NOTE: Caller must call FreeContext(OldPtr, OldNU) after updating all pointers
  PPM_CONTEXT* ExpandUnits(PPM_CONTEXT* OldPtr, uint OldNU, PPM_CONTEXT** toFree, uint* toFreeNU) {
    PPM_CONTEXT* p = 0;
    if( OldPtr!=0 ) {
      // Sanity check: OldNU should match the actual NumStats+1
      uint actualStates = OldPtr->NumStats + 1;
      if( OldNU != actualStates - 1 ) {
        fprintf(stderr, "ExpandUnits: size mismatch! OldNU=%u, but NumStats=%u (actualStates=%u)\n",
                OldNU, (uint)OldPtr->NumStats, actualStates);
      }

      // Allocate new merged structure with OldNU+1 states
      p = (PPM_CONTEXT*)AllocContext(OldNU+1);
      if( p!=0 ) {
        // Copy the PPM_CONTEXT header
        memcpy(p, OldPtr, sizeof(PPM_CONTEXT));
        // Copy the STATE array (OldNU elements)
        STATE* oldStats = (STATE*)((byte*)OldPtr + sizeof(PPM_CONTEXT));
        STATE* newStats = (STATE*)((byte*)p + sizeof(PPM_CONTEXT));
        memcpy(newStats, oldStats, sizeof(STATE) * OldNU);
        // Don't free yet - caller will do it after updating pointers
        if( toFree ) *toFree = OldPtr;
        if( toFreeNU ) *toFreeNU = OldNU;
      }
    }
    return p;
  }

  // Shrink merged PPM_CONTEXT + STATE array
  // Returns new PPM_CONTEXT* with reallocated structure
  // NOTE: Caller must call FreeContext(OldPtr, OldNU) after updating all pointers
  PPM_CONTEXT* ShrinkUnits(PPM_CONTEXT* OldPtr, uint OldNU, uint NewNU, PPM_CONTEXT** toFree, uint* toFreeNU) {
    PPM_CONTEXT* p = 0;
    if( OldPtr!=0 ) {
      // Allocate new merged structure with NewNU states
      p = (PPM_CONTEXT*)AllocContext(NewNU);
      if( p!=0 ) {
        // Copy the PPM_CONTEXT header
        memcpy(p, OldPtr, sizeof(PPM_CONTEXT));
        // Copy the STATE array (NewNU elements)
        STATE* oldStats = (STATE*)((byte*)OldPtr + sizeof(PPM_CONTEXT));
        STATE* newStats = (STATE*)((byte*)p + sizeof(PPM_CONTEXT));
        memcpy(newStats, oldStats, sizeof(STATE) * NewNU);
        // Don't free yet - caller will do it after updating pointers
        if( toFree ) *toFree = OldPtr;
        if( toFreeNU ) *toFreeNU = OldNU;
      }
    }
    return p;
  }

};

uint Ptr_Manager__is_Text( Ptr_Manager* pmem, void* _p ) {
  byte* p = (byte*)_p;
  return (p<pmem->WinEnd) && (p>=pmem->WinBeg);
}
