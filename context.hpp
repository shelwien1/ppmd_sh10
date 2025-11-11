
STATE* PPM_CONTEXT::getStats( Ptr_Manager* mem ) {
  // Return memory right after PPM_CONTEXT structure
  return (STATE*)((byte*)this + sizeof(PPM_CONTEXT));
}

void PPM_CONTEXT::setStats( STATE* p, Ptr_Manager* mem ) {
  // Do nothing - STATE array is allocated contiguously with PPM_CONTEXT
  // iStats is no longer used
}

//PPM_CONTEXT* PPM_CONTEXT::getSuff( Ptr_Manager* mem ) { return (PPM_CONTEXT*)iSuffix; }
//void PPM_CONTEXT::setSuff( PPM_CONTEXT* p, Ptr_Manager* mem ) { iSuffix = ((byte*)p); }

PPM_CONTEXT* SUCC::getSucc( Ptr_Manager* mem ) {
  return (PPM_CONTEXT*)iSuccessor;
}

void SUCC::setSucc( PPM_CONTEXT* p, Ptr_Manager* mem ) {
  iSuccessor = ((byte*)p);
}

uint SUCC::is_Text( Ptr_Manager* pmem ) {
  byte* p;
  p = (byte*)getSucc(pmem);
  return Ptr_Manager__is_Text(pmem,p);
}

//==========================================================================

template <class T> 
T CLAMP(const T& X, const T& LoX, const T& HiX) { 
  return (X >= LoX) ? ((X <= HiX) ? (X) : (HiX)) : (LoX);
}

//==========================================================================
// Global tables
//==========================================================================

signed char EscCoef[12] = { 16, -10, 1, 51, 14, 89, 23, 35, 64, 26, -42, 43 };

const byte ExpEscape[16] = { 51, 43, 18, 12, 11, 9, 8, 7, 6, 5, 4, 3, 3, 2, 2, 2 };

//==========================================================================
// SEE2_CONTEXT implementation
//==========================================================================

void SEE2_CONTEXT::init(uint InitVal) { 
  Shift = PERIOD_BITS - 4;
  Summ = InitVal << Shift;
  Count = 7;
}

uint SEE2_CONTEXT::getMean() {
  return Summ >> Shift;
}

void SEE2_CONTEXT::update() { 
  if((--Count) == 0) setShift_rare();
}

void SEE2_CONTEXT::setShift_rare() {
  uint i;
  
  i = Summ >> Shift;
  i = PERIOD_BITS - (i > 40) - (i > 280) - (i > 1020);
  if(i < Shift) {
    Summ >>= 1;
    Shift--;
  } else if(i > Shift) {
    Summ <<= 1;
    Shift++;
  }
  Count = 5 << Shift;
}

//==========================================================================
// SEE_Manager implementation
//==========================================================================

void SEE_Manager::initialize(int MaxOrder) {
  int i, k, m, Step, s;
  byte i2f[25];
  
  for(i = 0; i < 5; i++) QTable[i] = i;
  for(m = i = 5, k = Step = 1; i < 260; i++) {
    QTable[i] = m;
    if((--k) == 0) k = ++Step, m++;
  }
  
  for(i = 0; i < 256; i++) {
    NS2BSIndx[i] = ((i > 0) + (i > 2) + (i > 28)) * 2;
  }
  
  memset(CharMask, 0, sizeof(CharMask));
  EscCount = 1;
  PrevSuccess = 0;
  NumMasked = 0;
  InitRL = -(MaxOrder < 13 ? MaxOrder : 13);
  RunLength = InitRL;
  BSumm = 0;
  
  for(k = i = 0; i < 25; i2f[i++] = k + 1)
    while(QTable[k] == i) k++;
  
  for(k = 0; k < 64; k++) {
    for(s = i = 0; i < 6; i++)
      s += EscCoef[2 * i + ((k >> i) & 1)];
    s = 128 * (s < 32 ? 32 : (s > 224 ? 224 : s));
    for(i = 0; i < 25; i++)
      BinSumm[i][k] = BIN_SCALE - s / i2f[i];
  }
  
  for(i = 0; i < 23; i++)
    for(k = 0; k < 32; k++)
      SEE2Cont[i][k].init(8 * i + 5);
}

void SEE_Manager::resetMask() {
  EscCount++;
}

//==========================================================================
// Utility functions
//==========================================================================

void SWAP_STATE(STATE& s1, STATE& s2) {
  STATE t;
  memcpy( &t, &s1, sizeof(t) );
  memcpy( &s1,&s2, sizeof(s1) );
  memcpy( &s2, &t, sizeof(s2) );
}

