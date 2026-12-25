// expect: exit 0
// Itanium C++ ABI 2.4 (policy): the primary base is the first dynamic base, at offset 0, even when
// a base that is not dynamic precedes it; a dynamic class without a dynamic base has a virtual table
// pointer of its own at 0, its bases after it; a second dynamic base keeps its own
struct N { int n; };
struct P { virtual int f() { return 1; } int p; };
struct Q { virtual int g() { return 2; } int q; };
struct D : N, P { int f() override { return 3; } };          // P primary at 0, N in its tail padding at 12
struct E : N { virtual int h() { return 4; } };               // own pointer, N at 8
struct F : P, Q { int g() override { return 5; } };           // Q at 16
int main() {
  D d;
  if (sizeof(D) != 16 || (void*)static_cast<P*>(&d) != (void*)&d || (void*)&d.n == (void*)&d) return 1;
  E e;
  if (sizeof(E) != 16 || (void*)&e.n == (void*)&e) return 2;
  F f;
  if (sizeof(F) != 32 || (void*)static_cast<Q*>(&f) == (void*)&f) return 3;
  P* pp = &d;
  Q* pq = &f;
  return pp->f() + pq->g() + e.h() - 12;
}
