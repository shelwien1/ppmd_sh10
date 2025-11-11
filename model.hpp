
struct Model {
  Ptr_Manager mem;
  Rangecoder rc;
  SEE_Manager see;

  enum { 
    UP_FREQ = 5
  };

  int _MaxOrder;
  int _CutOff;
  int _MMAX;
  uint _WinSize;
  uint _filesize;
  int OrderFall;
  int order,maxorder; // should be int, so that order-1 doesn't turn into UINTMAX

  STATE* FoundState;
  PPM_CONTEXT* MaxContext;
  PPM_CONTEXT* Order0;

  // Cache the suffix chain from MaxContext down to order-0
  PPM_CONTEXT* SuffCache[MAX_O+1];  // Cache suffix contexts by order
  uint NumStats_Cache[MAX_O+1];

#if 0
  // return p's order
  uint CacheSuffixes( PPM_CONTEXT* p ) {
    PPM_CONTEXT* SuffTemp[MAX_O+1]; // contexts in orderfall order
    uint i,j;

    for( i=0; i<DIM(SuffTemp); ) {
      SuffTemp[i++] = p;
      if( p->is_Suff_0() ) break; // PPM_CONTEXT* value may be not 0 for iSuffix==0
      p = p->getSuff(&mem);
    }

    for( j=0; j<i; j++ ) {
      SuffCache[j] = SuffTemp[i-1-j];
      NumStats_Cache[j] = SuffCache[j]->NumStats;
    }

    return i-1; 
  }
#endif 

  void CacheNumstats( int order ) {
    uint i;
    for( i=0; i<=order; i++ ) {
      NumStats_Cache[i] = SuffCache[i]->NumStats;
    }
    return; 
  }

  STATE* StateCache[MAX_O+1];

  // StateCacheCopy tracks where pointers from SuffCache are stored
  // StateCacheCopy[i] corresponds to StateCache[i-1] and SuffCache[i]
  // StateCacheCopy[0] references Order0State (dummy for Order0 address)
  STATE* StateCacheCopy[MAX_O+1];
  STATE Order0State; // Dummy STATE for Order0 address tracking
//  PPM_CONTEXT* SuccCache[MAX_O+1];  // Cache successor contexts by order

  void CacheSuccessors( uint order, uint sym ) {
    int i;
    SuffCache[0] = Order0;
    for( i=order-1; i>=0; i-- ) {
      if( StateCache[i]==0 ) StateCache[i] = SuffCache[i]->FindState(sym,&mem);
      SuffCache[i+1] = StateCache[i]->getSucc(&mem);
    }
    return; 
  }

  
  uint Init( uint MaxOrder, uint MMAX, uint CutOff, uint filesize, uint WinSize = 0 ) {
    _MaxOrder = MaxOrder;
    _CutOff = CutOff;
    _MMAX = MMAX;
    _filesize = filesize;
    
    if( WinSize==0 ) { _WinSize = (MMAX << 20U) / 8; } else { _WinSize = WinSize; }

printf( "WinSize=%i\n", _WinSize );

    mem.Init();
    if( !mem.StartSubAllocator(_MMAX, _WinSize) ) return 1;

    StartModelRare();

    return 0;
  }

  void Quit(void) {
#if 0
FILE* g = fopen("window.txt","wb");
fwrite( mem.WinBeg, 1,mem.pText-mem.WinBeg, g );
fclose(g);
#endif
    mem.StopSubAllocator();
  }

  void StartModelRare(void) {
    int i;
    
    OrderFall = _MaxOrder;

    mem.InitSubAllocator();
    see.initialize(_MaxOrder);

    // Allocate Order0 with merged PPM_CONTEXT + STATE[256] structure
    Order0 = (PPM_CONTEXT*)mem.AllocContext(256); if( Order0==0 ) exit(1);
    { auto& q = *Order0;
      q.NumStats = 1 * 256 - 1;
      q.SummFreq = 1 * 256 + 1;
      // No need to call setStats - STATE array is part of merged structure
      q.Flags.value = 0;
//      q.set_Suff_0();
    }
    auto q = Order0->getStats(&mem);
    for( i=0; i<256; i++ ) { q[i].Symbol=i; q[i].Freq=1; q[i].set_Succ_0(); }

    MaxContext = Order0;

    maxorder = order = 0;
    SuffCache[0] = Order0;
  }