//==========================================================================
// PPM_CONTEXT implementation - Symbol processing methods
//==========================================================================

STATE* PPM_CONTEXT::processBinSymbol( int symbol, uint SuffNumStats, Rangecoder& rc, SEE_Manager& see, Ptr_Manager* mem ) {
  int i, flag;
  //PPM_CONTEXT* suff_ctx = getSuff(mem);
  STATE& rs = getStats(mem)[0];
  
  i = see.NS2BSIndx[SuffNumStats] + see.PrevSuccess + Flags.value + ((see.RunLength >> 26) & 0x20);
  word& bs = see.BinSumm[see.QTable[rs.Freq-1]][i];
  see.BSumm = bs;
  bs -= (see.BSumm + 64) >> PERIOD_BITS;

  flag = (rc.f_DEC != 0) ? 0 : rs.Symbol != symbol;
  rc.rc_BProcess(see.BSumm + see.BSumm, flag);

  if(flag != 0) {
    see.CharMask[rs.Symbol] = see.EscCount;
    see.NumMasked = 0;
    see.PrevSuccess = 0;
    return NULL;
  } else {
    bs += INTERVAL;
    rs.Freq += (rs.Freq < 196);
    see.RunLength++;
    see.PrevSuccess = 1;
    return &rs;
  }
}

STATE* PPM_CONTEXT::processSymbol1(
  int symbol, Rangecoder& rc, SEE_Manager& see, int& OrderFall, Ptr_Manager* mem, uint& reallocSize
) {
  STATE* p;
  int cnum, i, low, freq, total, flag, count;

  p = getStats(mem);

  cnum = NumStats;
  i = p[0].Symbol;
  low = 0;
  freq = p[0].Freq;
  total = SummFreq;

  rc.rc_Arrange(total);
  if(rc.f_DEC != 0) {
    count = rc.rc_GetFreq(total);
    flag = count < freq;
  } else {
    flag = i == symbol;
  }

  if(flag != 0) {
    see.PrevSuccess = 0;
    p[0].Freq += 4;
    SummFreq += 4;

  } else {
    see.PrevSuccess = 0;

    for(low = freq, i = 1; i <= cnum; i++) {
      freq = p[i].Freq;
      flag = (rc.f_DEC != 0) ? low + freq > count : p[i].Symbol == symbol;
      if(flag != 0) break;
      low += freq;
    }

    if(flag != 0) {
      p[i].Freq += 4;
      SummFreq += 4;
      if( p[i].Freq>p[i-1].Freq ) SWAP_STATE(p[i], p[i-1]), i--;
      p = &p[i];
    } else {
      freq = total - low;
      see.NumMasked = cnum;
      for(i = 0; i <= cnum; i++) see.CharMask[p[i].Symbol] = see.EscCount;
      p = NULL;
    }
  }

  rc.rc_Process(low, freq, total);

  if( (p != 0) && (p[0].Freq > MAX_FREQ) ) reallocSize = rescale(OrderFall, p, mem);

  return p;
}

STATE* PPM_CONTEXT::processSymbol2(
  int symbol, uint SuffNumStats, Rangecoder& rc, SEE_Manager& see, int& OrderFall, Ptr_Manager* mem, uint& reallocSize
) {
  byte px[256];
  STATE* p;
  int c, count, low, see_freq, freq, cnum;
  SEE2_CONTEXT* psee2c;
  int flag, pj, pl;
  int i, j, Total;

  p = getStats(mem);
  cnum = NumStats;

  if( cnum!=0xFF ) {
    psee2c = see.SEE2Cont[see.QTable[cnum + 3] - 4];
    psee2c += (SummFreq > 10 * (cnum + 1));
//    psee2c += 2 * (2 * cnum < getSuff(mem)->NumStats + see.NumMasked) + Flags.value;
    psee2c += 2 * (2 * cnum < SuffNumStats + see.NumMasked) + Flags.value;
    see_freq = psee2c->getMean() + 1;
  } else {
    psee2c = &see.DummySEE2Cont;
    see_freq = 1;
  }

  flag = 0;
  pj = 0;
  pl = 0;

  for( i=0, j=0, low=0; i<=cnum; i++ ) {
    c = p[i].Symbol;
    if( see.CharMask[c]!=see.EscCount ) {
      see.CharMask[c] = see.EscCount;
      low += p[i].Freq;
      if( rc.f_DEC != 0 ) px[j++] = i; else
      if( c==symbol ) flag=1, j=i, pl=low;
    }
  }

  Total = see_freq + low;

  rc.rc_Arrange(Total);
  if( rc.f_DEC != 0 ) {
    count = rc.rc_GetFreq(Total);
    flag = count < low;
  }

  if( flag != 0 ) {
    if( rc.f_DEC != 0 ) {
      for(low = 0, i = 0; (low += p[j = px[i]].Freq) <= count; i++);
    } else {
      low = pl;
    }
    p += j;

    freq = p[0].Freq;

    if( see_freq>2 )  psee2c->Summ -= see_freq;
    psee2c->update();

    p[0].Freq += 4;
    SummFreq += 4;
    if( p[0].Freq > MAX_FREQ ) reallocSize = rescale(OrderFall, p, mem);
    see.RunLength = see.InitRL;
    see.EscCount++;

  } else {
    low = Total;
    freq = see_freq;
    see.NumMasked = cnum;
    psee2c->Summ += Total - see_freq;
  }

  rc.rc_Process(low - freq, freq, Total);
  
  return (flag != 0) ? p : NULL;
}

