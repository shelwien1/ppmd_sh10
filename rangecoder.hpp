
//#include "common.h"

#undef LIBFILE
#define LIBFILE
//#include "rangecoder.h"

enum {
  SCALElog = 15,
  SCALE    = 1<<SCALElog
};

enum {
  NUM   = 4,
  sTOP  = 0x01000000U,
  gTOP  = 0x00010000U,
  Thres = 0xFF000000U,
  Threg = 0x00FF0000U
};

//Rangecoder::Rangecoder() { f_DEC = 0; f_quit = 0; f = 0; g = 0; printf( "%i\n", sizeof(Rangecoder) ); }

void Rangecoder::SetIO( uint _f_DEC, FILE* _f, FILE* _g ) { f=_f; g=_g; f_DEC=_f_DEC; }
uint Rangecoder::get(void) { return getc(f); }
void Rangecoder::put(uint c) { putc(c, g); }
void Rangecoder::yield(void* p, int value) {}

void Rangecoder::rc_Process(uint cumFreq, uint freq, uint totFreq) {
  uint tmp;
  tmp = cumFreq * range;
  if (f_DEC) {
    code -= tmp;
  } else {
    lowc += tmp;
  }
  range *= freq;
  Renorm();
}

void Rangecoder::rc_Arrange(uint totFreq) {
  range /= totFreq;
}

uint Rangecoder::rc_GetFreq(uint totFreq) {
  return code / range;
}

void Rangecoder::Renorm(void) {
  if (f_DEC) {
    if (range < gTOP) {
      range <<= 16;
      code <<= 16;
      code += (get() << 8) + get();
    } else if (range < sTOP) {
      range <<= 8;
      code <<= 8;
      code += get();
    }
  } else {
    if (range < gTOP) {
      range <<= 16;
      ShiftLow2();
    } else if (range < sTOP) {
      range <<= 8;
      ShiftLow();
    }
  }
}

void Rangecoder::rc_BProcess(uint freq, int& bit) {
  uint rnew;
  rnew = (range >> SCALElog) * freq;

  if (f_DEC) {
    bit = (code >= rnew);
  }

  range = ((range - rnew - rnew) & (-bit)) + rnew;
  rnew &= -bit;

  if (f_DEC) {
    code -= rnew;
  } else {
    lowc += rnew;
  }

  Renorm();
}

void Rangecoder::ShiftLow(void) {
  uint i;
  if (low < Thres || Carry) {
    put(Cache + Carry);
    for (i = 0; i < FFNum; i++) {
      put(Carry - 1);
    }
    FFNum = 0;
    Cache = low >> 24;
    Carry = 0;
  } else {
    FFNum++;
  }
  low <<= 8;
}

void Rangecoder::ShiftLow2(void) {
  uint i;
  if (low < Thres || Carry) {
    put(Cache + Carry);
    for (i = 0; i < FFNum; i++) {
      put(Carry - 1);
    }
    FFNum = 0;
    Cache = low >> 24;
    Carry = 0;
  } else {
    FFNum++;
  }
  low &= sTOP - 1;
  
  if (low < Threg) {
    put(Cache);
    for (i = 0; i < FFNum; i++) {
      put(0xFF);
    }
    FFNum = 0;
    Cache = low >> 16;
  } else {
    FFNum++;
  }
  low <<= 16;
}

void Rangecoder::rcInit(void) {
  range = 0xFFFFFFFF;
  low = 0;
  FFNum = 0;
  Carry = 0;
  Cache = 0;
}

void Rangecoder::rc_Init(void) {
  int _;

  rcInit();
  if (f_DEC == 1) {
    code = 0;
    for (_ = 0; _ < NUM + 1; _++) {
      code <<= 8;
      code += get();
    }
  }
}

void Rangecoder::rc_Quit(void) {
  int _;
  if (f_DEC == 0) {
    for (_ = 0; _ < NUM + 1; _++) {
      ShiftLow();
    }
  }
}

