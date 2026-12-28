// Shared declarations for the Boom Blox decomp (RBKE69 rev 0).
// Built with CodeWarrior for Wii (Wii/1.0RC1), -O4,p -inline off -fp_contract on.
// See decomp/README.md and docs/decomp-feasibility.md.
#ifndef BB_COMMON_H
#define BB_COMMON_H

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef signed int s32;
typedef float f32;
typedef double f64;

#ifndef NULL
#define NULL 0
#endif

extern "C" {
void* memset(void* dst, int c, unsigned long n);   // 0x800048CC
void* memcpy(void* dst, const void* src, unsigned long n);
}

// The game's tagged allocation (0x802E8848): new ("PQRS::...::HeapMem") T(...)
void* operator new(unsigned long size, const char* tag);
// operator delete (0x802E86D8), used by deleting destructors
void operator delete(void* p);

#endif
