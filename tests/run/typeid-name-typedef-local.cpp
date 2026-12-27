// expect: exit 0
// [dcl.typedef]/4, [class.local]/1, [type.info]: name() of local unnamed classes and enumerations with a
// typedef name for linkage purposes, named by it relative to their function (<local-name>), the only one
// of their function, beside named local classes and unnamed classes without one; of free and member
// functions, with parameters of types named by typedef names for linkage purposes in the function's
// encoding and their substitutions (`Z1q1TPS_RKS_E1G`); a member class of a local one
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
typedef struct { int a; } T;
typedef struct { int c; } *P, Q;
void f(T) { struct L {}; out(typeid(L).name()); }
void g() { typedef struct { int l; } LL; struct B {}; out(typeid(LL).name()); out(typeid(B).name()); }
void h(Q*) { struct { int x; } unnamed; typedef struct { int l; } LQ; out(typeid(LQ).name()); out(typeid(LQ*).name()); (void)unnamed; }
struct Cls {
  void mf() {
    typedef struct { int l; } LM; out(typeid(LM).name());
    struct Loc { typedef struct { int r; } LocT; typedef enum { r1 } LocE; };
    out(typeid(Loc::LocT).name()); out(typeid(Loc::LocE).name());
  }
};
void k() { typedef struct { struct In2 { int z; } i; } LT; out(typeid(LT::In2).name()); out(typeid(LT).name()); }
void q(T, T*, const T&) { typedef enum { g1 } G; out(typeid(G).name()); }
void s() { static int A; typedef struct { } B; out(typeid(B).name()); (void)A; }
int main() {
  f(T{}); g(); h(nullptr); Cls{}.mf(); k();
  T t{};
  q(t, &t, t); s();
  return 0;
}