STATE* PPM_CONTEXT::UpdateSuffixFreq( uint FSymbol, uint FFreq, Ptr_Manager* mem ) {
  uint cf;
  PPM_CONTEXT& pc = *this;
  STATE* p = pc.getStats(mem);
  if( pc.NumStats!=0 ) {
    if( p[0].Symbol!=FSymbol ) {
      for( p++; p[0].Symbol!=FSymbol; p++ );
      if( p[0].Freq>=p[-1].Freq ) SWAP_STATE(p[0], p[-1]), p--;
    }
    if( p[0].Freq < MAX_FREQ-3 ) {
      cf = 2 + (FFreq < 28);
      p[0].Freq += cf;
      pc.SummFreq += cf;
    }
  } else {
    p[0].Freq += (p[0].Freq < 14);
  }
  return p;
}

STATE* PPM_CONTEXT::UpdateHigherOrder( uint FSymbol, uint FFreq, uint s0, uint ns1, uint ns, uint Flag, SEE_Manager& see, STATE* p ) {
  uint cf,sf;
  PPM_CONTEXT* pc = this;
  // s0 = MinContext->SummFreq - FFreq;
  // ns = MinContext->NumStats;
  //p = pc[0].getStats(mem);
  //ns1 = pc[0].NumStats-1;

  if( ns1!=0 ) {
    pc[0].SummFreq += see.QTable[ns+4] >> 3;
  } else {
    p[0].Freq = (p[0].Freq<=MAX_FREQ/3) ? (2*p[0].Freq-1) : (MAX_FREQ-15);
    pc[0].SummFreq = p[0].Freq + (ns>1) + ExpEscape[see.QTable[see.BSumm>>8]];
  }

  cf = (FFreq-1) * (5 + pc[0].SummFreq);
  sf = s0 + pc[0].SummFreq;

  if( cf <= 3*sf ) {
    cf = 1 + (2*cf > sf) + (2*cf > 3*sf);
    pc[0].SummFreq += 4;
  } else {
    cf = 5 + (cf > 5*sf) + (cf > 6*sf) + (cf > 8*sf) + (cf > 10*sf) + (cf > 12*sf);
    pc[0].SummFreq += cf;
  }

  p = &p[1+ns1]; // newly added space for new symbol
  p[0].Symbol = FSymbol;
  p[0].Freq = cf;
  pc[0].Flags.value |= Flag;

  return p;
};

STATE* PPM_CONTEXT::UpdateLowerSuffix( byte sym, uint suff_ns, Ptr_Manager* mem ) {
  STATE* p = getStats(mem);
  byte tmp;
  
  if( this->NumStats != 0 ) {
    for( p; p[0].Symbol!=sym; p++ );
    tmp = 2 * (p[0].Freq < MAX_FREQ - 1);
    p[0].Freq += tmp;
    this->SummFreq += tmp;
  } else {
    //p[0].Freq += (!this->getSuff(mem)->NumStats & (p[0].Freq<16));
    //p[0].Freq += ((suff_ns>0) & (p[0].Freq<16));  // 209912
    //p[0].Freq += (!suff_ns & (p[0].Freq<16));     // 209806
    p[0].Freq += !((suff_ns>0) & (p[0].Freq<16));   // 209804
    //p[0].Freq += ((suff_ns==0) & (p[0].Freq<16)); // 209806
  }
  return p;
}

