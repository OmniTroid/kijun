// expect: exit 0
// [expr.delete]/8, [class.dtor]/15 (S78): a single-object delete expression through a class with a virtual destructor calls
// the deallocation function selected at the point of definition of the dynamic type's virtual destructor, for a dynamic type
// with new-extended alignment operator delete(void*, std::size_t, std::align_val_t) passed its alignment (/9, /10): defined
// for storage operator new(std::size_t, std::align_val_t) allocated with it, whether a new-expression or a call created it
// (S77's machine called the second undefined)
#include <new>
struct B { virtual ~B() {} int b = 1; };
struct alignas(32) D : B { int d = 2; };
struct alignas(32) C { virtual ~C() {} int c = 3; };
struct alignas(64) E : C { int e = 4; };
int main() {
  B* pb = new D;
  int r = pb->b;
  delete pb;
  void* v = operator new(sizeof(D), std::align_val_t(32));
  B* q = new (v) D;
  r += q->b;
  delete q;
  C* pc = new E;
  r += pc->c;
  delete pc;
  return r - 5;
}