  void FinishRescale( PPM_CONTEXT* ctx, STATE*& FoundState, uint oldSize, int ctx_order ) {
    STATE tmp;
    STATE* oldStats;
    STATE* newStats;
    PPM_CONTEXT* newctx;
    uint offset;

    oldStats = ctx->getStats(&mem);
    offset = FoundState - oldStats;

    // Reallocate merged PPM_CONTEXT + STATE structure (deferred free)
    PPM_CONTEXT* toFree = NULL;
    uint toFreeNU = 0;
    newctx = mem.ShrinkUnits( ctx, oldSize, 1+(ctx->NumStats), &toFree, &toFreeNU );

    // Update the pointer in the STATE where this context was stored
    // ctx is SuffCache[ctx_order], which came from StateCacheCopy[ctx_order]
    if( newctx != ctx && ctx_order >= 0 && StateCacheCopy[ctx_order] != 0 ) {
      StateCacheCopy[ctx_order]->setSucc(newctx, &mem);
    }

    // When we reallocate SuffCache[ctx_order], the STATE array inside it moves
    // So we need to update StateCacheCopy and StateCache entries that point to STATEs in this context
    if( newctx != ctx ) {
      STATE* newStats = newctx->getStats(&mem);
      // Update StateCacheCopy entries that point to STATEs in this context
      for( int j=ctx_order+1; j<=maxorder; j++ ) {
        if( StateCacheCopy[j] >= oldStats && StateCacheCopy[j] < oldStats + oldSize ) {
          // This entry points to a STATE in the old context, update it
          int offs = StateCacheCopy[j] - oldStats;
          StateCacheCopy[j] = newStats + offs;
        }
      }
      // Update ALL StateCache entries that point to STATEs in the reallocated context
      for( int j=0; j<=maxorder; j++ ) {
        if( StateCache[j] != 0 && StateCache[j] >= oldStats && StateCache[j] < oldStats + oldSize ) {
          int offs = StateCache[j] - oldStats;
          StateCache[j] = newStats + offs;
        }
      }
    }

    // Update SuffCache
    if( ctx_order >= 0 ) {
      SuffCache[ctx_order] = newctx;
    }

    FoundState = newctx->getStats(&mem) + offset;

    // Now free the old context
    if( toFree != NULL ) {
      mem.FreeContext(toFree, toFreeNU);
    }
  }

  uint ProcessByte( uint c ) {
    PPM_CONTEXT* MinContext;
    PPM_CONTEXT* p;
    uint reallocSize; int _order;

    //order = CacheSuffixes(MaxContext);
    CacheNumstats(order);
    maxorder = order;

    // Copy StateCache BEFORE any reallocation can happen
    // StateCacheCopy[i] = StateCache[i-1], for i >= 1
    // StateCacheCopy[0] = &Order0State (dummy for Order0 address)
    for( int i=1; i<=maxorder; i++ ) {
      StateCacheCopy[i] = StateCache[i-1];
    }
    StateCacheCopy[0] = &Order0State;
    // Store Order0 address in the dummy state's iSuccessor
    Order0State.setSucc(Order0, &mem);
//if( _MaxOrder-OrderFall!=order ) fprintf(stderr,"%X%X ",_MaxOrder-OrderFall,order); // seems to always match!

    MinContext = SuffCache[order];

    reallocSize=0;
    if( NumStats_Cache[order]!=0 ) {
      FoundState = MinContext->processSymbol1(c, rc, see, OrderFall, &mem, reallocSize);
    } else {
      // order0 NumStats can't be 0, so order-1 always exists here
      FoundState = MinContext->processBinSymbol( c, NumStats_Cache[order-1], rc, see, &mem );
    }
    if( reallocSize!=0 ) FinishRescale(MinContext, FoundState, reallocSize, order);

    while( FoundState==0 ) {
      do {
        OrderFall++; order--;
        MinContext = SuffCache[order];
      } while( NumStats_Cache[order]==see.NumMasked );

      reallocSize=0;
      FoundState = MinContext->processSymbol2(c,(order>0?NumStats_Cache[order-1]:0), rc, see, OrderFall, &mem, reallocSize);
      if( reallocSize!=0 ) FinishRescale(MinContext, FoundState, reallocSize, order);
    }

    if( rc.f_DEC!=0 ) c = FoundState->Symbol;

    *mem.pText++ = c; // add symbol to window buffer

    // order = MinContext's order
    memset(StateCache,0,sizeof(StateCache));
    StateCache[order] = FoundState;
//    StateCache[0] = &Order0->getStats(&mem)[c];
//    _order = order;

    //if( (OrderFall!=0) || FoundState->is_Succ_Text(&mem) ) {
    if( (order<_MaxOrder) || FoundState->is_Succ_Text(&mem) ) {
      p = UpdateModel(MinContext);
    } else {
      p = FoundState->getSucc(&mem);
    }

    MaxContext = p;

    //CacheSuccessors(_order,c);
    CacheSuccessors(order,c);

    //if( p==0 ) StartModelRare();
//if( _MaxOrder-OrderFall!=order ) fprintf(stderr,"%X%X ",_MaxOrder-OrderFall,order); // seems to always match here too!

    return c;
  }