void PPM_CONTEXT::BequeathBinaryCtx(PPM_CONTEXT& ct, STATE& ctstate, byte sym, byte sym1, Ptr_Manager* mem) {
  STATE* p = getStats(mem);
  uint ns = this->NumStats;
  uint sf = this->SummFreq;
  uint cf, s0;
  
  ct.NumStats = 0;
  ct.Flags.value = 0;
  if( sym>=0x40 ) ct.Flags.f_NextIsText = 1;

  ctstate.Symbol = sym1;
  if( sym1>=0x40 ) ct.Flags.f_HasText = 1;

  if( ns!=0 ) {
    for( p; p[0].Symbol!=sym1; p++ );
    cf = p[0].Freq - 1; // real freq without base 1
    s0 = 1 + sf - (ns+1) - cf; // real remaining freq of other context symbols, plus 1?
s0<<=7;
    // cf/s0<0.5 ? cf/s0>1/12 : 2 + cf/s0
//    cf = 1 + ((2*cf < s0) ? (12*cf > s0) : 2 + cf / s0);
//    cf = 1 + ((2*cf < s0) ? (12*cf > s0) : 1.9 + float(cf*1.37) / float(s0));
//    cf = 1 + ((2*cf < s0) ? (12*cf > s0) : 2 + (cf*175) / (s0<<7));
    cf = 1 + ((314*cf < s0) ? (1536*cf > s0) : 2 + (cf*175) / s0); // 209806
//    cf = 1 + ((2*cf < s0) ? (12*cf > s0) : 2 + (cf>=s0)+ (cf>=2*s0)+ (cf>=3*s0)+ (cf>=4*s0));
    ctstate.Freq = cf;//cf < 7 ? cf : 7; // 209942 -> 209922
  } else {
    ctstate.Freq = p[0].Freq; //this->getStats(mem)[0].Freq;
  }
}

STATE* PPM_CONTEXT::FindState( byte sym, Ptr_Manager* mem ) {
  STATE* r = 0;
  STATE* p = getStats(mem);
  uint i, ns = this->NumStats;
  for( i=0; i<=ns; i++ ) if( p[i].Symbol==sym ) { r=&p[i]; break; }
  return r;
}

uint PPM_CONTEXT::rescale(int OrderFall, STATE*& FoundState, Ptr_Manager* mem) {
  STATE tmp;
  STATE* p;
  STATE* p1;
  int of, i, a, f0, sf, EscFreq;
  uint reallocSize;

  reallocSize = 0;
  Flags.value &= F_NextIsText;

  p1 = getStats(mem);
  tmp = FoundState[0];
  for(p = FoundState; p != p1; p--) p[0] = p[-1];
  p1[0] = tmp;

  of = (OrderFall != 0);
  f0 = p->Freq;
  sf = SummFreq;
  EscFreq = sf - f0;
  SummFreq = p->Freq = (f0 + of) >> 1;

  for( i=0; i<NumStats; i++ ) {
    p++;
    a = p->Freq;
    EscFreq -= a;
    a = (a + of) >> 1;
    p->Freq = a;
    SummFreq += a;
    if( (a != 0) && (p->Symbol>=0x40) ) Flags.f_HasText = 1;
    if( a > p[-1].Freq ) {
      tmp = p[0];
      for( p1=p; tmp.Freq>p1[-1].Freq; p1-- ) p1[0] = p1[-1];
      p1[0] = tmp;
    }
  }

  if( p->Freq==0 ) {
    for( i=0; p->Freq==0; i++, p-- );
    EscFreq += i;
    reallocSize = 1+NumStats;
    NumStats -= i;
    if( NumStats==0 ) {
      Flags.value &= (F_HasText | F_NextIsText);
      tmp = getStats(mem)[0];
      i = (2 * tmp.Freq + EscFreq - 1) / EscFreq;
      tmp.Freq = i < MAX_FREQ / 3 ? i : MAX_FREQ / 3;
      return reallocSize;
    }
  }

  SummFreq += (EscFreq + 1) >> 1;
  
  if( (OrderFall!=0) || (Flags.f_Rescaled==0) ) {
    a = (sf -= EscFreq) - f0;
    a = CLAMP(uint((f0*SummFreq - sf*getStats(mem)[0].Freq + a-1) / a), 2U, MAX_FREQ/2U - 18U);
  } else {
    a = 2;
  }

  p = getStats(mem);
  p->Freq += a;
  SummFreq += a;
  Flags.f_Rescaled = 1;
  
  FoundState = p;

  return reallocSize;
}
