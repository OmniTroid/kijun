// expect: exit 255
// Itanium C++ ABI 2.4 ([class.mem.general]/24, [intro.object]/10 implementation-defined): a dynamic
// class without a primary base has its virtual table pointer at offset 0; an empty base class is at
// offset 0 with it, a base class that is not empty after it; a polymorphic base is the primary base and
// shares it; a dynamic class is not POD for layout, so a derived class reuses its tail padding
struct E {};
struct N { int n; };
struct P { virtual int f() { return 1; } };
struct PE : E { virtual int f() { return 2; } int x; };
struct PN : N { virtual int f() { return 3; } char y; };
struct B { virtual int f() { return 4; } char c; };
struct D : B { char d; };
struct DP : P { int z; };
int main() {
  PE pe; PN pn; D d; DP dp;
  int r = 0;
  if (sizeof(P) == 8) r += 1;
  if (sizeof(PE) == 16) r += 2;
  if (sizeof(PN) == 16) r += 4;
  if (sizeof(D) == 16) r += 8;
  if (sizeof(DP) == 16) r += 16;
  if ((void*)(N*)&pn != (void*)&pn) r += 32;
  if ((void*)(E*)&pe == (void*)&pe) r += 64;
  if ((void*)(B*)&d == (void*)&d) r += 128;
  return r;
}