  // return longest context for next symbol
  PPM_CONTEXT* UpdateModel( PPM_CONTEXT* MinContext ) {
    byte Flag, sym, FSymbol;
    uint ns1, ns, cf, sf, s0, FFreq, f_order0;
    SUCC iSuccessor, iFSuccessor;
    PPM_CONTEXT* pc;
    PPM_CONTEXT* pc1;
    STATE* p;
    int i, a;

    p = NULL;

    FSymbol = FoundState->Symbol;
    FFreq = FoundState->Freq;
    iFSuccessor = FoundState->getSUCC();

    if( order>0 ) {
      pc = SuffCache[order-1];
      p = pc->UpdateSuffixFreq( FSymbol, FFreq, &mem );
      StateCache[order-1] = p;
    }

    // maxorder and successor exists
    if( (OrderFall==0) && (!iFSuccessor.is_Succ_0()) ) {
      FoundState->setSUCC( CreateSuccessors(1, p, MinContext) );
      if( FoundState->is_Succ_0() ) return 0;
      MaxContext = FoundState->getSucc(&mem);
      return MaxContext;
    }

    iSuccessor.setSucc( (PPM_CONTEXT*)mem.pText, &mem );

    f_order0=0;
    if( !iFSuccessor.is_Succ_0() ) {
      if( iFSuccessor.is_Text(&mem) ) iFSuccessor = CreateSuccessors(0, p, MinContext);
    } else {
      // printf( "%X", order ); // always order0 here
      // FoundState->getSUCC() is 0, so MinContext is order0
      // set FoundState's successor to pText, ifSuccessor to MinContext?
      //iFSuccessor = ReduceOrder(p, MinContext);
      iFSuccessor = Order0->toSUCC(&mem); //MinContext->toSUCC(&mem);
      FoundState->setSucc((PPM_CONTEXT*)mem.pText, &mem);
      OrderFall++; //order--;
      f_order0=1;
    }
    //if( iFSuccessor.is_Succ_0() ) return 0; // alloc fail only?

    s0 = MinContext->SummFreq - FFreq;
    ns = NumStats_Cache[order]; //MinContext->NumStats;
    Flag = (FSymbol>=0x40) ? F_HasText : 0;

    // add new symbol to higher orders
    // Track contexts to free after updating all pointers
    PPM_CONTEXT* contextsToFree[MAX_O+1];
    uint contextsToFreeNU[MAX_O+1];
    int numToFree = 0;

    for( i=maxorder; i>order; i-- ) {
      pc = SuffCache[i];
      ns1 = NumStats_Cache[i]; ++pc[0].NumStats;

      // Get oldStats before reallocation
      STATE* oldStats = pc->getStats(&mem);

      // Reallocate merged PPM_CONTEXT + STATE structure (deferred free)
      PPM_CONTEXT* toFree = NULL;
      uint toFreeNU = 0;
      PPM_CONTEXT* newpc = mem.ExpandUnits( pc, 1+ns1, &toFree, &toFreeNU );
      if( newpc==0 ) return 0;

      // Track for deferred freeing
      if( toFree != NULL ) {
        contextsToFree[numToFree] = toFree;
        contextsToFreeNU[numToFree] = toFreeNU;
        numToFree++;
      }

      // Update the pointer in the STATE where this context was stored
      // SuffCache[i] came from StateCacheCopy[i] (which is StateCache[i-1])
      if( newpc != pc && StateCacheCopy[i] != 0 ) {
        StateCacheCopy[i]->setSucc(newpc, &mem);
      }

      // When we reallocate SuffCache[i], the STATE array inside it moves
      // So we need to update StateCacheCopy and StateCache entries that point to STATEs in this context
      if( newpc != pc ) {
        STATE* newStats = newpc->getStats(&mem);
        // Update StateCacheCopy entries that point to STATEs in this context
        for( int j=i+1; j<=maxorder; j++ ) {
          if( StateCacheCopy[j] >= oldStats && StateCacheCopy[j] < oldStats + (1+ns1) ) {
            // This entry points to a STATE in the old context, update it
            int offset = StateCacheCopy[j] - oldStats;
            StateCacheCopy[j] = newStats + offset;
          }
        }
        // Update ALL StateCache entries that point to STATEs in the reallocated context
        for( int j=0; j<=maxorder; j++ ) {
          if( StateCache[j] != 0 && StateCache[j] >= oldStats && StateCache[j] < oldStats + (1+ns1) ) {
            int offset = StateCache[j] - oldStats;
            StateCache[j] = newStats + offset;
          }
        }
      }

      pc = newpc;
      SuffCache[i] = newpc;

      p = pc->getStats(&mem);
      p = pc->UpdateHigherOrder( FSymbol, FFreq, s0, ns1,ns, Flag, see, p );
      p[0].setSUCC( iSuccessor ); // mostly pText?
      StateCache[i] = p;
    }

    // Now free all the old contexts
    for( int j=0; j<numToFree; j++ ) {
      mem.FreeContext(contextsToFree[j], contextsToFreeNU[j]);
    }

    --OrderFall; order = f_order0 ? 0 : ++order;
    MaxContext = iFSuccessor.getSucc(&mem);
    return MaxContext;
  }

