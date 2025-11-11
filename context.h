
const int ORealMAX = 256;

// SEE (Secondary Escape Estimation) constants
enum { 
  INT_BITS    = 7,
  PERIOD_BITS = 7,
  TOT_BITS    = INT_BITS + PERIOD_BITS,
  INTERVAL    = 1 << INT_BITS,
  BIN_SCALE   = 1 << TOT_BITS,
  ROUND       = 16
};

enum {
  MAX_FREQ = 124,
  MAX_O = ORealMAX
};

//==========================================================================
// Escape coefficient tables
//==========================================================================

extern signed char EscCoef[12];
extern const byte ExpEscape[16];

//==========================================================================
// SEE (Secondary Escape Estimation) structures
//==========================================================================

struct SEE2_CONTEXT { 
  word Summ;
  byte Shift;
  byte Count;

  void init( uint InitVal );
  uint getMean();
  void update();
  void setShift_rare();
};

struct SEE_Manager {
  word BinSumm[25][64];
  SEE2_CONTEXT SEE2Cont[23][32];
  SEE2_CONTEXT DummySEE2Cont;
  
  int PrevSuccess;
  int NumMasked;
  int RunLength;
  int InitRL;
  int BSumm;
  
  uint CharMask[256];
  uint EscCount;
  
  byte QTable[260];
  byte NS2BSIndx[256];
  
  void initialize(int MaxOrder);
  void resetMask();
};

//==========================================================================
// Forward declarations
//==========================================================================

struct Ptr_Manager;
uint Ptr_Manager__is_Text( Ptr_Manager* pmem, void* _p );

struct PPM_CONTEXT;

//==========================================================================
// PPM Context and State structures
//==========================================================================

struct STATE0 {
  byte Symbol;
  byte Freq;
};

struct SUCC {
protected:
  byte* iSuccessor;
public:
  
  PPM_CONTEXT* getSucc(Ptr_Manager* mem);
  void setSucc(PPM_CONTEXT* p, Ptr_Manager* mem);
  uint is_Succ_0() const { return iSuccessor == 0; }
  void set_Succ_0() { iSuccessor = 0; }

  uint is_Text( Ptr_Manager* mem );
};

struct STATE : STATE0, SUCC {
  SUCC getSUCC() const { return SUCC(*this); }
  void setSUCC( const SUCC &s ) { this->SUCC::operator=(s); }
  uint is_Succ_Text( Ptr_Manager* mem ) { return is_Text(mem); }
};

union ContextFlags {
  byte value;
  struct {
    byte unused1      : 2;
    byte f_Rescaled   : 1;
    byte f_HasText    : 1;
    byte f_NextIsText : 1;
    byte unused2      : 3;
  };
};

enum ContextFlagMasks {
  F_Rescaled   = 0x04,
  F_HasText    = 0x08,
  F_NextIsText = 0x10
};

struct PPM_CONTEXT {
  byte NumStats;
  ContextFlags Flags;
  word SummFreq;
protected:
  byte* iStats;
//  byte* iSuffix;
public:
  
  STATE* getStats(Ptr_Manager* mem);
  void setStats(STATE* p, Ptr_Manager* mem);
  
//  PPM_CONTEXT* getSuff(Ptr_Manager* mem);
//  int is_Suff_0() const { return iSuffix == 0; }
//  void setSuff(PPM_CONTEXT* p, Ptr_Manager* mem);
//  void set_Suff_0() { iSuffix = 0; }
  
  SUCC toSUCC( Ptr_Manager* pmem ) { SUCC r; r.setSucc( this, pmem ); return r; }
  SUCC toSUCC_0( void ) { SUCC r; r.set_Succ_0(); return r; }

  STATE* FindState( byte sym, Ptr_Manager* mem );
  STATE* UpdateSuffixFreq( uint FSymbol, uint FFreq, Ptr_Manager* mem );
  STATE* UpdateHigherOrder( uint FSymbol, uint FFreq, uint s0, uint ns1, uint ns, uint Flag, SEE_Manager& see, STATE* p );
  //STATE* UpdateLowerSuffix(byte sym, Ptr_Manager* mem);
  STATE* UpdateLowerSuffix( byte sym, uint suff_ns, Ptr_Manager* mem );
  void BequeathBinaryCtx(PPM_CONTEXT& ct, STATE& ctstate, byte sym, byte sym1, Ptr_Manager* mem);
  
  //STATE* processBinSymbol(int symbol, Rangecoder& rc, SEE_Manager& see, Ptr_Manager* mem);
  STATE* processBinSymbol( int symbol, uint SuffNumStats, Rangecoder& rc, SEE_Manager& see, Ptr_Manager* mem );
  
  STATE* processSymbol1( int symbol, Rangecoder& rc, SEE_Manager& see, int& OrderFall, Ptr_Manager* mem, uint& reallocSize );
  
  //STATE* processSymbol2( int symbol, Rangecoder& rc, SEE_Manager& see, int& OrderFall, Ptr_Manager* mem, uint& reallocSize );
  STATE* processSymbol2( int symbol, uint SuffNumStats, Rangecoder& rc, SEE_Manager& see, int& OrderFall, Ptr_Manager* mem, uint& reallocSize );
  
  uint rescale(int OrderFall, STATE*& FoundState, Ptr_Manager* mem);
};

//==========================================================================
// Utility functions
//==========================================================================

void SWAP_STATE( STATE& s1, STATE& s2 );

