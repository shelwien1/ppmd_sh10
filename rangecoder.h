
#ifndef LIBFILE

struct Rangecoder {
  int f_DEC;
  char pad[48-4];

  void SetIO( uint _f_DEC, FILE* _f, FILE* _g );
  uint get(void);
  void put(uint c);
  void yield(void* p, int value);
  
  void rc_Init(void);
  void rc_Quit(void);
  void rc_Process(uint cumFreq, uint freq, uint totFreq);
  void rc_Arrange(uint totFreq);
  uint rc_GetFreq(uint totFreq);
  void rc_BProcess(uint freq, int& bit);
};

#else 

class Rangecoder {
public:
  int f_DEC;
  int f_quit;
  union { FILE* f; qword f_q; };
  union { FILE* g; qword g_q; };

//  Rangecoder();
  
  void SetIO( uint _f_DEC, FILE* _f, FILE* _g );
  uint get(void);
  void put(uint c);
  void yield(void* p, int value);
  
  void rc_Init(void);
  void rc_Quit(void);
  void rc_Process(uint cumFreq, uint freq, uint totFreq);
  void rc_Arrange(uint totFreq);
  uint rc_GetFreq(uint totFreq);
  void rc_BProcess(uint freq, int& bit);
  
protected:
  union {
    struct {
      uint low;
      uint Carry;
    };
    qword lowc;
    uint code;
  };
  uint FFNum;
  uint Cache;
  uint range;
  
  void Renorm(void);
  void ShiftLow(void);
  void ShiftLow2(void);
  void rcInit(void);
};

#endif
