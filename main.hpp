
static uint flen(FILE* f) {
  fseek(f, 0, SEEK_END);
  uint len = ftell(f);
  fseek(f, 0, SEEK_SET);
  return len;
}

struct Model1 : Model {
  void do_process(void) {
    uint c, i;

    if( rc.f_DEC==0 ) {
      for(c = 24; c != -8; c -= 8) rc.put(byte(_filesize >> c));
    } else {
      for(c = 0, i = 24; i != -8; i -= 8) c |= rc.get() << i;
      _filesize = c;
    }

    rc.rc_Init();

    for( i=0; i<_filesize; i++ ) {
      c = 0;
      if(rc.f_DEC == 0) c = rc.get();
      c = ProcessByte(c);
      if(rc.f_DEC == 1) rc.put(c);
    }

    rc.rc_Quit();

    rc.yield(this,0);
  }
};

Model1 C;

uint pmd_args1[] = { 12, 256, 0, 0 };

int main(int argc, char** argv) {
  FILE* f;
  FILE* g;
  uint i, r, f_DEC;

  if(argc < 4) return 1;

  f = fopen(argv[2], "rb"); 
  if(f == 0) return 2;
  g = fopen(argv[3], "wb"); 
  if(g == 0) return 3;

  f_DEC = (argv[1][0] == 'd');

  for(i = 0; i < Min<int>(argc - 4, DIM(pmd_args1)); i++) {
    char* p;
    p = argv[4 + i]; 
    p += (p[0] == '-');
    pmd_args1[i] = atoi(p);
  }

  pmd_args1[3] = (f_DEC == 0) ? flen(f) : -1;

  C.rc.SetIO(f_DEC, f, g);

  r = C.Init(
    pmd_args1[0],
    pmd_args1[1],
    pmd_args1[2],
    pmd_args1[3]
  );

  if(r != 0) return r;

  C.do_process();

  C.Quit();

//printf( "avg_finds=%.1lf avg_order=%.1lf\n", double(avg_finds)/C._filesize,double(avg_order)/C._filesize );

  fclose(f);
  fclose(g);

  return 0;
}
