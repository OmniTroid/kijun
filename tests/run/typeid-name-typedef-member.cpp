// expect: exit 0
// [dcl.typedef]/4, [basic.link]/5, [type.info]: name() of unnamed member classes and enumerations with a
// typedef name for linkage purposes: named by it as members of their class, public or private, and left
// out of the class's numbering of its other unnamed members (Ut [<n-2>] _), as Clang and GCC leave them
// (`N1OUt_E`, `N1O2NNE`, `N1OUt0_E`); of a nested class, of a class of an unnamed namespace and of a local
// class; the unnamed members and named member classes of an unnamed class with a typedef name for linkage
// purposes, named within it
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct O {
  struct { int x; } m;
  typedef struct { int y; } NN;
  struct { int z; } k;
  typedef enum { q1 } QE;
  enum { q2 } qe;
private:
  typedef struct { int p; } Priv;
public:
  static const char* pn() { return typeid(Priv).name(); }
};
struct O2 { struct In { typedef struct { int a; } D; }; };
namespace { struct XX { typedef struct { int a; } M; typedef enum { e } ME; }; }
typedef struct { struct { int x; } m; struct In { int y; } in; enum { k } e; } TT;
void local() {
  struct L { typedef struct { int r; } A; typedef enum { r1 } B; };
  out(typeid(L::A).name()); out(typeid(L::B).name());
}
int main() {
  O o{};
  out(typeid(o.m).name()); out(typeid(O::NN).name()); out(typeid(o.k).name()); out(typeid(O::QE).name()); out(typeid(o.qe).name());
  out(O::pn()); out(typeid(O2::In::D).name()); out(typeid(XX::M).name()); out(typeid(XX::ME).name());
  TT tt{};
  out(typeid(tt.m).name()); out(typeid(TT::In).name()); out(typeid(tt.e).name()); out(typeid(&TT::m).name());
  local();
  return 0;
}