  // pc=MinContext, p=&ctx[order-1][FSymbol], Skip=FoundState->is_Succ_Text()
  SUCC CreateSuccessors( uint Skip, STATE* p, PPM_CONTEXT* pc ) {
    byte tmp, sym, sym1;
    uint cf, s0, i;
    STATE* ps[MAX_O];
    STATE** pps;
    PPM_CONTEXT ct; STATE ctstate; ct.setStats(&ctstate,&mem);
    SUCC iUpBranch;
    PPM_CONTEXT* pc1;
    byte* upPtr;

    pps = ps;

    // pc = MinContext, to which FoundState belongs
    sym = FoundState->Symbol;
    iUpBranch = FoundState->getSUCC();

    i = order;
    if( Skip==0 ) {
      *pps++ = FoundState;
      //if( pc[0].is_Suff_0() ) goto NO_LOOP; // triggers 65 times for book1; always order0, always Skip=0
      if( i==0 ) goto NO_LOOP;
    }

    // avoid double update for immediate suffix?
    if( p!=0 ) { 
      //pc = pc->getSuff(&mem); 
      pc = SuffCache[--i];
      goto LOOP_ENTRY; 
    } 

    do {
      //pc = pc->getSuff(&mem);
      pc = SuffCache[--i];
      p = pc->UpdateLowerSuffix(sym, (i>0?NumStats_Cache[i-1]:0), &mem);
      StateCache[i] = p;

  LOOP_ENTRY:
      if( p->getSucc(&mem) != iUpBranch.getSucc(&mem) ) { pc = p->getSucc(&mem); break; }
      *pps++ = p;
    //} while( !pc[0].is_Suff_0() );
    } while( i>0 );
    // found order0 or non-text successor

  NO_LOOP:
    if( pps == ps ) return pc->toSUCC(&mem);

    // this never triggers here; iUpBranch is always a text pointer
    //if( !iUpBranch.is_Text(&mem) ) printf( "%X", OrderFall );

    // get next symbol from text pointer and turn into PPM_CONTEXT node
    upPtr = (byte*)iUpBranch.getSucc(&mem);
    sym1 = *upPtr;

    pc->BequeathBinaryCtx( ct, ctstate, sym, sym1, &mem );

    ctstate.setSucc( (PPM_CONTEXT*)(upPtr+1), &mem );

    do {
      // Allocate merged PPM_CONTEXT + STATE[1] structure
      pc1 = (PPM_CONTEXT*)mem.AllocContext(1); if( pc1==0 ) return pc1->toSUCC_0();

      // Copy PPM_CONTEXT header
      pc1[0] = ct;

      // Copy STATE to the contiguous STATE array
      STATE* ctp = pc1->getStats(&mem);
      ctp[0] = ctstate;
      // No need to call setStats - STATE array is part of merged structure
//      pc1->setSuff(pc, &mem);

      pc = pc1;
      pps--;
      pps[0]->setSucc(pc, &mem);
    } while( pps!=ps );

    return pc->toSUCC(&mem);
  }

#if 0
  SUCC ReduceOrder( STATE* p, PPM_CONTEXT* pc ) {
    FoundState->setSucc((PPM_CONTEXT*)mem.pText, &mem);
    OrderFall++; //order--;
    return pc->toSUCC(&mem);
  }
#endif

};

/*

MaxContext = longest previously occurred string as prefix
MinContext = context is which current symbol was found (MaxContext's suffix)
ImmSuffix = immediate suffix of MinContext
LowerSuffix = longest MinContext's suffix having non-text successor
order0 = lowest possible context (has suffix and successor pointers =0)

[MaxContext..MinContext] are updated by processSymbols
[MaxContext..MinContext) are updated by UpdateHigherOrder (symbol added)
ImmSuffix is updated with UpdateSuffixFreq
(ImmSuffix..LowerSuffix) are updated with UpdateLowerSuffix

UpdateHigherOrder( FoundState->Symbol, FoundState->Freq, MinContext->SummFreq-FoundState->Freq, MinContext->NumStats, see, p );
UpdateSuffixFreq( FoundState->Symbol, FoundState->Freq, &mem );
UpdateLowerSuffix( FoundState->Symbol, &mem );
 
*/

