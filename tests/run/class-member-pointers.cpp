// expect: exit 255
// [dcl.mptr], [expr.unary.op]/3, [expr.mptr.oper], [conv.mem]/1, [expr.eq]/5: pointers to
// data members
struct In { int v[2]; };
struct S { int a; int b; const char c; In in; };
int S::* global;                     // static storage: the null member pointer value
int get(const S& s, int S::* m) { return s.*m; }
S make() { return {1, 2, 'c', {{3, 4}}}; }
int main() {
  int r = 0;
  S s = {10, 20, 'x', {{30, 40}}};
  int S::* pa = &S::a;
  int S::* pb = &S::b;
  if (s.*pa == 10 && s.*pb == 20 && get(s, pb) == 20) r += 1;
  s.*pb = 21;
  S* p = &s;
  p->*pa += 1;
  if (s.a == 11 && s.b == 21) r += 2;
  if (!global && global == nullptr && pa != pb && pa == &S::a && pb != 0) r += 4;
  const char S::* pc = &S::c;
  In S::* pi = &S::in;
  if (s.*pc == 'x' && (s.*pi).v[1] == 40 && (p->*pi).v[0] == 30) r += 8;
  int S::* which = s.a > 5 ? pa : pb;
  if (s.*which == 11 && make().*pb == 2) r += 16;
  const int S::* cpa = pa;           // [conv.qual]
  const S cs = s;
  if (cs.*cpa == 11 && cs.*pa == 11) r += 32;
  if (sizeof(int S::*) == 8 && sizeof(pa) == 8 && alignof(int S::*) == 8) r += 64;
  int S::* arr[2] = {&S::b, nullptr};
  global = arr[0];
  if (s.*global == 21 && !arr[1]) r += 128;
  return r;
}
