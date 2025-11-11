#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <memory.h>

#pragma pack(1)  // Pack structures tightly - critical for memory efficiency and oneState() overlay trick

// Type aliases for code clarity and portability
typedef unsigned short word;   // 16-bit unsigned
typedef unsigned int   uint;   // 32-bit unsigned
typedef unsigned char  byte;   // 8-bit unsigned
typedef unsigned long long qword;  // 64-bit unsigned

template <class T, int N> constexpr int DIM(T (&wr)[N]) { 
  return sizeof(wr) / sizeof(wr[0]); 
};

template <class T> T Min(T x, T y) { 
  return (x < y) ? x : y; 
}

