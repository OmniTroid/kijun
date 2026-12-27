// expect: exit 0
// [dcl.typedef]/4, [basic.link]/4, [type.info], [expr.typeid]/6: name() of unnamed classes and enumerations
// with a typedef name for linkage purposes, which names them (Itanium <source-name>, as Clang and GCC give
// it, MODEL.md 14): of the global, a named, a nested, an inline and an unnamed namespace; the first
// typedef-name of the class's own type (`typedef struct { } *ps, S;`, `A, B`); the decl-specifier
// `typedef` after the class-specifier; unions and classes; enumerations with and without enumerators and
// with a fixed underlying type; named classes keep their names; in compound types and pointers to members
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
typedef struct { int a; } T;
typedef struct { int c; } *P, Q;
typedef struct { int a; } A, B;
typedef union { int u; } U;
typedef class { public: int k; } C;
struct { int v; } typedef RT;
typedef enum { e1 } E;
typedef enum : long { e2 } EL;
typedef enum { } E0;
typedef struct S { int s; } TS, *PTS;
typedef enum F { f1 } TF;
typedef Q* QA[2];
namespace N { typedef struct { int a; } X; inline namespace I { typedef struct { int b; } Y; } namespace M { typedef enum { m1 } Z; } }
namespace { typedef struct { int a; } AN; typedef enum { ue } UE; }
int main() {
  out(typeid(T).name()); out(typeid(Q).name()); out(typeid(P).name()); out(typeid(A).name()); out(typeid(B).name());
  out(typeid(U).name()); out(typeid(C).name()); out(typeid(RT).name());
  out(typeid(E).name()); out(typeid(EL).name()); out(typeid(E0).name()); out(typeid(TS).name()); out(typeid(PTS).name()); out(typeid(TF).name());
  out(typeid(N::X).name()); out(typeid(N::Y).name()); out(typeid(N::I::Y).name()); out(typeid(N::M::Z).name()); out(typeid(AN).name()); out(typeid(UE).name());
  out(typeid(const T*).name()); out(typeid(T&).name()); out(typeid(int T::*).name()); out(typeid(T Q::*).name()); out(typeid(QA).name());
  T t{};
  out(typeid(t).name()); out(typeid(&t).name());
  return typeid(T) == typeid(t) && typeid(A) == typeid(B) && typeid(T) != typeid(Q) ? 0 : 1;
}
