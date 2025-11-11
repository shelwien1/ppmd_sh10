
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

  void FreeContext( void* p ) {
    if( p!=0 ) delete (PPM_CONTEXT*)p;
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

};

uint Ptr_Manager__is_Text( Ptr_Manager* pmem, void* _p ) {
  byte* p = (byte*)_p;
  return (p<pmem->WinEnd) && (p>=pmem->WinBeg);
}
